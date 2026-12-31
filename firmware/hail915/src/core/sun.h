// The time of day in a time zone, and when the sun comes up and goes down. Works without internet, from the GPS time and position.
// Clocks in Canada as of the end of 2026: British Columbia, Yukon, Alberta, the Northwest Territories, Saskatchewan and Manitoba no longer change them.
// Laws change: "Summer time" in the settings can be fixed to always or never.
#pragma once
#include <math.h>
#include <stdint.h>
namespace sun {
enum Rule : uint8_t { NONE, AMERICA, EUROPE };
struct Zone { const char* name; int16_t minutes; Rule rule; };        // minutes: standard time, east of Greenwich
constexpr Zone ZONES[] = {{"Ontario, Quebec", -300, AMERICA}, {"Manitoba", -300, NONE}, {"Saskatchewan", -360, NONE}, {"Alberta, NWT", -360, NONE}, {"BC, Yukon", -420, NONE}, {"Atlantic", -240, AMERICA}, {"Newfoundland", -210, AMERICA},
  {"US East", -300, AMERICA}, {"US Central", -360, AMERICA}, {"US Mountain", -420, AMERICA}, {"US Pacific", -480, AMERICA}, {"Alaska", -540, AMERICA}, {"UK, Ireland", 0, EUROPE}, {"Middle Europe", 60, EUROPE}, {"East Europe", 120, EUROPE}, {"World time", 0, NONE}};
constexpr int NZONES = sizeof ZONES / sizeof *ZONES;
constexpr int32_t dayOf(int y, int m, int d) { y -= m <= 2; int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468; }      // days since 1970, for years after 0
constexpr int weekday(int32_t day) { return (day + 4) % 7; }          // 0 is Sunday
struct Local { int y, m, d, hour, minute, week; int32_t day; };
inline Local split(int64_t t) {                                        // t: seconds since 1970, already moved to the zone
  Local r; r.day = (int32_t)(t / 86400); int s = t % 86400; r.hour = s / 3600; r.minute = s / 60 % 60; r.week = weekday(r.day);
  int32_t z = r.day + 719468, era = z / 146097; int doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153; r.d = doy - (153 * mp + 2) / 5 + 1; r.m = mp < 10 ? mp + 3 : mp - 9; r.y = yoe + era * 400 + (r.m <= 2); return r;
}
inline int32_t sunday(int y, int m, int nth) {                         // the nth Sunday of a month, 0: the last one
  if (!nth) { int32_t e = dayOf(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - 1; return e - weekday(e); } int32_t f = dayOf(y, m, 1); return f + (7 - weekday(f)) % 7 + 7 * (nth - 1); }
inline int shift(uint32_t utc, int zone, int summer = 0) {             // minutes to add. summer: 0 by the rule, 1 always, 2 never
  const Zone& z = ZONES[zone < NZONES ? zone : 0]; if (summer) return z.minutes + (summer == 1 ? 60 : 0); if (z.rule == NONE) return z.minutes; int y = split((int64_t)utc + z.minutes * 60).y; int64_t from, to;
  if (z.rule == AMERICA) { from = sunday(y, 3, 2) * 86400LL + 7200 - z.minutes * 60; to = sunday(y, 11, 1) * 86400LL + 3600 - z.minutes * 60; }      // at two o'clock by the clock on the wall
  else { from = sunday(y, 3, 0) * 86400LL + 3600; to = sunday(y, 10, 0) * 86400LL + 3600; }
  return z.minutes + (utc >= from && utc < to ? 60 : 0);
}
struct Day { int64_t rise, set, noon; int always; };                   // seconds since 1970. always: 1 the sun stays up, -1 it stays down
// For the day (in local time) that starts at UTC second "midnight". The formulas of NOAA's solar calculator, good to about a minute away from the poles
inline Day day(double lat, double lon, int64_t midnight) {
  constexpr double R = M_PI / 180; Day o{0, 0, 0, 0}; if (lat > 89.8) lat = 89.8; if (lat < -89.8) lat = -89.8;
  auto place = [&](double t, double& decl, double& eq) {               // t: seconds since 1970
    double T = (t / 86400 - 10957.5) / 36525, L = fmod(280.46646 + T * (36000.76983 + T * .0003032), 360), M = 357.52911 + T * (35999.05029 - .0001537 * T), e = .016708634 - T * (.000042037 + .0000001267 * T);
    double C = sin(M * R) * (1.914602 - T * (.004817 + .000014 * T)) + sin(2 * M * R) * (.019993 - .000101 * T) + sin(3 * M * R) * .000289, om = 125.04 - 1934.136 * T, lam = L + C - .00569 - .00478 * sin(om * R), ep = 23.4392911 - .0130042 * T + .00256 * cos(om * R);
    decl = asin(sin(ep * R) * sin(lam * R)); double y = tan(ep * R / 2); y *= y; eq = 4 / R * (y * sin(2 * L * R) - 2 * e * sin(M * R) + 4 * e * y * sin(M * R) * cos(2 * L * R) - .5 * y * y * sin(4 * L * R) - 1.25 * e * e * sin(2 * M * R)); };
  double mid = floor((midnight + 43200.) / 86400) * 86400 + 43200 - lon * 240, d, q; while (mid < midnight) mid += 86400; while (mid >= midnight + 86400.) mid -= 86400;
  place(mid, d, q); double noon = mid - q * 60; o.noon = (int64_t)noon; double t[2] = {noon, noon};
  for (int k = 0; k < 2; k++) for (int i = 0; i < 4; i++) { place(t[k], d, q); double c = (cos(90.833 * R) - sin(lat * R) * sin(d)) / (cos(lat * R) * cos(d)); if (c > 1 || c < -1) { o.always = c > 1 ? -1 : 1; return o; } t[k] = mid - q * 60 + (k ? 1 : -1) * acos(c) / R * 240; }
  o.rise = (int64_t)t[0]; o.set = (int64_t)t[1]; return o;
}
// How much of the moon is lit, 0 to 1, and whether it is growing. After Meeus, Astronomical Algorithms, chapter 48
struct Moon { double lit; bool growing; };
inline Moon moon(int64_t t) {
  constexpr double R = M_PI / 180; double T = (t / 86400. - 10957.5) / 36525, D = fmod(297.8501921 + 445267.1114034 * T, 360) * R, M = fmod(357.5291092 + 35999.0502909 * T, 360) * R, A = fmod(134.9633964 + 477198.8675055 * T, 360) * R;
  double e = D / R + 6.289 * sin(A) - 2.1 * sin(M) + 1.274 * sin(2 * D - A) + .658 * sin(2 * D) + .214 * sin(2 * A) + .11 * sin(D); e = fmod(e, 360); if (e < 0) e += 360; return {(1 - cos(e * R)) / 2, e < 180};
}
}
