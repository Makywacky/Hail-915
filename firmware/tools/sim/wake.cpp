// ./wake FROM N GPS [1: the good night was missed]: both Hails have just slept, one wakes up and texts the other. Prints, in seconds: friend awake, text there, tick back
#include <bits/stdc++.h>
#define private public
#define main hop_main
#include "../../test/hop_test.cpp"
#undef main
int main(int c,char**v){ int G=atoi(v[3]); int from=atoi(v[1]),n=atoi(v[2]); for(int s=from;s<from+n;s++){ seed_=s*7919+1; World w; Unit*a=w.add("A",8),*b=w.add("B",-8); if(G){a->gps=b->gps=true;} joinTime(w,600000); befriend(w,a,b); w.run(20000);
 a->sleeps=b->sleeps=true; double x=T; while(T-x<400000&&!(a->asleep&&b->asleep)) w.run(500); w.run(10000); if (c > 4) a->n->contacts[0].asleep = false; w.wake(*a,true); w.run(6000); int h=texts(a->n,b->n->number,DELIVERED),g=texts(b->n,a->n->number,INCOMING); a->n->sendText(b->n->number,"wake up sam"); double t=T,wk=-1,in=-1; while(T-t<200000&&texts(a->n,b->n->number,DELIVERED)==h){ w.run(50); if(wk<0&&!b->asleep) wk=T-t; if(in<0&&texts(b->n,a->n->number,INCOMING)>g) in=T-t; } printf("%.1f %.1f %.1f\n",wk/1000,in/1000,(T-t)/1000); } }
