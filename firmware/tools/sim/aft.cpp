#include <bits/stdc++.h>
#define private public
#define main hop_main
#include "HOPT"
#undef main
// A sleeps for D, B stays awake (phone connected). A is woken by its person and sends a text.
int main(int c,char**v){ int from=atoi(v[1]),n=atoi(v[2]); for(int D:{600,3600,14400}) for(int s=from;s<from+n;s++){ seed_=s*7919+1; World w; Unit*a=w.add("A",8),*b=w.add("B",-8); joinTime(w,600000); befriend(w,a,b); w.run(20000); a->sleeps=true; double x=T; while(T-x<400000&&!a->asleep) w.run(500); if(!a->asleep) continue; double e=(frac()*2-1)*.01; w.run(D*1000.); a->boot-=e*D*1000; if(a->asleep){ w.wake(*a,true);} w.run(2000); int h=texts(a->n,b->n->number,DELIVERED); a->n->sendText(b->n->number,"back"); double t=T; while(T-t<900000&&texts(a->n,b->n->number,DELIVERED)==h) w.run(50); printf("%d %.1f\n",D,(T-t)/1000); } }
