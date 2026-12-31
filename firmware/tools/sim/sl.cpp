#include <bits/stdc++.h>
#define private public
#define main hop_main
#include "/home/user/hail-915/firmware/test/hop_test.cpp"
#undef main
int main(int c,char**v){ int from=atoi(v[1]),n=atoi(v[2]); bool tr=getenv("TR"); for(int s=from;s<from+n;s++){ seed_=s*7919+1; double T00=T; World w; Unit*a=w.add("A",8),*b=w.add("B",-8); joinTime(w,600000); befriend(w,a,b); a->sleeps=b->sleeps=true; w.run(20000+rnd_()%5000);
 double lastE=T; for(int k=0;k<6;k++){ { double x=T; w.run(240000+rnd_()%600000); while(T-x<3000000 && !(a->asleep&&b->asleep)) w.run(1000); } Unit*p=rnd_()&1?a:b,*q=p==a?b:a; if (p->asleep) { p->asleep=false; p->l->slept(p->local()); p->n->wokeUp(true); p->stage=0; } w.run(1500); int ms=2000+rnd_()%3000; for(Unit*u:{a,b}){u->late.clear();u->heard[0]=u->heard[1]=0;} int sounds=q->sounds; double gp=T-lastE; Contact*pc=p->n->find(q->n->number); double hs=pc->heard?(p->n->t()-pc->heardAt)/1000.:-1; if(!p->n->talkStart(q->n->number)){puts("refused");continue;} p->speaking=true;p->spoke=0;p->spokeFrom=T; double e=T; while(T-e<ms)w.run(5); p->speaking=false;p->n->talkStop(); e=T; while(T-e<60000&&(p->n->talking!=Node::SILENT||q->in.on))w.run(20);
 int h=q->heard[0]+q->heard[1]; printf("R s%d k%d ms %d heard %d end %d first %.0f gap %.0f since %.0f tries %d\n",s,k,ms,h,p->n->talkEnd,q->late.size()?q->late[0]:-1.,gp/1000,hs,p->n->callTries); lastE=T; double z=T; while(T-z<120000&&p->n->clipState>0&&p->n->clipState<4) w.run(50); if (p->n->talkEnd!=Node::HEARD) printf("  clip %d after %.0f\n",p->n->clipState,(T-z)/1000);  } } }
