// Which way you are looking, also standing still: a magnetometer (board v18 from draft 16 on), the turning sensor and the map of the Earth's magnetic field together.
// The magnetometer alone is slow and is fooled by metal, magnets and currents. So turning is followed with the turning sensor, and the needle only pulls that right while the field looks like the Earth's.
// Axes as in motion.h. Flat in the hand the top edge counts, upright the back of the Hail: both are where you look.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "steady.h"
#include "wmm.h"
// What the magnets and the steel of the Hail itself do to the measurement: a shift, and a stretch. Found by turning it in all directions, kept in memory
struct Magnet { static constexpr uint32_t MAGIC = 0x3267614D; uint32_t magic = 0; float off[3] = {0}, m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, rest = 0, east = 0, dip = NAN, size = .5f;      // m: makes the length 1, and puts the axes right. rest: how far the points are from that on average
  bool ok() const { float s = off[0] + off[1] + off[2]; for (float v : m) s += v; return magic == MAGIC && isfinite(s) && rest < .1f; }
  void put(const float* r, float* o) const { float x = r[0] - off[0], y = r[1] - off[1], z = r[2] - off[2]; for (int i = 0; i < 3; i++) o[i] = m[3 * i] * x + m[3 * i + 1] * y + m[3 * i + 2] * z; }
};
// Collects points while the Hail is turned, and lays an egg shape through them
struct Turning {
  static constexpr int MAX = 200; float p[MAX][6]; int n = 0;      // the field, and what points up
  static constexpr int ENOUGH = 20;                        // of 24 parts of a ball
  void clear() { n = 0; }
  // true when there is a new point. size: how strong the field should be, in the same unit
  bool add(const float* r, const float* up, float size) { float gap = size * .22f; for (int i = 0; i < n; i++) { float a = p[i][0] - r[0], b = p[i][1] - r[1], c = p[i][2] - r[2]; if (a * a + b * b + c * c < gap * gap) return false; }
    if (n == MAX) { memmove(p, p + 1, sizeof p - sizeof *p); n--; } memcpy(p[n], r, 12); memcpy(p[n++] + 3, up, 12); return true; }
  static bool solve(double a[10][11], int n) { for (int i = 0; i < n; i++) { int b = i; for (int k = i + 1; k < n; k++) if (fabs(a[k][i]) > fabs(a[b][i])) b = k; if (fabs(a[b][i]) < 1e-9) return false; if (b != i) for (int j = 0; j <= n; j++) { double t = a[i][j]; a[i][j] = a[b][j]; a[b][j] = t; }
      for (int k = 0; k < n; k++) if (k != i) { double f = a[k][i] / a[i][i]; for (int j = i; j <= n; j++) a[k][j] -= f * a[i][j]; } } for (int i = 0; i < n; i++) a[i][n] /= a[i][i]; return true; }
  // egg: 9 numbers, a shifted and stretched ball. Otherwise only shifted
  bool fit(Magnet& o, float size, bool egg) const {
    if (n < 12) return false; double mid[3] = {0}; for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) mid[k] += p[i][k] / (double)n; double a[10][11] = {{0}}; const int N = egg ? 9 : 4;
    for (int i = 0; i < n; i++) { double x = (p[i][0] - mid[0]) / size, y = (p[i][1] - mid[1]) / size, z = (p[i][2] - mid[2]) / size, f[10], g; if (egg) { double t[] = {x * x - z * z, y * y - z * z, 2 * x * y, 2 * x * z, 2 * y * z, 2 * x, 2 * y, 2 * z, 1}; memcpy(f, t, sizeof t); g = -(x * x + y * y + z * z); } else { double t[] = {2 * x, 2 * y, 2 * z, 1}; memcpy(f, t, sizeof t); g = -(x * x + y * y + z * z); }
      for (int j = 0; j < N; j++) { for (int k = 0; k < N; k++) a[j][k] += f[j] * f[k]; a[j][N] += f[j] * g; } }
    if (!solve(a, N)) return false; double A[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, b[3], c0; if (egg) { double* v[9]; for (int i = 0; i < 9; i++) v[i] = &a[i][N]; A[0][0] = 1 + *v[0]; A[1][1] = 1 + *v[1]; A[2][2] = 1 - *v[0] - *v[1]; A[0][1] = A[1][0] = *v[2]; A[0][2] = A[2][0] = *v[3]; A[1][2] = A[2][1] = *v[4]; for (int i = 0; i < 3; i++) b[i] = *v[5 + i]; c0 = *v[8]; } else { for (int i = 0; i < 3; i++) b[i] = a[i][N]; c0 = a[3][N]; }
    double s[10][11] = {{0}}; for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) s[i][j] = A[i][j]; s[i][3] = -b[i]; } if (!solve(s, 3)) return false; double c[3] = {s[0][3], s[1][3], s[2][3]}, k = -c0; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) k += c[i] * A[i][j] * c[j]; if (!(k > 1e-6)) return false;
    // the root of the shape: turn it until only the long and short axes are left
    double V[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) A[i][j] /= k;
    for (int go = 0; go < 30; go++) { int i = go % 3 == 2, j = go % 3 == 0 ? 1 : 2; if (fabs(A[i][j]) < 1e-12) continue; double w = .5 * atan2(2 * A[i][j], A[j][j] - A[i][i]), co = cos(w), si = sin(w); for (int q = 0; q < 3; q++) { double u = A[q][i], v = A[q][j]; A[q][i] = co * u - si * v; A[q][j] = si * u + co * v; } for (int q = 0; q < 3; q++) { double u = A[i][q], v = A[j][q]; A[i][q] = co * u - si * v; A[j][q] = si * u + co * v; } for (int q = 0; q < 3; q++) { double u = V[q][i], v = V[q][j]; V[q][i] = co * u - si * v; V[q][j] = si * u + co * v; } }
    double lo = A[0][0], hi = lo; for (int i = 1; i < 3; i++) { if (A[i][i] < lo) lo = A[i][i]; if (A[i][i] > hi) hi = A[i][i]; } if (!(lo > 0) || hi > lo * 4) return false; double M[3][3] = {{0}}; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) for (int q = 0; q < 3; q++) M[i][j] += V[i][q] * sqrt(A[q][q]) * V[j][q];
    Magnet r; r.magic = Magnet::MAGIC; for (int i = 0; i < 3; i++) { r.off[i] = (float)(mid[i] + c[i] * size); for (int j = 0; j < 3; j++) r.m[3 * i + j] = (float)(M[i][j] / size); }
    double e = 0; for (int i = 0; i < n; i++) { float q[3]; r.put(p[i], q); double l = sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]) - 1; e += l * l / n; } r.rest = (float)sqrt(e); o = r; return true;
  }
  // Are the axes of the two chips the way we think? The field comes down at the same angle however the Hail is held, and only with the right axes it looks that way too. 48 ways are possible; another one has to be much better
  void axes(Magnet& m, float dip) const {
    static const uint8_t P[6][3] = {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}, {1, 0, 2}, {0, 2, 1}, {2, 1, 0}}; float best = 9, first = 9; int which = 0; if (dip != dip) dip = 60;
    for (int w = 0; w < 48; w++) { const uint8_t* q = P[w >> 3]; float a = 0, b = 0; for (int i = 0; i < n; i++) { float f[3]; m.put(p[i], f); float d = 0; for (int k = 0; k < 3; k++) d += (w >> k & 1 ? -1 : 1) * f[q[k]] * p[i][3 + k]; a += d / n; b += d * d / n; } float v = b - a * a; if (fabsf(dip) > 20 && (a < 0) != (dip > 0)) v += 1; if (!w) first = v; if (v < best) { best = v; which = w; } }
    if (!which || best > first * .25f) return; Magnet o = m; for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) m.m[3 * k + j] = (which >> k & 1 ? -1 : 1) * o.m[3 * P[which >> 3][k] + j];
  }
  int spread(const Magnet& m) const { uint32_t s = 0; for (int i = 0; i < n; i++) { float q[3]; m.put(p[i], q); int k = 0; for (int j = 1; j < 3; j++) if (fabsf(q[j]) > fabsf(q[k])) k = j; int c = (k * 2 + (q[k] > 0)) * 4 + (q[(k + 1) % 3] > 0) * 2 + (q[(k + 2) % 3] > 0); s |= 1u << c; } int c = 0; for (; s; s &= s - 1) c++; return c; }
};
struct Compass {
  static constexpr float RAD = .0174532925f; Magnet own; Turning* turning = nullptr; int done = 0;      // done: how far the turning is, in percent
  float n[3] = {0}; bool have = false; uint32_t at = 0, goodAt = 0, badAt = 0; bool odd = false; bool fresh = false;      // n: where north is, seen from the Hail. odd: the field does not look like the Earth's. fresh: there is something new to keep
  double whereLat = 999, whereLon = 0;
  void where(double lat, double lon, double year) { if (fabs(lat - whereLat) < .3 && fabs(lon - whereLon) < .3) return; whereLat = lat; whereLon = lon; if (year < 2025 || year > 2032) year = 2027; wmm::Field f = wmm::at(lat, lon, year); fresh |= own.ok() && !(fabsf(own.east - f.east) < 1 && fabsf(own.dip - f.dip) < 2); own.east = f.east; own.dip = f.dip; own.size = f.gauss; }      // kept for the next start without GPS
  // with every measurement of the motion sensor, after Steady has had it
  void motion(uint32_t now, float gx, float gy, float gz, const Steady& s) {
    float dt = (int32_t)(now - at) / 1000.f; at = now; if (dt <= 0 || dt > .5f) return; float m = sqrtf(s.ux * s.ux + s.uy * s.uy + s.uz * s.uz); if (!have || m < .1f) return; float up = s.bias - (s.lean[0] * s.ux + s.lean[1] * s.uy + s.lean[2] * s.uz) / m;
    float wx = (gx - s.lean[0] - up * s.ux / m) * RAD * dt, wy = (gy - s.lean[1] - up * s.uy / m) * RAD * dt, wz = (gz - s.lean[2] - up * s.uz / m) * RAD * dt, x = n[0], y = n[1], z = n[2]; n[0] = x - (wy * z - wz * y); n[1] = y - (wz * x - wx * z); n[2] = z - (wx * y - wy * x); float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l < .1f) { have = false; return; } for (float& v : n) v /= l;
  }
  // with every measurement of the magnetometer, in gauss. calm: no speaker, motor or radio at work, which would bend the field
  void field(uint32_t now, const float* r, bool calm, const Steady& s) {
    if (!calm || !s.up) return; if (turning) { turn(r, s); return; } if (!own.ok()) return; float q[3]; own.put(r, q); float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]), m = sqrtf(s.ux * s.ux + s.uy * s.uy + s.uz * s.uz); if (l < .05f || m < .1f) return;
    float u[3] = {s.ux / m, s.uy / m, s.uz / m}, d = (q[0] * u[0] + q[1] * u[1] + q[2] * u[2]) / l, steep = -asinf(d < -1 ? -1 : d > 1 ? 1 : d) / RAD;
    bool off = fabsf(l - 1) > .2f || (own.dip == own.dip && fabsf(steep - own.dip) > 12) || fabsf(d) > .995f; if (off) { if (!badAt) badAt = now | 1; if (now - badAt > 3000) odd = true; return; } badAt = 0; odd = false;
    float h[3], k = 0; for (int i = 0; i < 3; i++) { h[i] = q[i] / l - d * u[i]; k += h[i] * h[i]; } k = sqrtf(k); for (float& v : h) v /= k; float gap = now - goodAt > 1000 ? 1 : (now - goodAt) / 1000.f; goodAt = now;
    if (!have) { memcpy(n, h, sizeof n); have = true; return; } float w = gap / 1.2f, c = n[0] * h[0] + n[1] * h[1] + n[2] * h[2]; if (w > 1 || c < -.7f) w = 1; l = 0; for (int i = 0; i < 3; i++) { n[i] += (h[i] - n[i]) * w; l += n[i] * n[i]; } l = sqrtf(l); for (float& v : n) v /= l;
  }
  // Degrees clockwise from true north, or -1 when it does not know
  float facing(uint32_t now, const Steady& s) const {
    if (!have || !own.ok() || (int32_t)(now - goodAt) > 60000) return -1; const float ux = s.ux, uy = s.uy, uz = s.uz, e[3] = {n[1] * uz - n[2] * uy, n[2] * ux - n[0] * uz, n[0] * uy - n[1] * ux}, m = sqrtf(ux * ux + uy * uy + uz * uz); if (m < .1f) return -1;
    float a = (n[0] + n[2]) * m, b = e[0] + e[2]; if (a * a + b * b < .04f * m * m) return -1; a = atan2f(b, a) / RAD + own.east; while (a < 0) a += 360; while (a >= 360) a -= 360; return a;      // the top edge and the back together
  }
  void begin() { if (!turning) turning = new Turning; turning->clear(); done = 0; } void stop() { delete turning; turning = nullptr; done = 0; }
  void turn(const float* r, const Steady& s) {
    Turning& t = *turning; float l = sqrtf(s.ux * s.ux + s.uy * s.uy + s.uz * s.uz), up[3] = {s.ux / l, s.uy / l, s.uz / l}; if (!(l > .1f) || !t.add(r, up, own.size) || t.n < 12) return; Magnet m; if (!t.fit(m, own.size, false)) return; int c = t.spread(m); done = c * 100 / Turning::ENOUGH; if (done > 99) done = 99; if (c < Turning::ENOUGH || t.n < 60) return;
    Magnet e; if (t.fit(e, own.size, true) && e.rest < m.rest) m = e; if (m.rest > .06f) { if (t.n >= 120) t.clear(); return; } t.axes(m, own.dip); m.east = own.east; m.dip = own.dip; m.size = own.size; own = m; fresh = true; have = false; odd = false; badAt = 0; stop();
  }
  // Where somebody with this Hail looks: the compass, in a car the way it drives (there is too much steel), and without a compass the way you walked last, turned on with you
  float looks(uint32_t now, const Steady& s, float course, float kmh) const {
    if (s.rides >= 3 && course >= 0 && kmh > 9) return course; float f = facing(now, s); if (f >= 0) return f; if (s.agreed < .5f || !s.courseAt || now - s.courseAt > 120000 || s.rides >= 3) return -1; f = s.yaw; return f < 0 ? f + 360 : f;
  }
  void slept() { have = false; at = 0; goodAt = badAt = 0; odd = false; }
};
