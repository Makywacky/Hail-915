// Do not change the list: how texts are compressed depends on it, see squeeze.h.
// The three words over the keyboard: what is being typed gets finished or, with a gloved finger beside the right key, put right.
// Words this Hail has sent before come first. After them this list, the most likely ones in front. Nothing is ever changed without a press.
#pragma once
#include <stdint.h>
#include <string.h>
namespace words {
static const char LIST[] =
"I you the to a and is it in on at are me my we for of that be have not do will can see what where when here there ok yes no with this just go going get got come coming but so if your up out was all from back now how "
"I'm I'll I've I'd it's don't can't you're we're that's what's where's there's didn't won't isn't let's they're he's she's we'll you'll doesn't wasn't haven't couldn't wouldn't shouldn't aren't we've you've who's "
"am as an or by they he she him her his them us our their who why which one two three four five six seven eight nine ten about after again ago all almost alone along already also always another any anyone anything anywhere around ask away "
"bad battery be because been before behind being best better between big bit both bring bridge break broke broken boat bike bear beach bag bed "
"call called came camp campsite canoe car careful catch change charge check clear climb close closed cold cool cook could couple cross cut cabin case city coffee "
"day dark dead deer did different dinner direction do does dog done door down drink drive driving drop dry during dad deep delay dam doing "
"each early east eat either else empty end enough even evening ever every everyone everything exactly extra eta emergency "
"fall far fast feel feet few field find fine finish finished fire first fish fishing five flat follow food forest forgot found free Friday friend from front full fun fuel fell finally fog forget "
"game gate gave gear getting give given glad gone good great ground group guess guys gas gloves goes goodnight ground "
"had half hand happen happened hard has head hear heard heading heavy hello help hey hi high hike hiking hill hold home hope hot hour hours house huge hungry hurry hurt having happy hit hospital highway "
"ice idea inside instead into island injured "
"job join junction just jacket "
"keep kids kind know knew key keys knife kayak km "
"lake land large last late later leave leaving left less let light like line listen little live long look looking lost lot loud love low lunch launch lookout lift lights "
"made make making man many map marker maybe mean meet meeting meters message middle might mile miles mind mine minute minutes miss Monday money month moon more morning most mountain move moving much mud must mom meat missed "
"name near nearby need needs never new next nice night nobody noon north nothing noise "
"off often okay old once only onto open other over own outside ours o'clock "
"pack park parked parking part pass past path pay people person phone pick picked place plan play please plus point police possible pretty problem pull put pizza portage power probably paddle parents perfect "
"question quick quiet quickly quite "
"radio rain raining ran reach read ready real really received remember rest return ridge right river road rock rocks rope route run running range red rescue repeat ride rough "
"safe said same sat Saturday saw say school second see seen send sent set shelter shop short should show shut sick side sign signal since sit sleep slow small smoke snow some someone something soon sorry sound south spot stand start started station stay staying steep still stop stopped store storm stream street stuck sun Sunday sunset sunrise supplies sure swim summit store stove "
"take taking talk tell ten tent test than thank thanks then these thing things think thirty this those thought through Thursday tick tide time tired today together told tomorrow tonight too took top tower town track traffic trail tree trees tried trip truck true try trying Tuesday turn turned twenty twice two toilet towards tracks "
"under understand until up upstream use used using usually unless "
"very view visit voice van "
"wait waiting walk walked walking want wanted warm was watch water way weather Wednesday week weekend well went were west wet what whatever wheel while white whole wind windy with without wolf wood woods word work working worry would wrong wrote water waterfall won writing "
"yard yesterday yet young yours yellow yeah "
"zero zone "
"accident actually address afternoon air anybody area arrive arrived arriving asleep avalanche awake answer antenna animal ankle apart April August autumn "
"backpack bandage basecamp beautiful began behind below beside birthday bleeding blue bottle bottom bought box boots brother brought building burn bus busy buy black bugs "
"camera cancel careful cave cell centre center certain channel cheap cheers children church clean clearing clothes cloudy coast compass connection contact continue copy corner correct cost count country creek crossing current cliff cloud "
"daughter December decide deliver desk detour difficult dirt distance ditch doctor dollar downhill downstream dropped drove dangerous "
"earlier easier easy eastern edge eighty electric eleven elevation entrance equipment exact excellent expect explain eyes "
"faster father favourite February fence ferry fifteen fifty figure firewood flashlight flood floor flying foggy forty forward freezing frozen fuel furniture "
"garage garbage general gonna gotta GPS grass gravel green guide gun gym gate "
"hang harbour hat headed headlamp heat helicopter herself himself hunt hunting hurts hurting hidden "
"important impossible information interesting itself January July June "
"kitchen knee kilometers kilometres "
"ladder landing late lead leader leg lighter lightning loading local lock locked location looks lose luck lucky lunchtime "
"machine main map March market matches matter May medicine medical meanwhile mention mission moment moose mother mouth moved music myself "
"navigation nearly neck neighbour nervous news normal northern November number "
"October office oil opposite orange order others otherwise overnight "
"pace packed pain pair paper parts password path perhaps photo picture picnic piece plane plate pocket pole pond position post prepare present price private promise proper public pump purple push "
"quarter quit "
"raft railway reached reason receive recharge remind remote rental repair reply restaurant returning roof room round rubber ruined "
"sandwich search season secret September serious service seventy several shadow shallow share sharing shore shot shoulder shower sixty skiing sleeping slept slippery slope slowly smell snack snake snowing somebody somewhere son speak special speed spring stars stay stick stone straight strange strong stupid such suggest summer supper supposed switch swimming sister ski sled sledge soaked "
"table taken tape taxi team teeth temperature terrible text thirsty thirteen though thousand throw thunder thunderstorm ticket tight till tire toward trailhead train trouble twelve type towel "
"ugly umbrella uncle underneath uphill upset urgent useful "
"valley vehicle village visible "
"wake wash waited wave wearing welcome western whenever wherever whether whistle wildlife window winter wish woke woman wonder worked worried worse worth wounded "
"years yourself";
static const char PAIRS[] = "on my;my way;be there;there in;in ten;see you;you soon;you later;you tomorrow;where are;are you;you there;how far;far are;how long;long will;i am;i'm on;i'm at;i'm here;i'm ok;let me;me know;meet me;me at;at the;to the;in the;on the;can you;you hear;hear me;thank you;good night;good morning;almost there;minutes away;need help;need water;call me;wait for;for me;for you;going to;have to;want to;i will;i have;do you;you want;what time;time is;what's up;we are;we're at;we're on;we're here;stay there;turn left;turn right;at camp;the car;the lake;the trail;the parking;parking lot;ready to;to go;back at;back to;heading back;running late;no problem;sounds good;";
inline char low(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
inline bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '\'' || (uint8_t)c >= 0x80; }
// 0 the same, 1 keys next to each other, 9 something else
inline int apart(char a, char b, bool big) {              // big: the big keys, a to z in rows of seven
  if (a == b) return 0; if (big) { if (a < 'a' || a > 'z' || b < 'a' || b > 'z') return 9; int p = a - 'a', q = b - 'a', x = p % 7 - q % 7, y = p / 7 - q / 7; return x * x <= 1 && y * y <= 1 ? 1 : 9; } static const char* R[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"}; float x[2] = {-9, 9}; int y[2] = {0, 5}; char k[2] = {a, b};
  for (int i = 0; i < 2; i++) for (int r = 0; r < 3; r++) if (const char* p = k[i] ? strchr(R[r], k[i]) : nullptr) { x[i] = p - R[r] + (r ? r - .5f : 0); y[i] = r; }
  float dx = x[0] - x[1], dy = (float)(y[0] - y[1]); return dx * dx <= 1.1f && dy * dy <= 1.1f ? 1 : 9;
}
constexpr int ROOM = 3, LONGEST = 20;
struct Choice {
  char w[ROOM][LONGEST + 1]; int32_t rank[ROOM]; int n = 0;
  void add(const char* s, int l, int32_t r) {            // lower is better
    if (l < 1 || l > LONGEST) return; int at = n; for (int i = 0; i < n; i++) { bool same = !w[i][l]; for (int k = 0; same && k < l; k++) same = low(w[i][k]) == low(s[k]); if (same) { if (rank[i] <= r) return; for (int k = i; k + 1 < n; k++) { memcpy(w[k], w[k + 1], LONGEST + 1); rank[k] = rank[k + 1]; } n--; break; } }
    at = n; while (at > 0 && rank[at - 1] > r) at--; if (at >= ROOM) return; if (n < ROOM) n++; for (int k = n - 1; k > at; k--) { memcpy(w[k], w[k - 1], LONGEST + 1); rank[k] = rank[k - 1]; } memcpy(w[at], s, l); w[at][l] = 0; rank[at] = r;
  }
};
// How well a word fits what was typed (small letters, no apostrophes): 0 it begins like that, more for keys beside the right one, -1 not at all
inline int fits(const char* w, int l, const char* t, int m, bool big) {
  int cost = 0, k = 0; for (int i = 0; i < l && k < m; i++) { if (w[i] == '\'') continue; int a = apart(low(w[i]), t[k], big); if (a > 1) return -1; cost += a; k++; }
  return k < m ? -1 : cost > (m < 3 ? 0 : m < 6 ? 1 : 2) ? -1 : cost;
}
// typed: the text so far. sent(i) gives the texts sent before, the newest first, until it returns nullptr
template <class F> void choose(const char* typed, F sent, Choice& c, bool big = false) {
  c.n = 0; size_t n = strlen(typed), a = n; while (a && letter(typed[a - 1])) a--; char t[LONGEST + 1]; int m = 0; for (size_t i = a; i < n && m < LONGEST; i++) if (typed[i] != '\'') t[m++] = low(typed[i]); if (n - a > (size_t)LONGEST) return;
  size_t pe = a; while (pe && typed[pe - 1] == ' ') pe--; size_t pa = pe; while (pa && letter(typed[pa - 1])) pa--; int pl = pe < a ? (int)(pe - pa) : 0;      // the word before it
  auto follows = [&](const char* s, const char* w) { const char* e = w; while (e > s && e[-1] == ' ') e--; if (e == w || !pl) return false; const char* b = e; while (b > s && letter(b[-1])) b--; if (e - b != pl) return false; for (int k = 0; k < pl; k++) if (low(b[k]) != low(typed[pa + k])) return false; return true; };
  auto look = [&](const char* w, int l, int32_t r, bool pair) { int f = m ? fits(w, l, t, m, big) : 0; if (f < 0 || (!m && !pair)) return; bool whole = l == (int)(n - a); for (int k = 0; whole && k < l; k++) whole = w[k] == typed[a + k]; if (whole) return; c.add(w, l, f * 100000 + r - (pair ? 20000 : 0)); };
  int age = 0; for (int i = 0; const char* s = sent(i); i++) for (const char* p = s; *p;) { while (*p && !letter(*p)) p++; const char* b = p; while (letter(*p)) p++; if (p - b > 1) { look(b, (int)(p - b), 300 + age, follows(s, b)); if (age < 9000) age++; } }
  for (const char* p = PAIRS; *p;) { const char* s = p; const char* b = strchr(p, ' ') + 1; const char* e = strchr(b, ';'); if (follows(s, b)) look(b, (int)(e - b), (int32_t)(p - PAIRS), true); p = e + 1; }
  if (m) for (const char* p = LIST; *p;) { const char* b = p; while (*p && *p != ' ') p++; look(b, (int)(p - b), (int32_t)(b - LIST) / 2, false); while (*p == ' ') p++; }
}
}  // namespace words
