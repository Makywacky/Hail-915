#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wsuggest-attribute=format"
#pragma GCC diagnostic ignored "-Wunused"
/* The parts around the ESP32-S3 on the Hail board, as far as the software touches them: GPIO, ADC, SPI2/3, I2C0, SX1276, LCD, touch.
 * Register behaviour from the data sheets, simplified. HAIL_ID: number, HAIL_DIR: folder for sockets and pictures, HAIL_BOARD: 17 or 18, HAIL_ILI: 3 bytes per dot */
#include "qemu/osdep.h"
#include <math.h>
#include "qemu/timer.h"
#include "qemu/main-loop.h"
#include "qemu/sockets.h"
#include "hw/hw.h"
#include "hw/irq.h"
#include "exec/address-spaces.h"
#include "exec/cpu-common.h"
#include "hw/xtensa/esp32s3_intc.h"
#include "hail.h"
#include <sys/un.h>
#include <math.h>
#define NOW() qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL)
enum { TALK = 0, POWER = 4, PER_EN = 6, V5 = 5, RXEN = 9, TXEN = 10, LORA_CS = 11, LCD_CS = 13, DIO0 = 38, DIO1 = 40, SD_CS = 43, LCD_DC = 47 };
static int id_, board = 17, ili; static const char *dir_; static FILE *lg; static int sock = -1;
static void note(const char *f, ...) { va_list a; va_start(a, f); fprintf(lg, "%8.3f ", NOW() / 1e9); vfprintf(lg, f, a); fputc('\n', lg); fflush(lg); va_end(a); }
/* ---------- GPIO */
static bool first_ = true; static uint32_t gp[1024]; static uint64_t out, en, in_ = ~0ull, st; static qemu_irq gpIrq;
static bool pin(int p) { return (en >> p & 1 ? out : in_) >> p & 1; }
static void gpUpdate(void) {
    bool any = false; for (int i = 0; i < 49; i++) { uint32_t c = gp[0x74 / 4 + i]; int t = c >> 7 & 7; if ((t == 4 && !pin(i)) || (t == 5 && pin(i))) st |= 1ull << i; if (st >> i & 1 && c >> 13 & 1) any = true; } qemu_set_irq(gpIrq, any);
}
static void drivePin(int p, bool v) { bool was = pin(p); in_ = (in_ & ~(1ull << p)) | (uint64_t)v << p; bool is = pin(p); int t = gp[0x74 / 4 + p] >> 7 & 7; if (was != is && (t == 3 || (t == 1 && is) || (t == 2 && !is))) st |= 1ull << p; gpUpdate(); }
static uint64_t gpRead(void *o, hwaddr a, unsigned n) {
    uint64_t v = 0; for (int i = 0; i < 49; i++) if (pin(i)) v |= 1ull << i; uint64_t live = 0; for (int i = 0; i < 49; i++) if (st >> i & 1 && gp[0x74 / 4 + i] >> 13 & 1) live |= 1ull << i;
    switch (a) { case 4: return (uint32_t)out; case 0x10: return out >> 32; case 0x20: return (uint32_t)en; case 0x2C: return en >> 32; case 0x38: return 8; case 0x3C: return (uint32_t)v; case 0x40: return v >> 32; case 0x44: return (uint32_t)st; case 0x50: return st >> 32; case 0x5C: return (uint32_t)live; case 0x68: return live >> 32; } return a / 4 < 1024 ? gp[a / 4] : 0;
}
static void perCheck(void) { static int was = -1; int is = pin(PER_EN); if (is != was) note("PER_EN %d", was = is); }
static void gpWrite(void *o, hwaddr a, uint64_t v, unsigned n) {
    uint64_t lo = (uint32_t)v, hi = lo << 32, L = 0xffffffffull;
    switch (a) { case 4: out = (out & ~L) | lo; break; case 8: out |= lo; break; case 0xC: out &= ~lo; break; case 0x10: out = (out & L) | hi; break; case 0x14: out |= hi; break; case 0x18: out &= ~hi; break;
    case 0x20: en = (en & ~L) | lo; break; case 0x24: en |= lo; break; case 0x28: en &= ~lo; break; case 0x2C: en = (en & L) | hi; break; case 0x30: en |= hi; break; case 0x34: en &= ~hi; break;
    case 0x44: st = (st & ~L) | lo; break; case 0x48: st |= lo; break; case 0x4C: st &= ~lo; break; case 0x50: st = (st & L) | hi; break; case 0x54: st |= hi; break; case 0x58: st &= ~hi; break; default: if (a / 4 < 1024) gp[a / 4] = v; } if (pin(LORA_CS)) first_ = true; perCheck(); gpUpdate();
}
/* ---------- the SX1276 */
static uint8_t R[128], fifo[256]; static int present; typedef struct { uint8_t kind, id, sf, bw, sync, len, hop, tp; uint32_t frf; uint16_t pre; uint8_t d[256]; } Air;
static struct { bool on; Air a; int64_t t0; uint32_t f[128]; int nf; } air[8]; static int locked = -1; static bool bad; static int64_t ts, t0, tEnd, tNext, tHead; static int seg; static bool sending, headed; static QEMUTimer *sxT, *cadT; static uint8_t sel_; static int rxCount, crcBad, txCount, wrongPins;
static const double BWS[] = {7.8, 10.4, 15.6, 20.8, 31.25, 41.7, 62.5, 125, 250, 500};
static uint32_t frf(void) { return R[6] << 16 | R[7] << 8 | R[8]; } static int sf(void) { return R[0x1E] >> 4; } static int bw(void) { return R[0x1D] >> 4; }
static int64_t symOf(int s, int b) { return (int64_t)((1 << s) / BWS[b > 9 ? 9 : b] * 1e6); }
static int64_t symbols4(int s, int pre, int len) { int de = (R[0x26] >> 3) & 1, n = ceil((8.0 * len - 4 * s + 28 + 16) / (4 * (s - 2 * de))) * ((R[0x1D] >> 1 & 7) + 4); return 4 * (int64_t)pre + 17 + 4 * (8 + (n > 0 ? n : 0)); }      /* in quarters */
static void dios(void) { uint8_t f = R[0x12] & ~R[0x11], m = R[0x40]; int a = m >> 6, b = m >> 4 & 3; drivePin(DIO0, a == 0 ? f & 0x40 : a == 1 ? f & 0x08 : a == 2 ? f & 0x04 : 0); drivePin(DIO1, b == 0 ? f & 0x80 : b == 1 ? f & 0x02 : b == 2 ? f & 0x01 : 0); }
static void flag(uint8_t f) { R[0x12] |= f; dios(); }
static void toAll(Air *a) { a->id = id_; for (int i = 0; i < 8; i++) if (i != id_) { struct sockaddr_un u = {.sun_family = AF_UNIX}; snprintf(u.sun_path, sizeof u.sun_path, "%s/air%d", dir_, i); sendto(sock, a, offsetof(Air, d) + a->len, MSG_DONTWAIT, (struct sockaddr *)&u, sizeof u); } }
static bool same(uint32_t a, uint32_t b, int w) { return fabs((double)a - b) * 0.06103515625 < BWS[w > 9 ? 9 : w] / 4; }
static void sxNext(void) { if (sending || locked >= 0) { int64_t n = tNext && tNext < tEnd ? tNext : tEnd; if (!sending && !headed && tHead < n) n = tHead; timer_mod_ns(sxT, n); } else timer_del(sxT); }
static bool pinsFor(bool tx) { bool ok = tx ? pin(TXEN) && !pin(RXEN) && pin(V5) : pin(RXEN) && !pin(TXEN); if (tx && board >= 18 && pin(15)) { wrongPins++; note("WRONG PINS: the light is on while it sends"); } if (!ok) { wrongPins++; note("WRONG PINS for %s: tx %d rx %d 5V %d", tx ? "sending" : "listening", pin(TXEN), pin(RXEN), pin(V5)); } return ok; }
static void tryLock(void) {
    if ((R[1] & 0x87) != 0x85 || locked >= 0) return; int64_t now = NOW(); for (int i = 0; i < 8; i++) if (air[i].on && air[i].a.sf == sf() && air[i].a.bw == bw() && air[i].a.sync == R[0x39] && same(air[i].f[air[i].nf - 1], frf(), bw())) {
        int64_t s = symOf(sf(), bw()); if (now > air[i].t0 + (air[i].a.pre - 5) * s) continue; if (!pinsFor(false)) return; locked = i; ts = s; t0 = air[i].t0; seg = 0; present = 0; bad = false; headed = false; tHead = t0 + (int64_t)((air[i].a.pre + 12.25) * s); tEnd = t0 + symbols4(sf(), air[i].a.pre, air[i].a.len) * s / 4 + 2000000; if (air[i].a.pre > 60000) tEnd = tHead = INT64_MAX; int h = R[0x24]; tNext = h ? t0 + h * s : 0; while (tNext && tNext < now) tNext += h * s; R[0x18] = 1; sxNext(); return; }
}
static void sxMode(uint8_t v) {
    uint8_t was = R[1]; if (!((was ^ v) & 0x80) || !(was & 7)) R[1] = v; else R[1] = (was & 0x80) | (v & 0x7F); int m = R[1] & 7; if (!(R[1] & 0x80)) return;
    if (sending && m != 3) { Air a = {.kind = 3}; toAll(&a); sending = false; } if (m != 5) { locked = -1; R[0x18] = 0; } timer_del(cadT); sxNext();
    if (m == 3 && !sending) {
        pinsFor(true); txCount++; Air a = {.kind = 1, .sf = sf(), .bw = bw(), .sync = R[0x39], .len = R[0x22], .hop = R[0x24], .tp = R[9], .frf = frf(), .pre = R[0x20] << 8 | R[0x21]}; for (int i = 0; i < a.len; i++) a.d[i] = fifo[(uint8_t)(R[0x0E] + i)];
        if (getenv("HAIL_TX")) note("send sf%d bw%d pre %d len %d ch %.1f", a.sf, a.bw, a.pre, a.len, (a.frf * 0.06103515625 - 902.5e6) / 5e5); sending = true; ts = symOf(sf(), bw()); t0 = NOW(); seg = 0; present = 0; tEnd = a.pre > 60000 ? INT64_MAX : t0 + symbols4(sf(), a.pre, a.len) * ts / 4; tNext = a.hop ? t0 + a.hop * ts : 0; toAll(&a); sxNext();
    } else if (m == 5) { present = 0; R[0x18] = 0; locked = -1; tryLock(); } else if (m == 7) { pinsFor(false); timer_mod_ns(cadT, NOW() + (int64_t)(symOf(sf(), bw()) * 1.9)); }
}
static void sxTimer(void *o) {
    int64_t now = NOW(); if (locked >= 0 && !sending && !headed && now >= tHead) { headed = true; R[0x18] = 3; if (bad) note("header lost"); else flag(0x10); }
    if (tNext && now >= tNext && now < tEnd) { if (locked >= 0 && !sending) { uint32_t want = air[locked].f[seg < air[locked].nf ? seg : air[locked].nf - 1]; if (!same(want, frf(), bw())) bad = true; } seg++; present = seg & 63; if (R[0x12] & 2) note("a hop was missed"); flag(2); tNext += (int64_t)R[0x24] * ts; if (!R[0x24]) tNext = 0; }
    if (now >= tEnd) { if (sending) { sending = false; R[1] = (R[1] & 0xF8) | 1; Air a = {.kind = 3}; toAll(&a); flag(8); }
        else if (locked >= 0) { Air *a = &air[locked].a; uint8_t at = R[0x0F]; if (!same(air[locked].f[seg < air[locked].nf ? seg : air[locked].nf - 1], frf(), bw())) bad = true; for (int i = 0; i < a->len; i++) fifo[(uint8_t)(at + i)] = a->d[i] ^ (bad && i > a->len / 2 ? 0x5A : 0); R[0x10] = at; R[0x13] = a->len; R[0x1A] = 87; R[0x19] = 36; locked = -1; R[0x18] = 0; rxCount++; if (bad) { crcBad++; note("damaged packet of %d", a->len); } flag(0x40 | (bad ? 0x20 : 0)); } }
    sxNext();
}
static void cadTimer(void *o) { bool hit = false; for (int i = 0; i < 8; i++) hit |= air[i].on && air[i].a.sf == sf() && air[i].a.bw == bw() && same(air[i].f[air[i].nf - 1], frf(), bw()); R[1] = (R[1] & 0xF8) | 1; if (hit && getenv("HAIL_TX")) note("heard chirps"); flag(hit ? 5 : 4); }
static void airIn(void *o) { Air a; ssize_t n; while ((n = recv(sock, &a, sizeof a, MSG_DONTWAIT)) > 0) { int i = a.id & 7; if (a.kind == 1) { air[i].on = true; air[i].a = a; air[i].t0 = NOW(); air[i].f[0] = a.frf; air[i].nf = 1; tryLock(); } else if (a.kind == 2) { if (air[i].nf < 128) air[i].f[air[i].nf++] = a.frf; } else { air[i].on = false; if (locked == i && air[i].a.pre > 60000) { locked = -1; R[0x18] = 0; sxNext(); } } } }
static uint8_t sxByte(uint8_t b) {
    if (first_) { sel_ = b; first_ = false; return 0; } uint8_t a = sel_ & 0x7F, r = 0; if (sel_ & 0x80) { switch (a) {
        case 0: fifo[R[0x0D]++] = b; break; case 1: sxMode(b); break; case 0x12: R[0x12] &= ~b; dios(); break; case 0x42: break; case 0x3B: R[a] = b & ~0x60; break; case 0x40: R[a] = b; dios(); break;
        case 8: R[a] = b; if (sending) { Air x = {.kind = 2, .frf = frf()}; toAll(&x); } else tryLock(); break; default: R[a] = b; } }
    else { switch (a) { case 0: r = fifo[R[0x0D]++]; break; case 0x1B: r = 40; break; case 0x1C: r = present | 0x40; break; default: r = R[a]; } } if (a) sel_ = (sel_ & 0x80) | ((a + 1) & 0x7F); return r;
}
/* ---------- the panel */
static uint16_t px[320 * 480]; static uint8_t cmd, arg[64]; static int na, x0, x1 = 319, yy0, yy1 = 479, cx, cy, top_, mid_ = 480, first__; static uint8_t dot[3]; static int nd; static uint64_t dots;
static void lcdByte(uint8_t b) {
    if (!pin(LCD_DC)) { cmd = b; na = nd = 0; if (b == 0x2C) { cx = x0; cy = yy0; } return; }
    if (cmd == 0x2C) { dot[nd++] = b; if (nd == (ili ? 3 : 2)) { nd = 0; uint16_t c = ili ? (dot[0] >> 3) << 11 | (dot[1] >> 2) << 5 | dot[2] >> 3 : dot[0] << 8 | dot[1]; if (cx < 320 && cy < 480) px[cy * 320 + cx] = c; dots++; if (++cx > x1) { cx = x0; if (++cy > yy1) cy = yy0; } } return; }
    if (na < 64) arg[na++] = b; int a = arg[0] << 8 | arg[1], c = arg[2] << 8 | arg[3]; if (cmd == 0x2A && na == 4) { x0 = a; x1 = c; } if (cmd == 0x2B && na == 4) { yy0 = a; yy1 = c; } if (cmd == 0x33 && na == 6) { top_ = a; mid_ = c; first__ = a; if (a + c + (arg[4] << 8 | arg[5]) != 480) note("LCD: scroll areas do not add up"); } if (cmd == 0x37 && na == 2) first__ = a;
}
static void shot(const char *f) { FILE *o = fopen(f, "wb"); if (!o) return; fprintf(o, "P6 320 480 255\n"); for (int y = 0; y < 480; y++) { int r = y < top_ || y >= top_ + mid_ ? y : top_ + (y - top_ + first__ - top_) % mid_; for (int x = 0; x < 320; x++) { uint16_t c = px[r * 320 + x]; uint8_t v[3] = {(c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31}; fwrite(v, 3, 1, o); } } fclose(o); }
/* ---------- the memory card in SPI mode, kept in the file sd<number> or, when that is missing, sd. A card of high capacity: addresses count blocks */
static FILE *sd; static uint8_t sdq[2100]; static int sdh, sdt, sc, sdPhase, sdGot; static uint8_t scm[6], sdb[515]; static bool sdIdle = true, sdApp, sdMany; static uint32_t sdAt, sdBlocks, sdReads, sdWrites;
static uint16_t crc16(const uint8_t *p, int n) { uint16_t c = 0; while (n--) { c ^= *p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } return c; }
static void sdPut(uint8_t b) { if (sdt < (int)sizeof sdq) sdq[sdt++] = b; } static void sdData(const uint8_t *p, int n) { sdPut(0xFF); sdPut(0xFF); sdPut(0xFE); for (int i = 0; i < n; i++) sdPut(p[i]); uint16_t c = crc16(p, n); sdPut(c >> 8); sdPut(c); }
static void sdBlock(void) { uint8_t b[512] = {0}; if (fseek(sd, (long)sdAt * 512, SEEK_SET) || fread(b, 1, 512, sd) != 512) memset(b, 0, 512); sdAt++; sdReads++; sdData(b, 512); }
static void sdCmd(void) {
    if (getenv("HAIL_SD")) note("SD %d %02x%02x%02x%02x idle %d", scm[0] & 63, scm[1], scm[2], scm[3], scm[4], sdIdle);
    int c = scm[0] & 63; uint32_t a = scm[1] << 24 | scm[2] << 16 | scm[3] << 8 | scm[4]; bool app = sdApp; sdApp = false; sdh = sdt = 0; sdPut(0xFF); uint8_t r = sdIdle; if (c != 12) sdMany = false; sdPhase = 0;
    if (c == 0) { sdIdle = true; sdPut(1); } else if (c == 8) { sdPut(r); sdPut(0); sdPut(0); sdPut(1); sdPut(scm[4]); } else if (c == 55) { sdApp = true; sdPut(r); } else if (app && c == 41) { sdIdle = false; sdPut(0); } else if (c == 58) { sdPut(r); sdPut(0xC0); sdPut(0xFF); sdPut(0x80); sdPut(0); }
    else if (c == 9) { uint8_t d[16] = {0x40, 0x0E, 0, 0x32, 0x5B, 0x59}; uint32_t z = sdBlocks / 1024 - 1; d[7] = z >> 16 & 63; d[8] = z >> 8; d[9] = z; d[10] = 0x7F; d[11] = 0x80; d[12] = 0x0A; d[13] = 0x40; d[15] = 1; sdPut(0); sdData(d, 16); } else if (c == 10) { uint8_t d[16] = {1, 'H', 'L'}; sdPut(0); sdData(d, 16); } else if (c == 13) { sdPut(0); sdPut(0); } else if (app && c == 51) { uint8_t d[8] = {2, 0x35}; sdPut(0); sdData(d, 8); }
    else if (c == 17 || c == 18) { sdAt = a; sdPut(0); sdBlock(); sdMany = c == 18; } else if (c == 12) { sdMany = false; sdPut(0xFF); sdPut(0); sdPut(0); sdPut(0xFF); } else if (c == 24 || c == 25) { sdAt = a; sdPut(0); sdPhase = c == 24 ? 1 : 2; sdGot = -1; } else if (c == 16 || c == 59 || (app && (c == 13 || c == 23 || c == 42))) sdPut(r); else { sdPut(4 | r); note("SD: command %d%s", c, app ? " (app)" : ""); }
}
static uint8_t sdByte(uint8_t b) {
    if (!sd || pin(PER_EN)) return 0xFF; uint8_t r = 0xFF; if (sdh < sdt) r = sdq[sdh++]; else if (sdMany) { sdh = sdt = 0; sdBlock(); r = sdq[sdh++]; }
    if (sdPhase && sdh >= sdt) { if (sdGot < 0) { if (b == (sdPhase == 1 ? 0xFE : 0xFC)) sdGot = 0; else if (b == 0xFD && sdPhase == 2) { sdPhase = 0; sdh = sdt = 0; sdPut(0); sdPut(0); } } else { sdb[sdGot++] = b; if (sdGot == 514) { bool ok = crc16(sdb, 512) == (sdb[512] << 8 | sdb[513]); if (!ok) note("SD: bad checksum"); fseek(sd, (long)sdAt * 512, SEEK_SET); fwrite(sdb, 1, 512, sd); fflush(sd); sdAt++; sdWrites++; sdh = sdt = 0; sdPut(ok ? 0xE5 : 0xEB); sdPut(0); sdPut(0); sdGot = -1; if (sdPhase == 1) sdPhase = 0; } } return r; }
    if (sc == 0 && (b & 0xC0) == 0x40) scm[sc++] = b; else if (sc) { scm[sc++] = b; if (sc == 6) { sc = 0; sdCmd(); } } return r;
}
/* ---------- SPI */
static uint32_t sp[2][256]; static int64_t spBusy[2];
static uint8_t spiByte(int n, uint8_t b) { if (n == 1) return pin(LORA_CS) ? 0xFF : sxByte(b); if (!pin(LCD_CS)) { if (!pin(SD_CS)) note("LCD and SD selected together"); lcdByte(b); return 0; } return pin(SD_CS) ? 0xFF : sdByte(b); }
static uint64_t spRead(void *o, hwaddr a, unsigned n) { int s = (intptr_t)o; if (!a) return NOW() < spBusy[s] ? 1u << 24 : 0; return a / 4 < 256 ? sp[s][a / 4] : 0; }
static void spWrite(void *o, hwaddr a, uint64_t v, unsigned n) {
    int s = (intptr_t)o; if (a) { if (a / 4 < 256) sp[s][a / 4] = v; return; } if (!(v >> 24 & 1)) return; int bits = (sp[s][7] & 0x3FFFF) + 1, k = (bits + 7) / 8; uint8_t *w = (uint8_t *)&sp[s][0x98 / 4]; for (int i = 0; i < k && i < 64; i++) w[i] = spiByte(s, w[i]);
    uint32_t c = sp[s][3]; double hz = c >> 31 ? 80e6 : 80e6 / ((c >> 18 & 15) + 1) / ((c >> 12 & 63) + 1); spBusy[s] = NOW() + (int64_t)(bits / hz * 1e9);
}
/* ---------- I2C and the touch chip */
static uint32_t ic[128]; static uint8_t txf[64], rxf[64]; static int ntx, atx, nrx, arx, dev, i2ptr; static bool wantAddr; static uint32_t raw; static qemu_irq icIrq; static int tx_ = -1, ty_;
static void icUpdate(void) { qemu_set_irq(icIrq, (raw & ic[0x28 / 4]) != 0); }
static bool there(int d) { return pin(PER_EN) ? false : d == (board >= 18 ? 0x48 : 0x38) || (d == 0x6A && board >= 18 && !getenv("HAIL_NO_MOTION")) || (d == 0x30 && board >= 18 && !getenv("HAIL_NO_COMPASS")) || (d == 0x42 && board >= 18 && !getenv("HAIL_OLD_GPS")); }
static int acc[3] = {0, 0, -1000}, walk_; static uint64_t took;      /* the motion sensor, in thousandths of a g */
/* the compass: the field in Toronto, for a Hail held as "acc" says and turned to "head" degrees, with magnets of its own. "spin" turns it, in degrees a second */
static int head_ = 0, magSet = 1, spin[3]; static double north_[3], up_[3];
static void pose(void) { double l = sqrt((double)acc[0] * acc[0] + (double)acc[1] * acc[1] + (double)acc[2] * acc[2]), f[3], e[3], d, t = (head_ + 10.13) * .0174532925; double *u = up_; if (l < 1) l = 1; for (int i = 0; i < 3; i++) u[i] = acc[i] / l; d = u[0] + u[2]; f[0] = 1 - d * u[0]; f[1] = -d * u[1]; f[2] = 1 - d * u[2]; l = sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); if (l < 1e-6) l = 1; for (int i = 0; i < 3; i++) f[i] /= l;
    e[0] = f[1] * u[2] - f[2] * u[1]; e[1] = f[2] * u[0] - f[0] * u[2]; e[2] = f[0] * u[1] - f[1] * u[0]; for (int i = 0; i < 3; i++) north_[i] = cos(t) * f[i] - sin(t) * e[i]; }
