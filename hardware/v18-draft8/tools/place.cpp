#include <bits/stdc++.h>
using namespace std; typedef double D;
struct Pin{string n;int net;D x,y;}; struct Part{string r;D b[4];int fix;D x,y;int a;vector<Pin>p;D X0,Y0,X1,Y1;vector<int> nets,prs;};
vector<Part>P; vector<D>W; struct Pr{int c,o,pin;D w;}; vector<Pr>R; vector<array<D,4>>B; D LW[4]; set<string>TL; vector<char>isT; vector<vector<pair<int,int>>>N; mt19937 g;
D rnd(){return uniform_real_distribution<D>(0,1)(g);}
void rot(int a,D x,D y,D&X,D&Y){ if(a==0)X=x,Y=y; else if(a==90)X=y,Y=-x; else if(a==180)X=-x,Y=-y; else X=-y,Y=x;}
void box(Part&p){D a,b,c,d;rot(p.a,p.b[0],p.b[1],a,b);rot(p.a,p.b[2],p.b[3],c,d);p.X0=p.x+min(a,c);p.X1=p.x+max(a,c);p.Y0=p.y+min(b,d);p.Y1=p.y+max(b,d);}
void pp(const Part&p,int i,D&x,D&y){rot(p.a,p.p[i].x,p.p[i].y,x,y);x+=p.x;y+=p.y;}
D nc(int n){D a=1e9,b=-1e9,c=1e9,d=-1e9,x,y;for(auto&q:N[n]){pp(P[q.first],q.second,x,y);a=min(a,x);b=max(b,x);c=min(c,y);d=max(d,y);}return N[n].size()<2?0:W[n]*(b-a+d-c);}
D pc(int i){auto&r=R[i];D x,y;pp(P[r.o],r.pin,x,y);int k=0;D X,Y;D best=1e9;for(k=0;k<(int)P[r.c].p.size();k++){ if(P[r.c].p[k].net!=P[r.o].p[r.pin].net)continue; pp(P[r.c],k,X,Y);best=min(best,fabs(X-x)+fabs(Y-y));} if(best>1e8)best=fabs(P[r.c].x-x)+fabs(P[r.c].y-y); return r.w*best;}
D ov(int i){auto&p=P[i];D s=0;auto f=[&](D a,D b,D c,D d){D w=min(p.X1,c)-max(p.X0,a),h=min(p.Y1,d)-max(p.Y0,b);return w>1e-6&&h>1e-6?w*h+.4*min(w,h)+.2:0.;};
 for(size_t j=0;j<P.size();j++)if((int)j!=i)s+=f(P[j].X0,P[j].Y0,P[j].X1,P[j].Y1);for(auto&b:B)s+=f(b[0],b[1],b[2],b[3]);if(isT[i])s+=f(LW[0],LW[1],LW[2],LW[3]);return s;}
D loc(int i,D l){D s=l*ov(i);for(int n:P[i].nets)s+=nc(n);for(int r:P[i].prs)s+=pc(r);return s;}
int main(int c,char**v){int seed=atoi(v[1]);D T=atof(v[2]);g.seed(seed);ifstream f("place.in");int n;f>>n;map<string,int>ix;int mn=0;
 for(int i=0;i<n;i++){Part p;f>>p.r;for(D&b:p.b)f>>b;f>>p.fix>>p.x>>p.y>>p.a;int k;f>>k;while(k--){Pin q;f>>q.n>>q.net>>q.x>>q.y;p.p.push_back(q);mn=max(mn,q.net);}ix[p.r]=i;P.push_back(p);}
 int m;f>>m;W.resize(m);N.resize(m);for(int i=0;i<m;i++){string s;f>>s>>W[i];}f>>m;while(m--){string a,b,q;D w;f>>a>>b>>q>>w;Pr r{ix[a],ix[b],-1,w};for(size_t i=0;i<P[r.o].p.size();i++)if(P[r.o].p[i].n==q)r.pin=i;if(r.pin<0){cerr<<"pin "<<a<<b<<q<<endl;return 1;}int k=R.size();R.push_back(r);P[r.c].prs.push_back(k);P[r.o].prs.push_back(k);}
 f>>m;while(m--){array<D,4>b;for(D&x:b)f>>x;B.push_back(b);}
 for(D&x:LW)f>>x;f>>m;while(m--){string s;f>>s;TL.insert(s);}for(auto&p:P)isT.push_back(TL.count(p.r));
 vector<int>M;for(int i=0;i<n;i++){set<int>s;for(size_t k=0;k<P[i].p.size();k++){N[P[i].p[k].net].push_back({i,(int)k});s.insert(P[i].p[k].net);}P[i].nets.assign(s.begin(),s.end());if(!P[i].fix){M.push_back(i);P[i].x=1+rnd()*59;P[i].y=54+rnd()*50;}box(P[i]);}
 bool rf=c>3;if(rf){ifstream q(v[3]);string r;D x,y;int a;while(q>>r>>x>>y>>a){auto&p=P[ix[r]];if(!p.fix){p.x=x;p.y=y;p.a=a;box(p);}}}auto t0=chrono::steady_clock::now();D fr=0;long it=0;while(fr<1){if(it++%512==0)fr=chrono::duration<D>(chrono::steady_clock::now()-t0).count()/T;D t=(rf?4:40)*pow(rf?.01:.001,fr),l=(rf?200:3)*pow(rf?40:1500,fr),rg=1+(rf?6:25)*pow(1-fr,2);int i=M[g()%M.size()];Part o=P[i];int j=-1;Part oj;D c0,c1;
  if(rnd()<.12){j=M[g()%M.size()];if(j==i)continue;oj=P[j];c0=loc(i,l)+loc(j,l);swap(P[i].x,P[j].x);swap(P[i].y,P[j].y);box(P[i]);box(P[j]);c1=loc(i,l)+loc(j,l);}
  else{c0=loc(i,l);if(0);else if(rnd()<.2)P[i].a=(g()%4)*90;else{P[i].x=round((P[i].x+(rnd()-.5)*rg)*20)/20;P[i].y=round((P[i].y+(rnd()-.5)*rg)*20)/20;P[i].x=clamp(P[i].x,1.,61.);P[i].y=clamp(P[i].y,13.,108.);}box(P[i]);c1=loc(i,l);}
  if(c1>c0&&rnd()>exp((c0-c1)/t)){P[i]=o;if(j>=0)P[j]=oj;}}
 D O=0,L=0;string bad;for(int i=0;i<n;i++){D q=ov(i);if(P[i].fix)continue;O+=q;if(q>0)bad+=" "+P[i].r;}for(size_t i=0;i<N.size();i++)L+=nc(i);for(size_t i=0;i<R.size();i++)L+=pc(i);
 ofstream w("p"+string(v[1])+".out");for(auto&p:P)w<<p.r<<" "<<p.x<<" "<<p.y<<" "<<p.a<<"\n";cout<<seed<<" cost "<<L<<" overlap "<<O<<bad<<" it "<<it<<endl;}
