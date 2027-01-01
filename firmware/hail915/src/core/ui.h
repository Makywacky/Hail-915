// The screens: chats, friends, map and me. Draws into a 320 x 480 buffer and takes touches.
#pragma once
#include "finder.h"
#include "gfx.h"
#include "look.h"
#include "lines.h"
#include "node.h"
#include "sun.h"
#include "words.h"
constexpr int TILE = 512 + 256 * 256;                    // a 256-colour palette (16-bit colours), then one byte per pixel
struct UiHal { virtual bool readTile(int z, int x, int y, uint8_t* to) = 0; virtual void buzz() {} virtual void play(uint32_t number, uint16_t seq) {}
  virtual void click() {}                                  // a very short buzz under the finger
  virtual void beep(int hz, int ms, bool sound, bool buzz) {}      // while looking for a friend
  virtual void keepLook(const void*, size_t) {} virtual size_t lookKept(void*, size_t) { return 0; }
  virtual void keepTrack(const void*, size_t) {} virtual size_t trackKept(void*, size_t) { return 0; } virtual ~UiHal() {} };
// The way walked, and the pin. Places are kept the way the map needs them: 0 to 2^32 from west to east and from north to south, steps of 1 cm
struct Track { static constexpr uint32_t MAGIC = 0x316B7254; static constexpr int SIZE = 600; uint32_t magic = MAGIC; int32_t step = 20, pinLat = 0, pinLon = 0; uint16_t n = 0; uint8_t pin = 0, spare = 0; struct P { uint32_t x, y; } p[SIZE]; };
struct Ui {
  Ui(msg::Node& n, msg::Hal& h, UiHal& u, uint16_t* px) : g(px), me(n), hal(h), io(u) { applyLook(); }
  void begin();                                          // the look that was kept
  void touch(int kind, int x, int y);                    // 0 down, 1 move, 2 up
  void letGo() { down = false; pressed = -1; dirty = true; }      // forget the press that is going on
  int zoom() const { return mz; }
  // Which way you look, in degrees from true north, below 0 when nobody knows. compass: 0 this board has none, 1 it has to be set up first, 2 fine, 3 something magnetic is close
  float facing = -1; uint8_t compass = 0; int turning = -1; bool wantTurn = false;      // turning: percent of the set-up that is done. wantTurn: a button asked to start it, or to stop it while it runs
  Finder finder; bool finding() const { return page == FIND && me.trial.who && me.trial.find; } void seek();      // seek: call it all the time
  bool draw();                                           // true when the picture changed, and then only in the lines from top to bottom
  Roll roll;                                             // a list has moved: the panel can do that by itself
  int top = 0, bottom = H; bool moving() const { return (sheet == PULL && edge != edgeTo) || sheet == GLIDE || speed != 0 || tilesMove; }      // moving: draw again as soon as possible
  Look look; bool motion = false, bySteps = false, lamp = false, torch = false, cover = false; void keepNow(); void applyLook_() { lookDirty = true; applyLook(); }      // lamp: this board has a real light, otherwise the torch is a white screen. cover: the page of the torch is over everything. applyLook_: after a change from outside
  void behind() { follows(); remind(); if (lookDirty) keepNow(); if (trackDirty && hal.ms() - trackAt > 300000) keepNow(); }      // the screen is dark: the way walked goes on
  bool torchOff() { bool was = torch; if (was) { torch = cover = down = false; onCover = 0; dirty = sheetStale = true; } return was; }      // true when it was on: then a press of Talk does nothing else
  void settle() { sheet = SHUT; cover = false; onCover = 0; torch &= lamp; speed = 0; down = false; pressed = -1; dirty = true; }      // the screen went dark
  int battery = 0; bool charging = false, radioOk = true, cardOk = true; int satellites = 0;
  int8_t noise[50] = {0}; uint32_t mended = 0;            // how loud each radio channel is in dBm (0 = not measured yet), and how many damaged packets were put right
  int code = -1; bool phone = false;                     // pairing code to show, and whether a phone is connected
  char banner[40] = {0}; uint8_t bannerKind = 0;         // over the title: 0 you talk, 1 they talk, 2 only news
  void noticed() { remindAt = 0; }              // you have seen that there is something new
  int waiting() const { int n = 0; for (int i = 0; i < me.nContacts; i++) n += me.contacts[i].unread + (me.contacts[i].state == msg::ASKS_ME); return n; }       // unread texts and requests
  bool unseen = false;                                   // a text switched the screen on: it does not count as read until someone touches the Hail
  uint32_t talkTo() const { return page == CHAT || page == CONTACT || page == QUICKP ? who : lastTalk; } uint32_t lastTalk = 0;    // whom the Talk button is for
  void moved() { if ((page == MAP || page == ME) && me.fix.kmh != kmhShown && hal.ms() - kmhAt > 1000) { kmhShown = me.fix.kmh; kmhAt = hal.ms(); dirty = true; } if (page == MAP && me.fix.ok) { double m = 156543 * cos(me.fix.lat * 1.745e-9) / (1 << mz); msg::Fix f; f.ok = true; f.lat = drawnLat; f.lon = drawnLon; if (msg::metres(me.fix, f) > m) { drawnLat = me.fix.lat; drawnLon = me.fix.lon; dirty = true; } } } uint8_t kmhShown = 0; uint32_t kmhAt = 0; int32_t drawnLat = 0, drawnLon = 0;      // on the map every dot counts
  void mapsChanged() { for (Slot& s : slot) { s.ok = false; s.z = -1; s.used = 0; } for (Miss& m : miss) m.z = -1; dirty = true; }      // new tiles on the card
  void ownNumber(); void keypad(); void goTo(double lat, double lon, int zoom);           // map start position
 private:
  enum Page { SETUP, CHATS, FRIENDSP, MAP, ME, CHAT, CONTACT, ADD, NAME, NEARBYP, SHARE, SETTINGS, OWNNUM, QUICKP, LOOKP, EASY, TIPS, TIP, AIR, PINP, SUNP, TRIALP, FIND, COMPASSP };
  enum Act { NOTHING, KEY, SHIFT, SYMS, BACKSP, DONE, TAB, OPENCHAT, OPENCONTACT, OPENADD, OPENNEARBY, DIGIT, ADDNEXT, ACCEPTA, DECLINE, SENDT, BACK, RENAME, REMOVEA, SHAREA, SHAREFOR, STOPA, ONMAP, ZIN, ZOUT, LOCATE, FIT, PICK, EDITME, NEWNUM, VISIBLE, SEARCH, ASKNEAR, STOPALL, RELAY, HAND, TALKMODE, VOLUME, PLAY, OPENSET, SAMECODE, OPENNUM, TAKENUM, OPENQUICK, QUICK, SET, CYCLE, TILEA, BRIGHT, PANEL, OPENLOOK, OPENEASY, OPENTIPS, OPENTIP, UNFOLD, SHUTSHEET, WORD, OPENAIR, TRAIL, PINCARD, SENDPIN, DROPPIN, PINTO, SHOWPIN, OPENSUN, OPENTRIAL, TRIALGO, TRIALMAP, BUBBLE, PASSON, AGAIN, FORGET, SHUTMENU, MYSHARE, OPENFIND, FINDSOUND, FINDBUZZ, ASKWHERE, OPENCOMPASS, TURNIT };
  enum Field { F_THEME, F_ACCENT, F_FAMILY, F_SIZE, F_BOLD, F_SHAPE, F_CALM, F_BIGKEYS, F_KEYBUZZ, F_STAY, F_STRONG, F_WORDS, F_ZONE, F_SUMMER, F_HOURS, F_DUSK, F_AGAIN, F_POWER, F_LIFT };
  struct Hit { int16_t x, y, w, h; uint8_t act; int32_t arg; };
  Gfx g; msg::Node& me; msg::Hal& hal; UiHal& io;
  // The look. The names are the same as in the drawing code: colours, and letters by the size they have when nothing is enlarged
  uint16_t BG, CARD, CARD2, INK, DIM, HOT, ONHOT, GOOD, BAD, MINE; struct Type { const Font* p; operator const Font&() const { return *p; } } F13, F16, B16, B22, B34; int BAR = 58, LISTH = 0;
  void applyLook(); void set(Field f, int v); bool lookDirty = false; uint32_t lookAt = 0; int rad(int r) const { return look.shape == 1 ? r * 2 : look.shape == 2 ? r / 5 + 1 : r; }
  const Font& fit(const char* s, const Font& f, int w) const;      // a smaller size when it does not fit
  int S() const { return F13.p->line; } int L() const { return F16.p->line; }      // heights of a line
  void mid(int x, int y, int w, int h, const char* s, const Font& f, uint16_t c) { const Font& q = fit(s, f, w); g.text(x + (w - widthOf(s, q)) / 2, y + (h - q.line) / 2 + 1, s, q, c, w); }
  // The sheet with quick settings that comes down from the top. It stays in place while its lower edge moves, like a blind: then only a few lines change with every picture,
  // and the screen can follow the finger although a whole picture takes it 60 to 140 ms. It is drawn once in a picture of its own.
  enum Sheet : uint8_t { SHUT, PULL, GLIDE, OPEN } sheet = SHUT; uint16_t *under = nullptr, *over = nullptr; bool pull = false, sheetStale = false; int edge = 0, edgeShown = 0, edgeFrom = 0, edgeTo = 0, grab = 0, shade = 0; uint32_t glideAt = 0, glideMs = 0; float flick = 0; uint32_t movedAt = 0, pulledAt = 0; bool sliderStale = false;
  static constexpr int SHEET = 432, CAP = 24, NTILES = 8; float lit[NTILES] = {0}; bool tilesMove = false, sliding = false; uint32_t tileAt = 0;
  bool pullZone(int y) const { return code < 0 && !cover && y < (page == MAP ? 44 : TOPH); } static constexpr int TOPH = 52; void startSheet(); void glide(int to); bool drawSheet(uint32_t now); void renderPage(); void renderSheet(); void tileAtlas(int i, bool animate); bool tileOn(int i) const; void tilePress(int i); void compose(int from, int to); void slide(int x);
  void icon(int i, float x, float y, uint16_t c, uint16_t b); void slider(int y); void battIcon(int x, int y);
  struct { bool on = false; uint32_t number = 0; uint16_t seq = 0; msg::Sent state = msg::INCOMING; } menu; int menuAt() const; void menuCard(int i); char passOn[msg::TEXT_LEN + 1] = {0};      // what can be done with a message, after holding it
  bool folded = false;                                   // the keyboard of a chat is out of the way
  float speed = 0; uint32_t scrollAt = 0;                // a list goes on by itself for a moment after a push
  int areaB = 0, rollAt = 0; uint32_t rollKey = 0; int rollPage = -1; void area(int h) { areaB = TOPH + h; g.clip(0, TOPH, W, h); }      // the part of the page that scrolls
  Page page = CHATS, tab = CHATS, backTo = CHATS; uint32_t who = 0;
  Hit hits[72]; int nHits = 0; int pressed = -1; int downX = 0, downY = 0, lastX = 0, lastY = 0; bool down = false, drag = false;
  int scroll = 0, scrollMax = 0; bool stick = true;
  struct Draft { uint32_t who = 0; char s[msg::TEXT_LEN + 1] = {0}; } draft[6]; int draftN = 0; char* draftOf(uint32_t who, bool make);      // half-typed texts, one for each of the last few chats
  uint32_t heldAt = 0; bool held = false;                // "del" goes on while it is held
  words::Choice offer; char offerFor[msg::TEXT_LEN + 1] = {1, 0}; void offerWords();      // up to three words over the keyboard
  char edit[msg::TEXT_LEN + 1] = {0}; bool shift = true, syms = false; char dial[8] = {0}; bool sure = false; uint32_t sureAt = 0;
  double mx = .5, my = .5; int mz = 13; bool follow = true, placed = false; uint32_t pick = 0;
  struct Slot { int z = -1, x = 0, y = 0; bool ok = false; uint32_t used = 0; uint8_t* d = nullptr; }; static constexpr int SLOTS = 16; Slot slot[SLOTS]; uint32_t useN = 0;
  struct Miss { int z = -1, x = 0, y = 0; } miss[48]; int missN = 0; bool mapMore = false; uint32_t loadingFrom = 0;      // mapMore: tiles are still to be read
  bool dirty = true; uint32_t seen = 0, drawnAt = 0; int unreadWas = 0; uint32_t remindAt = 0; int reminded = 0; void remind();
  void hit(int x, int y, int w, int h, Act a, int32_t arg = 0); void tint(int x, int y, int w, int h, int r); int onCover = 0;
  bool own = false; bool isDown(int a, int32_t arg) { bool p = down && pressed >= 0 && pressed < 72 && hits[pressed].act == a && hits[pressed].arg == arg; own |= p; return p; }      // own: the drawing code shows the press itself
  void doit(Act a, int32_t arg); void open(Page p); void typed(const char* s);
  void openMenu(int i); uint16_t waitSeq = 0; uint32_t waitWho = 0, waitAt = 0; Page airFrom = SETTINGS, tipsFrom = SETTINGS;
  const char* mapNote = nullptr; uint32_t mapNoteEnd = 0; void note(const char* s, uint32_t ms) { mapNote = s; mapNoteEnd = hal.ms() + ms; dirty = true; }      // what a button of the map did, for a moment
  bool button(int x, int y, int w, const char* s, Act a, int32_t arg = 0, int style = 0);
  void header(const char* title, bool back); void tabs(); void keyboard(const char* done, bool can); void field(int x, int y, int w, const char* hint);
  void face(float x, float y, float r, const msg::Contact& c); void chevron(int x, int y, bool left, uint16_t c); void tick(int x, int y, uint16_t c);
  void lookPage(); void easyPage(); void tipsPage(); void tipPage(); int tipN = 0; int kbTop() const { return look.bigKeys ? 256 : 300; }
  void segments(int y, const char* const* names, int n, int on, Field f, bool letters = false); int toggle(int y, const char* name, const char* about, bool on, Act a, int32_t arg); int toggle(int y, const char* name, const char* about, bool on, Field f) { return toggle(y, name, about, on, SET, f << 8 | !on); } int entry(int y, const char* name, const char* about, Act a); int section(int y, const char* s);
  void setup(); void chats(); void friends(); void map(); void mePage(); void settingsPage(); void chat(); void contact(); void add(); void nameIt(); void nearbyPage(); void sharePage(); void quickPage(); void airPage(); void pinPage(); void sunPage(); void trialPage(); void findPage(); void compassPage(); void ring(float x, float y, float r, float way, bool known, uint16_t c, bool letters = true); uint16_t findN = 0; uint32_t seekAt = 0, askedAt = 0; float facingShown = -1; Page compassFrom = ME; double turned() const { return look.turnMap && facing >= 0 ? facing * .017453292519943295 : 0; } void toWorld(double x, double y, double& a, double& b) const { double t = turned(), c = cos(t), s = sin(t); a = x * c - y * s; b = x * s + y * c; }
  // The clock and the sun
  bool clockText(uint32_t utc, char* o) const; bool sunToday(sun::Day& d) const; void daylight(uint32_t now); uint32_t duskAt = 0;
  Track track; bool trackDirty = false, pinOpen = false; uint32_t trackAt = 0; msg::Fix lastFix; void follows(); void trail(double s, int h); static bool placeIn(const char* s, msg::Fix& f);
  const uint8_t* tile(int z, int x, int y); void mapTiles(int h); void centre(const msg::Fix& f); void away(const msg::Contact& c, char* o, size_t n); void ago(uint32_t ms, char* o, size_t n);
  struct Title { char s[msg::NAME_LEN + 12]; }; Title titled(const msg::Contact& c);      // the name, or the number of someone without one
  bool gap(int i, char* o, size_t n);                    // how long ago, over the first message after a pause
  void empty(const char* a, const char* b, int y);
  int wrap(int x, int y, int w, const char* s, const Font& f, uint16_t c, bool paint, int* widest = nullptr);
};
