// The screens: chats, friends, map and me. Draws into a 320 x 480 buffer and takes touches.
#pragma once
#include "gfx.h"
#include "node.h"
constexpr int TILE = 512 + 256 * 256;                    // a 256-colour palette (16-bit colours), then one byte per pixel
struct UiHal { virtual bool readTile(int z, int x, int y, uint8_t* to) = 0; virtual void buzz() {} virtual void play(uint32_t number, uint16_t seq) {} virtual ~UiHal() {} };
struct Ui {
  Ui(msg::Node& n, msg::Hal& h, UiHal& u, uint16_t* px) : g(px), me(n), hal(h), io(u) {}
  void touch(int kind, int x, int y);                    // 0 down, 1 move, 2 up
  void letGo() { down = false; pressed = -1; dirty = true; }      // forget the press that is going on
  int zoom() const { return mz; }
  bool draw();                                           // true when the picture changed
  int battery = 0; bool charging = false, radioOk = true, cardOk = true; int satellites = 0;
  int code = -1; bool phone = false;                     // pairing code to show, and whether a phone is connected
  char banner[40] = {0}; uint8_t bannerKind = 0;         // over the title: 0 you talk, 1 they talk, 2 only news
  int waiting() const { int n = 0; for (int i = 0; i < me.nContacts; i++) n += me.contacts[i].unread + (me.contacts[i].state == msg::ASKS_ME); return n; }       // unread texts and requests
  bool unseen = false;                                   // a text switched the screen on: it does not count as read until someone touches the Hail
  uint32_t talkTo() const { return page == CHAT || page == CONTACT || page == QUICKP ? who : lastTalk; } uint32_t lastTalk = 0;    // whom the Talk button is for
  void mapsChanged() { for (Slot& s : slot) { s.ok = false; s.z = -1; s.used = 0; } for (Miss& m : miss) m.z = -1; dirty = true; }      // new tiles on the card
  void ownNumber(); void keypad(); void goTo(double lat, double lon, int zoom);           // map start position
 private:
  enum Page { SETUP, CHATS, FRIENDSP, MAP, ME, CHAT, CONTACT, ADD, NAME, NEARBYP, SHARE, SETTINGS, OWNNUM, QUICKP };
  enum Act { NOTHING, KEY, SHIFT, SYMS, BACKSP, DONE, TAB, OPENCHAT, OPENCONTACT, OPENADD, OPENNEARBY, DIGIT, ADDNEXT, ACCEPTA, DECLINE, SENDT, BACK, RENAME, REMOVEA, SHAREA, SHAREFOR, STOPA, ONMAP, ZIN, ZOUT, LOCATE, FIT, PICK, EDITME, NEWNUM, VISIBLE, SEARCH, ASKNEAR, STOPALL, RELAY, HAND, TALKMODE, VOLUME, PLAY, OPENSET, SAMECODE, OPENNUM, TAKENUM, OPENQUICK, QUICK };
  struct Hit { int16_t x, y, w, h; uint8_t act; int32_t arg; };
  Gfx g; msg::Node& me; msg::Hal& hal; UiHal& io;
  Page page = CHATS, tab = CHATS, backTo = CHATS; uint32_t who = 0;
  Hit hits[72]; int nHits = 0; int pressed = -1; int downX = 0, downY = 0, lastX = 0, lastY = 0; bool down = false, drag = false;
  int scroll = 0, scrollMax = 0; bool stick = true;
  struct Draft { uint32_t who = 0; char s[msg::TEXT_LEN + 1] = {0}; } draft[6]; int draftN = 0; char* draftOf(uint32_t who, bool make);      // half-typed texts, one for each of the last few chats
  uint32_t heldAt = 0; bool held = false;                // "del" goes on while it is held
  char edit[msg::TEXT_LEN + 1] = {0}; bool shift = true, syms = false; char dial[8] = {0}; bool sure = false; uint32_t sureAt = 0;
  double mx = .5, my = .5; int mz = 13; bool follow = true, placed = false; uint32_t pick = 0;
  struct Slot { int z = -1, x = 0, y = 0; bool ok = false; uint32_t used = 0; uint8_t* d = nullptr; }; static constexpr int SLOTS = 12; Slot slot[SLOTS]; uint32_t useN = 0;
  struct Miss { int z = -1, x = 0, y = 0; } miss[48]; int missN = 0;
  bool dirty = true; uint32_t seen = 0, drawnAt = 0; int unreadWas = 0;
  void hit(int x, int y, int w, int h, Act a, int32_t arg = 0);
  void doit(Act a, int32_t arg); void open(Page p); void typed(const char* s);
  bool button(int x, int y, int w, const char* s, Act a, int32_t arg = 0, int style = 0);
  void header(const char* title, bool back); void tabs(); void keyboard(int y, const char* done, bool can); void field(int x, int y, int w, const char* hint);
  void face(float x, float y, float r, const msg::Contact& c); void chevron(int x, int y, bool left, uint16_t c); void tick(int x, int y, uint16_t c);
  void setup(); void chats(); void friends(); void map(); void mePage(); void settingsPage(); void chat(); void contact(); void add(); void nameIt(); void nearbyPage(); void sharePage(); void quickPage();
  const uint8_t* tile(int z, int x, int y); void mapTiles(int h); void centre(const msg::Fix& f); void away(const msg::Contact& c, char* o, size_t n); void ago(uint32_t ms, char* o, size_t n);
  struct Title { char s[msg::NAME_LEN + 12]; }; Title titled(const msg::Contact& c);      // the name, or the number of someone without one
  bool gap(int i, char* o, size_t n);                    // how long ago, over the first message after a pause
  void empty(const char* a, const char* b, int y);
  int wrap(int x, int y, int w, const char* s, const Font& f, uint16_t c, bool paint, int* widest = nullptr);
};
