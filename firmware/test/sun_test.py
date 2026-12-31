# Times to compare with: sunrise and sunset from the program "astral" (pip install astral), clocks from the time zone data of Python, the moon from "ephem" (pip install ephem)
import random, datetime as D, zoneinfo, sys, ephem
from astral import Observer
from astral.sun import sunrise, sunset
random.seed(int(sys.argv[1]) if len(sys.argv) > 1 else 1); U = D.timezone.utc
for i in range(1500):
    la, lo = (random.uniform(-60, 63), random.uniform(-179, 179)) if i % 2 else (random.uniform(42, 57), random.uniform(-95, -74)); off = round(lo / 15); day = D.date(2026, 1, 1) + D.timedelta(random.randrange(3650))
    mid = D.datetime(day.year, day.month, day.day, tzinfo=D.timezone(D.timedelta(hours=off))); o = Observer(la, lo)
    try: r, s = sunrise(o, day, tzinfo=mid.tzinfo), sunset(o, day, tzinfo=mid.tzinfo)
    except ValueError: continue
    if not mid <= r < s < mid + D.timedelta(1): continue
    print("S %.6f %.6f %d %d %d" % (la, lo, mid.timestamp(), r.timestamp(), s.timestamp()))
print("S 75 -90 %d 0 0" % D.datetime(2027, 6, 20, 6, tzinfo=U).timestamp()); print("S 75 -90 %d 0 0" % D.datetime(2027, 12, 20, 6, tzinfo=U).timestamp())
for z, name in {0: "America/Toronto", 2: "America/Regina", 5: "America/Halifax", 6: "America/St_Johns", 7: "America/New_York", 8: "America/Chicago", 9: "America/Denver", 10: "America/Los_Angeles", 11: "America/Anchorage", 12: "Europe/London", 13: "Europe/Amsterdam", 14: "Europe/Helsinki", 15: "UTC"}.items():
    Z = zoneinfo.ZoneInfo(name); t = []
    for y in range(2026, 2037): t += [random.randrange(int(D.datetime(y, 1, 1, tzinfo=U).timestamp()), int(D.datetime(y + 1, 1, 1, tzinfo=U).timestamp())) for _ in range(20)]
    last = None
    for h in range(int(D.datetime(2026, 1, 1, tzinfo=U).timestamp()), int(D.datetime(2031, 1, 1, tzinfo=U).timestamp()), 1800):      # around every change of the clock
        o = D.datetime.fromtimestamp(h, Z).utcoffset()
        if last is not None and o != last: t += [h - 60, h, h + 60, h - 1800]
        last = o
    for x in t: print("C %d %d %s" % (z, x, D.datetime.fromtimestamp(x, Z).strftime("%Y%m%d%H%M")))
for i in range(1500):
    t = random.randrange(1767225600, 2082758400); m = ephem.Moon(ephem.Date(25567.5 + t / 86400)); now = m.phase; m.compute(ephem.Date(25567.5 + t / 86400 + .01)); print("M %d %.3f %d" % (t, now, m.phase > now))
