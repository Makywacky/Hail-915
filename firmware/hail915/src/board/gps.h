// Reads the GPS module's text (NMEA RMC, GGA and GST lines).
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct Gps {
  bool ok = false; int32_t lat = 0, lon = 0; float kmh = 0, course = -1, hdop = 1, err = 0; int sats = 0; uint32_t epoch = 0, lines = 0; int ms = 0; char b[100]; int n = 0;
  static int32_t deg(const char* v, const char* h) { double d = atof(v); int g = (int)(d / 100); d = g + (d - g * 100) / 60; return (int32_t)((*h == 'S' || *h == 'W' ? -d : d) * 1e7); }
  static uint32_t unix(int y, int m, int d, int h, int mi, int s) { y -= m <= 2; int e = y / 400, yo = y - e * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; int32_t days = e * 146097 + yo * 365 + yo / 4 - yo / 100 + doy - 719468; return (uint32_t)days * 86400u + h * 3600 + mi * 60 + s; }
  bool feed(char c) {                                      // true when a full position line came in
    if (c == '$') n = 0; if (c != '\r' && c != '\n') { if (n < 99) b[n++] = c; return false; } b[n] = 0; int len = n; n = 0; char* st = strrchr(b, '*'); if (len < 10 || b[0] != '$' || !st) return false;
    uint8_t x = 0; for (char* q = b + 1; q < st; q++) x ^= *q; if (x != strtol(st + 1, nullptr, 16)) return false; *st = 0; lines++;
    char* f[20]; int k = 0; f[k++] = b; for (char* q = b; *q && k < 20; q++) if (*q == ',') { *q = 0; f[k++] = q + 1; }
    if (!strcmp(b + 3, "GGA") && k > 7) { sats = atoi(f[7]); hdop = k > 8 && *f[8] ? atof(f[8]) : 1; return false; }
    if (!strcmp(b + 3, "GST") && k > 7) { float a = atof(f[6]), o = atof(f[7]); err = sqrtf(a * a + o * o); return false; }      // how far off the chip itself thinks it is, in metres
    if (strcmp(b + 3, "RMC") || k < 10) return false; ok = *f[2] == 'A'; if (!ok) return true; lat = deg(f[3], f[4]); lon = deg(f[5], f[6]); kmh = atof(f[7]) * 1.852f; course = *f[8] ? atof(f[8]) : -1;      // -1: it does not say which way
    if (strlen(f[1]) >= 6 && strlen(f[9]) >= 6) { int t = atoi(f[1]), d = atoi(f[9]); const char* q = strchr(f[1], '.'); ms = q ? (int)(atof(q) * 1000 + .5) : 0; epoch = unix(2000 + d % 100, d / 100 % 100, d / 10000, t / 10000, t / 100 % 100, t % 100); } return true;
  }
};