static void turnBy(double dt) { double w[3], *v[2] = {north_, up_}; for (int i = 0; i < 3; i++) w[i] = spin[i] * .0174532925 * dt; for (int k = 0; k < 2; k++) { double x = v[k][0], y = v[k][1], z = v[k][2]; v[k][0] = x - (w[1] * z - w[2] * y); v[k][1] = y - (w[2] * x - w[0] * z); v[k][2] = z - (w[0] * y - w[1] * x); double l = sqrt(v[k][0] * v[k][0] + v[k][1] * v[k][1] + v[k][2] * v[k][2]); for (int i = 0; i < 3; i++) v[k][i] /= l; } for (int i = 0; i < 3; i++) acc[i] = (int)lrint(up_[i] * 1000); }
static uint8_t magByte(int r) { double b[3]; if (r == 8) return 1; if (r == 0x2F) return 0x30; if (r > 6) return 0; if (!up_[0] && !up_[1] && !up_[2]) pose();
    for (int i = 0; i < 3; i++) b[i] = .1914 * north_[i] - .4929 * up_[i]; b[0] += .4; b[1] -= .25; double c[3] = {-b[1], b[0], -b[2]}; int v[3]; for (int i = 0; i < 3; i++) v[i] = 131072 + 900 + (int)(magSet * c[i] * 16384); return r == 6 ? (v[0] & 3) << 6 | (v[1] & 3) << 4 | (v[2] & 3) << 2 : r & 1 ? v[r / 2] >> 2 : v[r / 2] >> 10; }
