// Three Hails in one browser page. The same program as on the ESP32, on the radio simulator of the tests: 50 channels, hopping, collisions, jammers.
// Built by demo/build.sh.
#define main hop_main
#include "../firmware/test/hop_test.cpp"
#undef main
#include "../firmware/hail915/src/core/ui.h"
#include <map>
#define EX(n) extern "C" __attribute__((export_name(#n)))
extern "C" __attribute__((import_module("env"), import_name("tile"))) int js_tile(int z, int x, int y, uint8_t* to);
static uint32_t epoch0 = 0; static const int N = 3; static World* w; static double lat[N] = {52.0907, 52.0951, 52.0842}, lon[N] = {5.1214, 5.1105, 5.1290};
struct Hail : Unit, UiHal {
  Ui* ui = nullptr; uint16_t px[W * H]; bool down = false, wantSleep = false; uint32_t shownAt = 0;
  uint32_t epoch() override { return epoch0 + (uint32_t)(T / 1000); }
  bool readTile(int z, int x, int y, uint8_t* t) override { return js_tile(z, x, y, t); }
  std::string look; void keepLook(const void* p, size_t k) override { look.assign((const char*)p, k); } size_t lookKept(void* p, size_t k) override { if (look.size() > k) return 0; memcpy(p, look.data(), look.size()); return look.size(); }
  // sound: what sound.h does on the ESP32
  enum Doing { NOTHING, RECORD, LIVE_, CLIP_ } doing = NOTHING; speech::Coder coder; std::vector<int16_t> mic, out; std::vector<uint8_t> now_; size_t at = 0; double free_ = 0; Quality quality = FARQ;
  struct Frame { uint8_t q, quiet, d[45]; }; std::vector<Frame> recorded; std::map<std::pair<uint32_t, uint16_t>, std::vector<uint8_t>> kept;
  void hear(uint32_t from) override { in.start(); doing = LIVE_; coder.fresh(); free_ = T; ui->lastTalk = from; }
  void start(const std::vector<uint8_t>& v) { if (doing == RECORD) return; now_ = v; at = 0; doing = CLIP_; coder.fresh(); free_ = T; }
  void clip(uint32_t from, const uint8_t* p, size_t k) override { auto& v = kept[{from, n->lastClip}]; v.assign(p, p + k); if (!n->clipMode && doing == NOTHING) start(v); }
  void play(uint32_t number, uint16_t seq) override { auto f = kept.find({number, seq}); if (doing != RECORD && !n->talkFrom && f != kept.end()) start(f->second); }
  void audio() override {
    int16_t pcm[640]; Quality q = FARQ;
    if (doing == RECORD) { q = quality; while (mic.size() >= (size_t)speech::SAMPLES[q]) { Frame f; double loud = 0; for (int i = 0; i < speech::SAMPLES[q]; i++) loud += (double)mic[i] * mic[i]; coder.encode(q, mic.data(), f.d); f.q = q; f.quiet = sqrt(loud / speech::SAMPLES[q]) < 120; recorded.push_back(f); mic.erase(mic.begin(), mic.begin() + speech::SAMPLES[q]); } return; }
    if (doing == NOTHING || T < free_) return;
    if (doing == LIVE_) { uint8_t d[45]; auto g = in.next(local(), q, d); if (g == Incoming::DONE) { doing = NOTHING; return; } if (g == Incoming::NOTHING) return; coder.decode(q, g == Incoming::SOUND ? d : nullptr, pcm); }
    else { if (at + 13 > now_.size()) { doing = NOTHING; return; } coder.decode(FARQ, &now_[at], pcm); at += 13; }
    for (int i = 0; i < speech::SAMPLES[q]; i++) out.push_back(ui->look.quiet ? 0 : pcm[i] >> n->volume); free_ = std::max(free_, T - 40) + speech::UNITS[q] * 20;
  }
  // looking for a friend: beeps, and the buzzing for the page
  int buzzMs = 0; void beep(int hz, int ms, bool s, bool b) override { if (b) buzzMs = ms < 50 ? 50 : ms; if (!s || doing != NOTHING) return; int k = ms * 8; for (int i = 0; i < k; i++) out.push_back((int16_t)((14000 >> n->volume) * std::min(1.f, std::min(i, k - i) / 32.f) * sinf(6.2831853f * hz * i / 8000))); }
  // the Talk button: what hail915.ino does
  bool was = false, mine = false, asClip = false; uint32_t startAt = 0, to = 0, newsAt = 0; char news[40] = {0}; std::vector<uint8_t> clip_; uint8_t endWas = 0; Clip clipWas = NO_CLIP;
  void tell(const char* s) { snprintf(news, sizeof news, "%s", s); newsAt = local(); }
  void take() { for (Frame& f : recorded) if (!asClip) n->talkFrame(Quality(f.q), f.d, f.quiet); else if (clip_.size() + 13 <= (size_t)MAX_CLIP) clip_.insert(clip_.end(), f.d, f.d + 13); recorded.clear(); }
  void talk() {
    uint32_t t = local(); if (down != was && (was = down, true)) {
      if (down && ui->torchOff()) n->used();
      else if (down) {
        to = ui->talkTo(); if (!to) for (int i = 0; i < n->nContacts; i++) if (n->contacts[i].state == FRIENDS) to = to ? 1 : n->contacts[i].number; Contact* c = to > 1 ? n->find(to) : nullptr; n->used();
        if (!c) tell("Open a chat first"); else if (c->state != FRIENDS) tell("Not friends yet"); else if (n->talkFrom) tell("Wait until they finish"); else if (n->busyTalking()) tell("Still sending the last one");
        else { asClip = n->clipMode; mine = asClip || n->talkStart(to); if (mine) { ui->lastTalk = to; clip_.clear(); recorded.clear(); mic.clear(); startAt = t; news[0] = 0; endWas = 0; quality = FARQ; doing = RECORD; coder.fresh(); } }
      } else if (mine) { doing = NOTHING; }
    }
    if (mine) {
      take(); quality = asClip ? FARQ : n->quality(); if (down && t - startAt > (asClip ? 38000u : 300000u)) doing = NOTHING;
      if (doing != RECORD) { mine = false; if (!asClip) n->talkStop(); else if (clip_.size() < 6 * 13) tell("Hold Talk while you speak"); else if (!n->sendClip(to, clip_.data(), clip_.size())) tell("Could not send it"); }
    }
    if (n->talkEnd != endWas) { endWas = n->talkEnd; if (endWas == Node::TOO_FAR) tell("They did not hear all of it"); }
    if (n->clipState != clipWas) { clipWas = n->clipState; if (clipWas == ARRIVED) tell("Voice message arrived"); else if (clipWas == FAILED) tell("Voice message did not arrive"); }
    char b[40] = {0}; uint8_t kind = 2; auto name = [&](uint32_t k) { Contact* c = n->find(k); return c && c->name[0] ? c->name : "them"; };
    if (mine && asClip) { snprintf(b, sizeof b, "Recording, %u s", (unsigned)((t - startAt) / 1000)); kind = 0; }
    else if (mine) { snprintf(b, sizeof b, n->talking == Node::LIVE ? "Talking to %s" : "Speak, reaching %s", name(to)); kind = 0; }
    else if (n->talkFrom || doing == LIVE_) { snprintf(b, sizeof b, "%s is talking", name(ui->lastTalk)); kind = 1; }
    else if (doing == CLIP_) snprintf(b, sizeof b, "Playing");
    else if (n->busyTalking()) snprintf(b, sizeof b, n->clipState >= CALLING && n->clipState <= SENDING_FAR ? "Sending voice message" : "Sending the last words");
    else if (n->sought()) snprintf(b, sizeof b, "%s is looking for you", name(n->soughtBy));
    else if (news[0] && t - newsAt < 4000) snprintf(b, sizeof b, "%s", news);
    if (strcmp(b, ui->banner) || kind != ui->bannerKind) { strcpy(ui->banner, b); ui->bannerKind = kind; n->changed++; }
  }
};
static Hail* u[N]; static int jam_ = 0; static double movedAt[N] = {-1e9, -1e9, -1e9}, turnedAt[N] = {0}; static float way_[N] = {20, 120, 300};
static void gps(int i) { Fix f; f.ok = true; f.lat = (int32_t)(lat[i] * 1e7); f.lon = (int32_t)(lon[i] * 1e7); f.battery = u[i]->ui->battery; f.kmh = T - movedAt[i] < 1500 ? 5 : 0; u[i]->n->setFix(f); u[i]->ui->moved(); }
// How strong one hears the other, in dBm: falls with the distance, a bit different on every channel, and weaker with the back turned to them
static int strength(Unit* from, Unit* to) { int a = from->id, b = to->id; Fix p, q; p.lat = (int32_t)(lat[a] * 1e7); p.lon = (int32_t)(lon[a] * 1e7); q.lat = (int32_t)(lat[b] * 1e7); q.lon = (int32_t)(lon[b] * 1e7); double d = std::max(1., metres(q, p)), off = (bearing(q, p) - way_[b]) * .0174532925; int v = (int)(-38 - 28 * log10(d) - 5 * (1 - cos(off)) + (from->n->soft() ? 0 : 12) + (int)(rnd_() % 7) - 3); return v < -118 ? -118 : v; }
static struct Seen { uint32_t nr = 0; int32_t from = 0, speed = 0, n = 0; uint8_t d[256]; } last; static Wave* lastTx[N];
static void run(int ms) {
  for (; ms > 0; ms -= 5) { w->run(5); for (int i = 0; i < N; i++) { Hail& x = *u[i];
      if (!x.asleep) { Ui& q = *x.ui; if (q.wantTurn) { q.wantTurn = false; if (q.turning >= 0) { q.turning = -1; q.compass = 2; } else { q.turning = 0; turnedAt[i] = T; } } if (q.turning >= 0) { int p = (int)((T - turnedAt[i]) / 80); if (p / 4 != q.turning / 4) x.n->changed++; q.turning = p; if (p >= 100) { q.turning = -1; q.compass = 2; } } q.facing = q.turning >= 0 ? -1 : way_[i]; q.seek(); if (x.n->fix.kmh && T - movedAt[i] > 1500) { gps(i); x.n->changed++; } }
      if (!x.asleep) x.talk(); if (x.wantSleep && !x.asleep && !x.l->busy() && !x.tx && x.n->readyToSleep(0)) { x.wantSleep = false; x.asleep = true; x.rx = nullptr; x.stage = 0; x.sniffAt = x.sleptAt = T; x.wakeAt = T + x.n->sleepFor(); }
      if (x.tx && x.tx != lastTx[i]) { last.nr++; last.from = i; last.speed = x.tx->sp; last.n = x.tx->d.size(); memcpy(last.d, x.tx->d.data(), last.n); } lastTx[i] = x.tx; } }
}
EX(start) void start(uint32_t seed, uint32_t epoch) {
  seed_ = seed | 1; epoch0 = epoch; static const char* nm[] = {"Max", "Alex", "Sam"}; w = new World; w->cut.assign(N, std::vector<bool>(N, false));
  w->power = strength;
  w->jam = [](int ch, double t) { return jam_ && (ch * 7 + (int)(t / 60000)) % 50 < jam_; };
  for (int i = 0; i < N; i++) {
    Hail* x = u[i] = new Hail; x->w = w; x->id = i; x->ppm = i * 7 - 7; x->boot = T; x->l = new Link(*x); x->l->begin(x->local()); x->n = new Node(*x); uint32_t r[8]; for (uint32_t& v : r) v = rnd_(); x->n->stir(r, sizeof r); x->n->begin(100 + i); x->n->setName(nm[i]); w->u.push_back(x); w->log.push_back({}); x->gps = true;
    x->ui = new Ui(*x->n, *x, *x, x->px); x->ui->lamp = true; x->ui->compass = 2; x->ui->battery = 82 - i * 13; x->ui->satellites = 9; for (int c = 0; c < 50; c++) x->ui->noise[c] = -119 + (c * 7 + i * 5) % 6 + (c == 31 ? 18 : c > 11 && c < 15 ? 9 : 0); if (i == 1) { x->ui->look.theme = 4; x->ui->look.other = 1; x->ui->look.shape = 1; } if (i == 2) { x->ui->look.theme = 1; x->ui->look.family = 1; } x->ui->applyLook_(); x->ui->keepNow(); x->coder.begin(); gps(i);
  }
  Node &a = *u[0]->n, &b = *u[1]->n, &c = *u[2]->n; run(5000);
  auto friends_ = [&](int i, int j) { u[i]->n->add(u[j]->n->number); for (int k = 0; k < 120 && !(u[j]->n->find(u[i]->n->number)); k++) run(500); u[j]->n->accept(u[i]->n->number); for (int k = 0; k < 200; k++) { run(500); Contact *p = u[i]->n->find(u[j]->n->number), *q = u[j]->n->find(u[i]->n->number); if (p && q && p->k.knowsMe && q->k.knowsMe) break; } };
  friends_(0, 1); friends_(1, 2); b.share(a.number, 0); b.sendText(a.number, "Hey, I turned on live location"); run(12000); a.sendText(b.number, "Got it, I see you on the map"); run(9000); (void)c; w->tx = 0;
}
EX(step) void step(int ms) { run(ms); }
EX(touch) void touch(int d, int k, int x, int y) { if (!u[d]->asleep) { u[d]->n->used(); u[d]->ui->touch(k, x, y); } }
EX(draw) int draw(int d) { return u[d]->ui->draw(); }
EX(pixels) uint16_t* pixels(int d) { return u[d]->px; }
EX(light) int light(int d) { return u[d]->ui->cover && !u[d]->ui->lamp ? 100 : u[d]->ui->look.light; }
EX(moving) int moving(int d) { return !u[d]->asleep && u[d]->ui->moving(); }
EX(hears) void hears(int a, int b, int on) { w->cut[a][b] = w->cut[b][a] = !on; }
EX(jam) void jam(int k) { jam_ = k; }
EX(turn) void turn(int d, double deg) { way_[d] = (float)(deg - 360 * floor(deg / 360)); }
EX(facing) double facing(int d) { return way_[d]; }
EX(latOf) double latOf(int d) { return lat[d]; }
EX(lonOf) double lonOf(int d) { return lon[d]; }
EX(buzz) int buzz(int d) { int k = u[d]->buzzMs; u[d]->buzzMs = 0; return k; }
EX(place) void place(int d, double la, double lo) { lat[d] = la; lon[d] = lo; movedAt[d] = T; gps(d); if (T - u[d]->shownAt > 500) { u[d]->shownAt = T; u[d]->n->changed++; } }
EX(state) int state(int d) { Hail& x = *u[d]; return (x.tx || x.bw ? 1 : 0) | (x.asleep ? 2 : 0) | (x.wantSleep ? 4 : 0) | (x.doing == Hail::RECORD ? 8 : 0) | (x.ui->torch ? 16 : 0); }
EX(power) void power(int d) { Hail& x = *u[d]; if (x.asleep) { w->wake(x, true); x.n->changed++; } else if (x.n->sharingWith()) x.tell("Awake while you share"); else x.wantSleep = !x.wantSleep; }
EX(renew) void renew(int d) { Hail& x = *u[d]; if (x.asleep) w->wake(x, true); x.wantSleep = x.down = x.mine = x.was = false; x.doing = Hail::NOTHING; x.disk.clear(); x.kept.clear(); x.look.clear(); int bat = x.ui->battery; x.n = new Node(x); uint32_t r[8]; for (uint32_t& v : r) v = rnd_(); x.n->stir(r, sizeof r); x.n->begin(200 + rnd_() % 1000); x.ui = new Ui(*x.n, x, x, x.px); x.ui->lamp = true; x.ui->compass = 2; x.ui->begin(); x.ui->battery = bat; x.ui->satellites = 9; x.news[0] = 0; gps(d); }
EX(talk) void talk(int d, int on) { if (u[d]->asleep) { if (on) power(d); return; } u[d]->down = on; }
EX(room) void* room(int bytes) { return malloc(bytes); }
EX(mic) void mic(int d, const int16_t* p, int k) { Hail& x = *u[d]; if (x.doing == Hail::RECORD) x.mic.insert(x.mic.end(), p, p + k); }
EX(sound) int sound(int d, int16_t* p, int most) { auto& o = u[d]->out; int k = std::min(most, (int)o.size()); memcpy(p, o.data(), k * 2); o.erase(o.begin(), o.begin() + k); return k; }
EX(packet) Seen* packet() { return &last; }
