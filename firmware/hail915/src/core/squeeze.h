// Compresses texts before they are encrypted: fewer pieces on the air, so they arrive sooner and further away. An ordinary text gets less than half as long.
// Every Hail reads the same words and sentences when it starts, and learns from them which letter is likely to follow. A likely letter then takes
// only one or two bits instead of eight. Nothing of your own texts is learned or kept: every text starts from the same point.
// All whole numbers, so that every chip gets the same result. THE LIST IN words.h AND THE SENTENCES BELOW BELONG TO THE FORMAT:
// after a change Hails with the old and the new version can no longer read each other's texts (test/squeeze_test.cpp notices it).
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "words.h"
#ifdef ARDUINO
#include <Arduino.h>
#endif
namespace squeeze {
static const char SENTENCES[] =
"ok\n"
"Yes\n"
"no\n"
"On my way\n"
"Where are you?\n"
"Wait for me\n"
"I made it\n"
"Heading back\n"
"I need help\n"
"OK, see you soon.\n"
"Ok thanks!\n"
"Are you there?\n"
"I'm at the truck.\n"
"I'm at the cabin now.\n"
"I am at the boat launch.\n"
"I'm on the trail, about 10 minutes away.\n"
"Meet me at the parking lot in 20 minutes.\n"
"Meet here: 45.12345, -79.54321\n"
"Meet here: 43.62050, -79.51320\n"
"Meet here: 46.80917, -80.23468\n"
"What time are you coming back?\n"
"What time do you want to meet?\n"
"When will you be home?\n"
"We're going to be late.\n"
"I'll be there in half an hour.\n"
"I'll be back around 5:30.\n"
"Be there at 7 am tomorrow morning.\n"
"See you at 6 pm tonight.\n"
"Can you hear me?\n"
"Can you see me on the map?\n"
"Can you bring some water and food?\n"
"Can you pick me up at the gate?\n"
"Could you bring the other rope with you please?\n"
"Did you see that deer?\n"
"Did you get my message?\n"
"Did you hear that shot?\n"
"I saw a big buck near the creek, heading north.\n"
"There are two moose by the lake, on the east side.\n"
"Deer coming your way, across the ridge.\n"
"There is a bear on the trail, be careful.\n"
"Nothing here so far. How about you?\n"
"I haven't seen anything yet.\n"
"I got one! Come and help me drag it out.\n"
"Stay where you are, I'm coming to you.\n"
"Don't move, there is something behind you.\n"
"Don't shoot, I'm walking in front of you.\n"
"Don't forget to call mom.\n"
"Don't worry, everything is fine.\n"
"It's getting dark, let's head back.\n"
"It's starting to rain. Let's go back to camp.\n"
"It's really cold up here and the wind is strong.\n"
"It's too windy on the lake, we are going to wait.\n"
"The road is closed because of the snow.\n"
"The bridge is out, take the other trail.\n"
"The truck won't start. The battery is dead.\n"
"The snowmobile is stuck, can you help me?\n"
"The ATV broke down near the old logging road.\n"
"The fish are biting here! We already caught four.\n"
"The weather is supposed to get worse this afternoon.\n"
"The kids are hungry and tired, so we're stopping for lunch.\n"
"My battery is low, I'm going to turn it off for a while.\n"
"My phone is dead but the radio still works.\n"
"My GPS doesn't have a signal yet.\n"
"I'm lost. I don't know which way to go.\n"
"I hurt my leg and I can't walk. Please come and get me.\n"
"I'm hurt, send help now.\n"
"I'm okay, just a bit slow.\n"
"I'm just leaving now, I should be there by noon.\n"
"I'm waiting for you at the top of the hill.\n"
"I'm behind you, slow down please.\n"
"I'm almost there.\n"
"I'm going to bed. Good night!\n"
"I'm so sorry, I forgot about that.\n"
"I'm not sure if we can make it today.\n"
"I think we should turn around.\n"
"I think that was the wrong turn.\n"
"I don't think so.\n"
"I don't know, maybe later.\n"
"I didn't get that, say it again?\n"
"I can't hear you, go higher.\n"
"I can't find the key to the cabin. Where did you put it?\n"
"I will call you when I get home.\n"
"I want to stay here for another hour.\n"
"I was at the store, do you need anything?\n"
"I would like to go fishing this weekend.\n"
"I just got here, it is very quiet.\n"
"I love you\n"
"I love you too, sleep well.\n"
"Love you, be safe.\n"
"Miss you!\n"
"Happy birthday!\n"
"Good morning! How did you sleep?\n"
"Good night, talk to you tomorrow.\n"
"Good luck!\n"
"Great, thank you so much.\n"
"Sounds good to me.\n"
"That's a good idea.\n"
"That would be great.\n"
"That's not what I said.\n"
"Let me know when you are ready.\n"
"Let me know if you need anything.\n"
"Let's meet at the lookout at 3:15 pm.\n"
"Let's take a break and have some coffee.\n"
"How far are you?\n"
"How long will it take?\n"
"How are you doing?\n"
"How much gas do you have left?\n"
"How many people are coming with you?\n"
"Who is with you?\n"
"Who's going to drive?\n"
"Why are you so late?\n"
"Why did you stop?\n"
"What are you doing?\n"
"What do you want for dinner?\n"
"What happened?\n"
"What's up?\n"
"What's going on over there?\n"
"What is your position?\n"
"Which trail did you take, left or right?\n"
"Where did you park the car?\n"
"Where do you want to go?\n"
"Where is everybody?\n"
"Where should we set up the camp?\n"
"Is everything all right?\n"
"Is there any food left?\n"
"Is anyone at the camp?\n"
"Is it working now?\n"
"Do you have a flashlight?\n"
"Do you need a ride?\n"
"Do you want me to come and get you?\n"
"Do you want to go with us?\n"
"Do you know how to get there?\n"
"Are we still on for tomorrow?\n"
"Are you coming or not?\n"
"Are you okay?\n"
"Are you guys done yet?\n"
"Are you ready to go?\n"
"Have you eaten anything?\n"
"Have you seen my gloves?\n"
"Hey, how's it going?\n"
"Hey, what are you up to?\n"
"Hi, this is a test.\n"
"Hello, can anyone hear me?\n"
"Test\n"
"test 1 2 3\n"
"Hurry up!\n"
"Come back to the camp, dinner is ready.\n"
"Come here please, you have to see this.\n"
"Come on over, we have a fire going and beer.\n"
"Turn left at the big rock, then follow the river south for about 2 km.\n"
"Go right at the fork and keep going until you get to the lake.\n"
"Take the second road on the right after the gas station.\n"
"Follow the orange markers up the hill.\n"
"Look on the map, I sent you a pin.\n"
"Look behind you!\n"
"Listen, there's something in the trees.\n"
"Please turn on your location so I can find you.\n"
"Please answer me as soon as you get this.\n"
"Please be quiet, I can see them from here.\n"
"Please bring the first aid kit.\n"
"Sorry, I was asleep.\n"
"Sorry I missed your call, I was driving.\n"
"Thanks for your help today, I really appreciate it.\n"
"No problem.\n"
"No, I haven't.\n"
"No, we are not going there because it's too far and the kids have school.\n"
"Not yet, give me five more minutes.\n"
"Not now, I'm busy.\n"
"Never mind, I found it.\n"
"Yeah I know\n"
"Yeah, that's right.\n"
"Yep, all good here.\n"
"Yes, I have it with me.\n"
"Yes please!\n"
"Maybe we could go together next time.\n"
"Just wait there, I will be with you in a minute.\n"
"Just let me know what you want to do.\n"
"Keep going, you're almost there.\n"
"Keep the engine running.\n"
"Lunch at 12?\n"
"Dinner is at six o'clock at our place.\n"
"Going to sleep now, see you in the morning.\n"
"Going up the mountain, I'll have a better signal there.\n"
"Got it.\n"
"Got your message, we will leave in the morning.\n"
"We're all back at the car, where are you?\n"
"We are out of gas.\n"
"We found a nice campsite on the west shore of the island.\n"
"We should get some more wood for the fire before it gets dark.\n"
"We have been waiting here for two hours already.\n"
"We need to leave before 4 o'clock or we'll be stuck in traffic.\n"
"We went the wrong way and had to walk back all the way.\n"
"We'll meet you at the dock on Saturday or Sunday.\n"
"You were right about the weather.\n"
"You can park beside the red house at the end of the road.\n"
"You have to turn the radio power to full.\n"
"You're the best!\n"
"They are not answering, can you try to reach them?\n"
"They said it will snow tonight, maybe 15 cm.\n"
"They're here.\n"
"He is still sleeping, she went for a walk with the dog.\n"
"She said that she would be here at 8.\n"
"He told me to tell you that the boat is ready.\n"
"There was an accident on the highway, take another way.\n"
"There's nobody here.\n"
"There are a lot of people on the beach today.\n"
"This is the last time I'm doing this, haha\n"
"This place is beautiful, you would love it.\n"
"If you get lost, go back to the river and wait there.\n"
"If you don't hear from me by nine, call the police.\n"
"If it's not too much trouble, can you bring my jacket? I left it on the chair.\n"
"After lunch we are going to check the traps and then go home.\n"
"Before you leave, close the door and turn off the lights.\n"
"As soon as I'm done with work I will come over.\n"
"All good. And you?\n"
"Everything is ready, we just need the tent and the sleeping bags.\n"
"Everyone is safe.\n"
"Somebody left the gate open again.\n"
"Something is wrong with the engine, it makes a strange noise.\n"
"Monday, Tuesday, Wednesday, Thursday or Friday, any day works for me.\n"
"January February March April May June July August September October November December\n"
"North of the lake, south of the road, east, west\n"
"Over\n"
"Copy that\n"
"Roger\n"
"10-4\n"
"Range test, 500 m, 1 km, 1.5 km, 2 km, 3 km\n"
"lol\n"
"haha yeah\n"
"omg no way\n"
"idk, ask dad\n"
"brb\n"
"ttyl\n"
"k\n"
"wtf\n"
"u ok?\n"
"gonna be late, sorry\n"
"wanna go for a swim?\n"
"I'll text you when I'm done, probably around ten.\n"
"I'm still at work, can't talk right now.\n"
"I have to go now, talk later.\n"
"I just woke up, give me a second.\n"
"I've been thinking about it and I'd rather stay home tonight.\n"
"I really hope you feel better soon.\n"
"I bought some milk, eggs and bread on the way home.\n"
"I can't believe it, that's so funny!\n"
"I don't really care, you decide.\n"
"I'm on the bus, I'll be there in fifteen.\n"
"I thought you were already there?\n"
"I'm good, thanks. What about you?\n"
"I need to talk to you about something.\n"
"Are you busy? Can I call you?\n"
"Are you free this weekend? We could watch a movie.\n"
"Can you send me the address?\n"
"Can we do it another day? I'm really tired.\n"
"Did you have a good time last night?\n"
"Did you finish your homework?\n"
"Do you remember where we went last year?\n"
"Don't be late again!\n"
"How was your day?\n"
"How was the trip?\n"
"How about pizza tonight?\n"
"Just got home. It was a long day.\n"
"Just wondering if you want to come with us tomorrow.\n"
"Mom says hi.\n"
"Dad is asking where you put the keys to the garage.\n"
"My friend is coming over tonight so I'll have to clean the house.\n"
"Ok, no worries.\n"
"Ok cool, see you then!\n"
"Oh no, what happened? Are you alright?\n"
"Oh okay, I didn't know that.\n"
"Really? That's awesome!\n"
"Same here.\n"
"See you later!\n"
"So what's the plan for today?\n"
"Sorry, I can't make it. Something came up.\n"
"Tell them I said hello.\n"
"That was fun, we should do it again.\n"
"Wait, what?\n"
"Well, it depends on how much it costs.\n"
"Were you able to get the money from the bank?\n"
"What are you doing tonight?\n"
"What do you mean?\n"
"What did he say?\n"
"When is your birthday again?\n"
"Why not?\n"
"Will you be able to pick up the kids from school?\n"
"You should come too, it will be fun.\n"
"You never told me about that.\n"
"Your sister called, she wants you to call her back.\n";
class Model {
  static constexpr int BITS = 17, CONTEXTS = 6; static constexpr uint32_t SLOTS = 1u << BITS;
  struct Slot { uint16_t p; uint8_t n, check; }; struct Change { uint32_t at; Slot was; };      // how likely a 1 is here, and how often we were here
  static constexpr int MOST = 200 * 8 * (CONTEXTS * 2);
  Slot* slot = nullptr; Change* change = nullptr; int changes = 0; bool noting = false; int32_t (*weight)[256] = nullptr, (*learned)[256] = nullptr; int16_t* stretch = nullptr;
  uint32_t hash[CONTEXTS], history, word; int node, guess, in[CONTEXTS + 1]; Slot* at[CONTEXTS]; uint16_t step[64];
  static int squash(int d) { static const int16_t T[34] = {1, 2, 3, 6, 10, 16, 27, 45, 73, 120, 194, 310, 488, 747, 1101, 1546, 2047, 2549, 2994, 3348, 3607, 3785, 3901, 3975, 4022, 4050, 4068, 4079, 4085, 4089, 4092, 4093, 4094, 4094}; if (d > 2047) return 4095; if (d < -2047) return 0; int k = d & 127; d = (d >> 7) + 16; return (T[d] * (128 - k) + T[d + 1] * k + 64) >> 7; }
  void note(Slot* s) { if (noting && changes < MOST) change[changes++] = {(uint32_t)(s - slot), *s}; }
  void look() {                                                        // the last letters, from none to four of them, and the word so far
    node = 1; uint32_t a = history & 255; hash[0] = 0; hash[1] = a * 0x2F0B4C47u + 1; hash[2] = (history & 0xFFFF) * 0x9E3779B1u + 2; hash[3] = (history & 0xFFFFFF) * 0x85EBCA77u + 3; hash[4] = history * 0xC2B2AE3Du + 4; hash[5] = (word + (a < 'a' ? a : 0)) * 0x27D4EB2Fu + 5; }
  int next() {                                                         // the chance that the next bit is a 1, of 4096
    int64_t sum = 0; for (int i = 0; i < CONTEXTS; i++) {
      uint32_t x = hash[i] + node * 0x9E3779B1u; x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 13; uint8_t check = x >> 24 | 1; Slot* s = &slot[x & (SLOTS - 1)];
      if (s->check != check) { Slot* r = &slot[(x ^ 1) & (SLOTS - 1)]; if (r->check == check || r->n < s->n) s = r; if (s->check != check) { note(s); *s = {32768, 0, check}; } }
      at[i] = s; int n = s->n; in[i] = n ? stretch[s->p >> 4] * (n > 3 ? 4 : n + 1) / 4 : 0; }
    in[CONTEXTS] = 256; for (int i = 0; i <= CONTEXTS; i++) sum += (int64_t)weight[i][node] * in[i]; sum >>= 16; guess = squash(sum > 2047 ? 2047 : sum < -2047 ? -2047 : (int)sum); return guess = guess < 1 ? 1 : guess > 4094 ? 4094 : guess; }
  void was(int bit) {
    int off = ((bit << 12) - guess) * 2; for (int i = 0; i <= CONTEXTS; i++) weight[i][node] += (in[i] * off + 512) >> 10;
    for (Slot* s : at) { note(s); int d = (bit ? 65535 : 0) - s->p, m = d < 0 ? -d : d; m = (int)((uint32_t)m * step[s->n] >> 16); s->p += d < 0 ? -m : m; if (s->n < 60) s->n++; }
    node = node << 1 | bit; if (node < 256) return; int c = node & 255, l = c | 32; history = c ? history << 8 | c : 0; word = (l >= 'a' && l <= 'z') || c == 39 ? (word + l) * 0x2F0B4C47u : 0; look(); }
  void start() { history = word = 0; changes = 0; look(); }
  void end() { while (changes) { Change& c = change[--changes]; slot[c.at] = c.was; } memcpy(weight, learned, sizeof(int32_t) * 256 * (CONTEXTS + 1)); noting = false; }
  void read(int c) { for (int k = 7; k >= 0; k--) { next(); was(c >> k & 1); }
#ifdef ARDUINO
    static int n = 0; if (!(++n & 255)) delay(1);                      // others want to do something too
#endif
  }
public:
  bool ok = false;
  Model() {
    slot = (Slot*)malloc(SLOTS * sizeof(Slot)); change = (Change*)malloc(MOST * sizeof(Change)); weight = (int32_t(*)[256])malloc(sizeof(int32_t) * 256 * (CONTEXTS + 1)); learned = (int32_t(*)[256])malloc(sizeof(int32_t) * 256 * (CONTEXTS + 1)); stretch = (int16_t*)malloc(4096 * sizeof(int16_t));
    if (!slot || !change || !weight || !learned || !stretch) return; for (uint32_t i = 0; i < SLOTS; i++) slot[i] = {32768, 0, 0}; for (int i = 0; i <= CONTEXTS; i++) for (int k = 0; k < 256; k++) weight[i][k] = 19661; for (int i = 0; i < 64; i++) step[i] = 655360 / (10 * i + 16);
    int from = 0; for (int x = -2047; x <= 2047; x++) { int v = squash(x); while (from <= v) stretch[from++] = x; } while (from < 4096) stretch[from++] = 2047;
    start(); for (const char* p = words::LIST; *p; p++) read(*p == ' ' ? 0 : (uint8_t)*p); start(); for (const char* p = SENTENCES; *p; p++) read(*p == '\n' ? 0 : (uint8_t)*p);
    memcpy(learned, weight, sizeof(int32_t) * 256 * (CONTEXTS + 1)); ok = true; }
  // The first byte of a compressed text begins with the bits 10. No text in UTF-8 can begin like that. Gives the length, 0 when it does not get shorter
  size_t pack(const char* s, uint8_t* o, size_t room) {
    size_t l = strlen(s), n = 0; if (!ok || !l || (uint8_t)*s < 32) return 0; if (room > l) room = l; noting = true; start(); uint32_t lo = 0x80000000u, hi = 0xBFFFFFFFu; bool full = false;
    for (size_t i = 0; i <= l && !full; i++) for (int k = 7, c = (uint8_t)s[i]; k >= 0 && !full; k--) {
      uint32_t mid = lo + (uint32_t)((uint64_t)(hi - lo) * next() >> 12); int bit = c >> k & 1; if (bit) hi = mid; else lo = mid + 1; was(bit);
      while (!((lo ^ hi) >> 24)) { if (n == room) { full = true; break; } o[n++] = hi >> 24; lo <<= 8; hi = hi << 8 | 255; } }
    end(); if (full) return 0;
    for (int bytes = 0; bytes <= 4; bytes++) { uint32_t m = bytes == 4 ? 0 : 0xFFFFFFFFu >> 8 * bytes, v = bytes ? hi & ~m : 0; if (v < lo || v > hi) continue; if (n + bytes >= room) return 0; for (int i = 0; i < bytes; i++) o[n++] = v >> (24 - 8 * i); break; }      // as few bytes as tell where we are: what is missing counts as zeros
    while (n > 1 && !o[n - 1]) n--; return n < l ? n : 0; }
  static bool packed(const uint8_t* p, size_t n) { return n && p[0] >> 6 == 2; }
  size_t unpack(const uint8_t* p, size_t n, char* s, size_t most) {    // s gets at most "most" letters and a zero
    size_t at = 0, l = 0; if (!ok) { *s = 0; return 0; } noting = true; start(); uint32_t lo = 0x80000000u, hi = 0xBFFFFFFFu, x = 0; for (int i = 0; i < 4; i++) x = x << 8 | (at < n ? p[at] : 0), at++;
    while (l < most) { int c = 0; for (int k = 0; k < 8; k++) { uint32_t mid = lo + (uint32_t)((uint64_t)(hi - lo) * next() >> 12); int bit = x <= mid; if (bit) hi = mid; else lo = mid + 1; was(bit); c = c << 1 | bit; while (!((lo ^ hi) >> 24)) { lo <<= 8; hi = hi << 8 | 255; x = x << 8 | (at < n ? p[at] : 0); at++; } } if (!c) break; s[l++] = c; }
    end(); s[l] = 0; return l; }
};
// Learning takes a while, so on the Hail it happens beside everything else, right after the start. Until then texts go out as they are.
inline volatile int stage = 0; inline Model* model = nullptr;           // 0 nothing yet, 1 learning, 2 done
inline void learn() { if (stage) return; stage = 1; model = new Model(); stage = 2; }
inline size_t pack(const char* s, uint8_t* o, size_t room) { if (!stage) learn(); return stage == 2 ? model->pack(s, o, room) : 0; }
inline size_t unpack(const uint8_t* p, size_t n, char* s, size_t most) {
  if (!stage) learn();
#ifdef ARDUINO
  while (stage != 2) delay(2);
#endif
  return model->unpack(p, n, s, most); }
}  // namespace squeeze