static uint8_t touchRead(int k) {
    if (dev == 0x30) return magByte(i2ptr + k);
    if (dev == 0x6A) { int r = i2ptr + k; if (r == 0x0F) return 0x6A; uint64_t all = NOW() / 19230769 * 6; if (all - took > 2040) took = all - 2040;      /* its queue: 52 times a second three of turning, three of acceleration */ if (r == 0x3A) return all - took; if (r == 0x3B) return (all - took) >> 8 & 7; if (r == 0x3C) return took % 6; if (r == 0x3D) return 0;
        if (r >= 0x3E) { int c = took % 6, v = c < 3 ? spin[c] * 10000 / 175 : acc[c - 3] * (1000 + (walk_ ? (int)(280 * sin(took / 6 / 52. * 1.9 * 6.2831853)) : 0)) / 61; if ((k & 1) && ++took % 6 == 0 && (spin[0] || spin[1] || spin[2])) turnBy(1 / 52.); return k & 1 ? v >> 8 : v; }
        if (r >= 0x28 && r < 0x2E) { int v = acc[(r - 0x28) / 2] * 1000 / 61; return r & 1 ? v >> 8 : v; } return 0; }
    if (board >= 18) { int v = 0, c = i2ptr & 0xF0; if (tx_ >= 0) v = c == 0xC0 ? tx_ * 11 + 200 : c == 0xD0 ? ty_ * 7 + 300 : c == 0xE0 ? 900 : 0; return k ? v << 4 : v >> 4; }
    int r = (i2ptr + k) & 255; return r == 2 ? tx_ >= 0 : r == 3 ? tx_ >> 8 & 15 : r == 4 ? tx_ : r == 5 ? ty_ >> 8 & 15 : r == 6 ? ty_ : 0;
}
/* the u-blox GPS chip: says what it is set to (HAIL_GPS names the file) */
static uint8_t ub[256]; static int ubN;
static void ubDone(void) { const char *f = getenv("HAIL_GPS"); FILE *o = f && ubN ? fopen(f, "a") : NULL; if (o) { uint8_t x = 0, y = 0; for (int i = 2; i < ubN - 2; i++) y += x += ub[i]; fprintf(o, "%d bytes, %s:", ubN, ubN > 8 && ub[0] == 0xB5 && ub[1] == 0x62 && ub[2] == 6 && ub[3] == 0x8A && (ub[4] | ub[5] << 8) == ubN - 8 && x == ub[ubN - 2] && y == ub[ubN - 1] ? "good" : "BAD");
    for (int i = 10; i + 4 < ubN - 2;) { uint32_t k = ldl_le_p(ub + i), v = 0; int n = (int[]){0, 1, 1, 2, 4, 8, 0, 0}[k >> 28 & 7]; i += 4; for (int j = 0; j < n && j < 4; j++) v |= (uint32_t)ub[i + j] << 8 * j; i += n; fprintf(o, " %08x=%u", k, v); } fputc('\n', o); fclose(o); } ubN = 0; }
