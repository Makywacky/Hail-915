// The radio link under fire: damaged, cut, repeated and invented packets, sleep and odd clocks
// g++ -std=c++17 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all test/link_fuzz.cpp hail915/src/core/link.cpp -o l && ./l [random number] [steps]
#include "../hail915/src/core/link.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
using namespace hop; static uint32_t sd=1; static uint32_t R(){sd^=sd<<13;sd^=sd>>17;sd^=sd<<5;return sd;}
typedef std::vector<uint8_t> V; static V air; static Speed airSp; static int airCh; static bool isBurst;
struct P:Phy{ bool tx=false; uint32_t until=0; void listen(int c,Speed s) override{ if(c<0||c>=CHANNELS||s<0||s>3) abort(); tx=false;} void send(int c,Speed s,const uint8_t*p,size_t n) override{ if(c<0||c>=CHANNELS||n>255||!n) {printf("send %d %zu\n",c,n);abort();} air.assign(p,p+n); airSp=s; tx=true;} void burst(int c) override{ if(c<0||c>=CHANNELS) abort(); } void endBurst() override{} int hearing() override{ return R()%40==0?1+R()%2:0; } uint32_t rnd() override{return R();} };
int main(int a,char**v){ sd=atoi(v[1])*7919+1; int N=atoi(v[2]); P p[3]; Link*l[3]; uint32_t t[3]; for(int i=0;i<3;i++){l[i]=new Link(p[i]); t[i]=R(); if(R()%3==0) t[i]=0xFFFFF000u; l[i]->begin(t[i]); for(int k=0;k<4;k++) l[i]->me[k]=1000000+i*10+k; }
 std::vector<V> old; size_t got=0,sent=0; for(int r=0;r<N;r++){ int i=R()%3; Link&x=*l[i]; uint32_t d=R()%2000==0?R()%4000000:R()%6; t[i]+=d; x.tick(t[i]);
  if(p[i].tx&&R()%8==0){ p[i].tx=false; V q=air; sent++; x.sent(t[i]); if(old.size()<200) old.push_back(q); else old[R()%200]=q; for(int j=0;j<3;j++) if(j!=i){ V c=q; bool hurt=R()%3==0; if(hurt){ int m=1+R()%12; while(m--) c[R()%c.size()]=R(); if(R()%6==0) c.resize(1+R()%c.size()); } c.resize(255); size_t n=hurt?0:q.size(); if(hurt) n=1+R()%q.size(), n=R()%2?q.size():n; V z(c.begin(),c.begin()+255); size_t k=hurt?l[j]->damaged(t[j],z.data(),n):l[j]->received(t[j],z.data(),n); if(k>255) abort(); got+=k>0; } }
  if(R()%60==0){ V c(255); size_t n=R()%256; if(R()%2&&old.size()){ V&o=old[R()%old.size()]; n=o.size(); memcpy(c.data(),o.data(),n); if(R()%2) c[R()%n]=R(); if(R()%4==0) n=R()%(n+1);} else for(auto&b:c) b=R(); size_t k; switch(R()%3){case 0:k=x.received(t[i],c.data(),n);break;case 1:k=x.damaged(t[i],c.data(),n);break;default:k=n>STAMP?x.receivedCall(t[i],c.data(),n):0;} if(k>255) abort(); }
  if(x.wantsReply()&&R()%50==0){ uint8_t b[48]; size_t n=1+R()%42; for(auto&q:b) q=R(); x.offerReply(b,n,Speed(R()%3)); }
  if(x.wantsPacket()&&R()%50==0){ uint8_t b[256]; for(auto&q:b) q=R(); b[0]='M';b[1]='z'; int w=R()%5; if(w==0) x.wakeCall(R()%CHANNELS,b,1+R()%58); else x.offer(b,1+R()%200,Speed(R()%3),R()%2,R()%3==0); }
  if(R()%500==0) x.voice(R()%2,R()%2); if(R()%300==0) x.earClear(R()%2); if(R()%300==0) x.clearOut=R()%2; if(x.wantsBurst()&&R()%3) for(int k=R()%7;k--;){ uint8_t b[256]; for(auto&q:b) q=R(); x.addBurst(b,1+R()%200,R()%2?FAST:CLEAR);} if(R()%700==0) x.dropReply(); if(R()%5000==0) x.slept(t[i]+=R()%9000000); if(R()%3000==0) x.search(); if(R()%2000==0) x.gpsTime(t[i],1798000000000ull+t[i]+R()%5000); if(R()%2000==0) x.broken(t[i]);
  for(int k=0;k<64;k++) if(k==0||R()%30==0){int c=x.hopChannel(k); if(c<0||c>=CHANNELS) abort();} }
 printf("sent %zu got %zu all passed\n",sent,got); }