static int rdAt; static void icGo(void) {
    for (int i = 0; i < 8; i++) { uint32_t c = ic[0x58 / 4 + i]; int op = c >> 11 & 7, n = c & 255; ic[0x58 / 4 + i] |= 1u << 31;
        if (op == 6) wantAddr = true; else if (op == 1) { bool ok = true; for (int j = 0; j < n; j++) { uint8_t b = atx < ntx ? txf[atx++] : 0; if (wantAddr) { wantAddr = false; dev = b >> 1; rdAt = 0; ok = there(dev); if (!ok) break; } else if (dev == 0x42) { if (ubN < 256) ub[ubN++] = b; } else { if (dev == 0x30 && i2ptr == 9 && (b == 8 || b == 16)) magSet = b == 8 ? 1 : -1; i2ptr = b; } } if (!ok && c >> 8 & 1) { raw |= 1 << 10; ntx = atx = 0; raw |= 1 << 7; icUpdate(); return; } }
        else if (op == 3) { for (int j = 0; j < n; j++) if (nrx < 64) rxf[nrx++] = touchRead(rdAt++); } else if (op == 2) { ubDone(); raw |= 1 << 7; break; } else if (op == 4) { raw |= 1 << 3; break; } }
    if (atx >= ntx) atx = ntx = 0; icUpdate();
}
static uint64_t icRead(void *o, hwaddr a, unsigned n) { switch (a) { case 8: return (nrx - arx) << 8 | (ntx - atx) << 18; case 0x1C: { uint8_t v = arx < nrx ? rxf[arx++] : 0; if (arx >= nrx) arx = nrx = 0; return v; } case 0x20: return raw; case 0x2C: return raw & ic[0x28 / 4]; } return a / 4 < 128 ? ic[a / 4] : 0; }
static void icWrite(void *o, hwaddr a, uint64_t v, unsigned n) { if (a == 0x1C) { if (ntx < 64) txf[ntx++] = v; return; } if (a == 0x24) { raw &= ~v; icUpdate(); return; } if (a / 4 < 128) ic[a / 4] = v; if (a == 0x18) { if (v >> 13 & 1) ntx = atx = 0; if (v >> 12 & 1) nrx = arx = 0; } if (a == 0x28) icUpdate(); if (a == 4 && v >> 5 & 1) { ic[1] &= ~0x20u; icGo(); } if (a == 4) ic[1] &= ~0x800u; }
/* ---------- ADC */
static uint32_t se[256]; static int bat = 4000; static uint64_t seRead(void *o, hwaddr a, unsigned n) { if (a == 0xC) return se[3] | 1 << 16 | (bat / 2 * 4095 / 3100); if (a == 0x30) return se[12] | 1 << 16 | 1000; return a / 4 < 256 ? se[a / 4] : 0; } static void seWrite(void *o, hwaddr a, uint64_t v, unsigned n) { if (a / 4 < 256) se[a / 4] = v & (a == 0xC || a == 0x30 ? ~0x1FFFFull : ~0ull); }
/* ---------- light sleep: the RTC clock, the alarm, and the pins that wake. The software waits for "awake" in a loop */
static uint32_t rt[80]; static uint64_t rtNow; static bool asleep; static uint32_t why; static int64_t sleptAt, sleptAll; static int sleeps;
static uint64_t rtTicks(void) { uint32_t cal = 0; cpu_physical_memory_read(0x60008054, &cal, 4); if (cal < 1000) cal = 3855057; return (uint64_t)((double)NOW() / 1000 * 524288 / cal); }
static uint64_t rtRead(void *o, hwaddr a, unsigned n) {
    a += (intptr_t)o; if (a == 0x130) return why; if (a == 0xC) return 1u << 30; if (a == 0x10) return (uint32_t)rtNow; if (a == 0x14) return rtNow >> 32; if (a == 0x44 || a == 0x48) { if (asleep) { uint32_t w = 0, e = rt[0x3C / 4] >> 15; if (e & 8 && rt[2] >> 16 & 1 && rtTicks() >= ((uint64_t)(rt[2] & 0xFFFF) << 32 | rt[1])) w |= 8; if (e & 4) for (int i = 0; i < 49; i++) { uint32_t c = gp[0x74 / 4 + i]; int t = c >> 7 & 7; if (c >> 10 & 1 && ((t == 4 && !pin(i)) || (t == 5 && pin(i)))) w |= 4; } if (w) { why = w; asleep = false; rt[0x44 / 4] |= 1; sleeps++; sleptAll += NOW() - sleptAt; } } return rt[0x44 / 4]; } return rt[a / 4];
}
static void rtWrite(void *o, hwaddr a, uint64_t v, unsigned n) { a += (intptr_t)o; if (a == 0x130) return; if (a == 0x44) return; if (a == 0x4C) { rt[0x44 / 4] &= ~v; return; } rt[a / 4] = v; if (a == 0xC && v >> 31) rtNow = rtTicks(); if (a == 0x18 && v >> 31) { asleep = true; sleptAt = NOW(); rt[6] &= 0x7fffffff; } }
/* ---------- orders from outside, over a socket: touch x y, up, pin n v, bat mV, shot file, info */
static int ctl = -1; static void order(void *o) { char b[300]; ssize_t n; while ((n = recv(ctl, b, sizeof b - 1, MSG_DONTWAIT)) > 0) { b[n] = 0; int x, y; char f[256]; if (sscanf(b, "touch %d %d", &x, &y) == 2) { tx_ = x; ty_ = y; drivePin(15, false); } else if (sscanf(b, "head %d", &x) == 1) { head_ = x; pose(); } else if (sscanf(b, "spin %d %d %d", spin, spin + 1, spin + 2) == 3) { if (!up_[0] && !up_[1] && !up_[2]) pose(); } else if (!strncmp(b, "up", 2)) { tx_ = -1; drivePin(15, true); } else if (sscanf(b, "pin %d %d", &x, &y) == 2) drivePin(x, y); else if (sscanf(b, "walk %d", &x) == 1) walk_ = x; else if (!strncmp(b, "acc ", 4)) { sscanf(b, "acc %d %d %d", acc, acc + 1, acc + 2); pose(); } else if (sscanf(b, "bat %d", &x) == 1) bat = x; else if (sscanf(b, "shot %255s", f) == 1) shot(f); else if (!strncmp(b, "info", 4)) note("info: sent %d, received %d, damaged %d, wrong pins %d, dots %" PRIu64 ", mode %02x, slept %d times, %.1f s, card %u read %u written", txCount, rxCount, crcBad, wrongPins, dots, R[1], sleeps, sleptAll / 1e9, sdReads, sdWrites); } }
static int box(const char *n) { struct sockaddr_un u = {.sun_family = AF_UNIX}; snprintf(u.sun_path, sizeof u.sun_path, "%s/%s%d", dir_, n, id_); unlink(u.sun_path); int s = socket(AF_UNIX, SOCK_DGRAM, 0); if (s < 0 || bind(s, (struct sockaddr *)&u, sizeof u)) { perror("hail socket"); exit(1); } return s; }
static void map(MemoryRegion *m, const MemoryRegionOps *ops, intptr_t o, const char *n, hwaddr a, uint64_t s) { MemoryRegion *r = g_new0(MemoryRegion, 1); memory_region_init_io(r, NULL, ops, (void *)o, n, s); memory_region_add_subregion_overlap(m, a, r, 10); }
#define OPS(n, r, w) static const MemoryRegionOps n = {.read = r, .write = w, .endianness = DEVICE_LITTLE_ENDIAN, .valid = {.min_access_size = 1, .max_access_size = 4}, .impl = {.min_access_size = 4, .max_access_size = 4}}
OPS(gpOps, gpRead, gpWrite); OPS(spOps, spRead, spWrite); OPS(icOps, icRead, icWrite); OPS(seOps, seRead, seWrite); OPS(rtOps, rtRead, rtWrite);
void hail_init(MemoryRegion *m, DeviceState *im) {
    const char *e = getenv("HAIL_ID"); if (!e) return; id_ = atoi(e); dir_ = getenv("HAIL_DIR") ? getenv("HAIL_DIR") : "/tmp"; if ((e = getenv("HAIL_BOARD"))) board = atoi(e); ili = getenv("HAIL_ILI") != NULL; char p[200]; snprintf(p, sizeof p, "%s/log%d", dir_, id_); lg = fopen(p, "w");
    snprintf(p, sizeof p, "%s/sd%d", dir_, id_); if (!(sd = fopen(p, "r+b"))) { snprintf(p, sizeof p, "%s/sd", dir_); sd = fopen(p, "rb"); } if (sd) { fseek(sd, 0, SEEK_END); sdBlocks = ftell(sd) / 512; }
    in_ &= ~(1ull << 2 | 1ull << DIO0 | 1ull << DIO1); R[0x42] = 0x12; R[1] = 0x09; R[0x1D] = 0x72; R[0x1E] = 0x70; R[0x21] = 8; gpIrq = qdev_get_gpio_in(im, ETS_GPIO_INTR_SOURCE); icIrq = qdev_get_gpio_in(im, ETS_I2C_EXT0_INTR_SOURCE); sxT = timer_new_ns(QEMU_CLOCK_VIRTUAL, sxTimer, NULL); cadT = timer_new_ns(QEMU_CLOCK_VIRTUAL, cadTimer, NULL);
    map(m, &gpOps, 0, "hail.gpio", 0x60004000, 0x800); map(m, &spOps, 0, "hail.spi2", 0x60024000, 0x400); map(m, &spOps, 1, "hail.spi3", 0x60025000, 0x400); map(m, &icOps, 0, "hail.i2c", 0x60013000, 0x200); map(m, &seOps, 0, "hail.sens", 0x60008800, 0x400);
    map(m, &rtOps, 4, "hail.rtc1", 0x60008004, 0x18); map(m, &rtOps, 0x3C, "hail.rtc2", 0x6000803C, 0x14); map(m, &rtOps, 0x130, "hail.rtc3", 0x60008130, 4);
    sock = box("air"); ctl = box("ctl"); qemu_set_fd_handler(sock, airIn, NULL, NULL); qemu_set_fd_handler(ctl, order, NULL, NULL);
}
