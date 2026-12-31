#include <bits/stdc++.h>
using namespace std; typedef double D; typedef pair<D,D> V;
#ifndef MI
#define MI 0
#endif
const D G=.1; const int NX=620,NY=1090,NL=3,NC=5; // classes 0 sig .15,1 RF .36,2 mid .25,3 power .5,4 via
D H[NC]={.075,.31,.125,PW,.25}; const D C=.135;
struct Pad{int net,L,th;string r;D x,y;vector<V>p;}; vector<Pad>P; vector<string>N; vector<int>K;
inline int id(int l,int x,int y){return (l*NY+y)*NX+x;}
const int SZ=NX*NY*NL; vector<int> hard[NC]; vector<unsigned short> use_[NC]; vector<float> hist; 
D seg(D x,D y,V a,V b){D dx=b.first-a.first,dy=b.second-a.second,l=dx*dx+dy*dy,t=l?clamp(((x-a.first)*dx+(y-a.second)*dy)/l,0.,1.):0;return hypot(x-a.first-t*dx,y-a.second-t*dy);}
bool in(D x,D y,const vector<V>&p){bool c=0;for(size_t i=0,j=p.size()-1;i<p.size();j=i++)if((p[i].second>y)!=(p[j].second>y)&&x<(p[j].first-p[i].first)*(y-p[i].second)/(p[j].second-p[i].second)+p[i].first)c=!c;return c;}
D dist(D x,D y,const vector<V>&p){if(in(x,y,p))return 0;D d=1e9;for(size_t i=0,j=p.size()-1;i<p.size();j=i++)d=min(d,seg(x,y,p[j],p[i]));return d;}
void mark(int&h,int n){if(h==-1)h=n;else if(h!=n)h=-2;}
struct Path{vector<int>n;vector<char>c;}; // nodes, class per node
struct Net{int net,k;vector<vector<int>>pins;bool gnd;vector<Path>paths;vector<pair<int,int>>stamp;bool fail=false;};
vector<Net>R; vector<vector<pair<int,int>>> disc; vector<char> nearown; vector<vector<array<int,2>>> dk(NC*NC);
void add(Net&n,int s){ // usage stamping, distinct cells per net
 for(int j=0;j<NC;j++){static vector<int> st(SZ,0);static int gen=0;gen++;for(auto&p:n.paths)for(size_t i=0;i<p.n.size();i++){int q=p.n[i],l=q/(NX*NY),y=q/NX%NY,x=q%NX;int c=p.c[i];int l0=l,l1=l;if(c==4){l0=0;l1=2;}
   for(auto&d:dk[c*NC+j]){int X=x+d[0],Y=y+d[1];if(X<0||Y<0||X>=NX||Y>=NY)continue;for(int L=l0;L<=l1;L++){int z=id(L,X,Y);if(st[z]!=gen){st[z]=gen;use_[j][z]+=s;}}}}}}
int main(int c,char**v){ifstream f(v[1]);int n;f>>n;N.resize(n);K.resize(n);for(int i=0;i<n;i++)f>>N[i]>>K[i];int m;f>>m;while(m--){Pad p;int k;f>>p.net>>p.L>>p.th>>p.r>>p.x>>p.y>>k;while(k--){D a,b;f>>a>>b;p.p.push_back({a,b});}P.push_back(p);}
 int k;f>>k;vector<V>O;while(k--){D a,b;f>>a>>b;O.push_back({a,b});}D ko[4];for(D&x:ko)f>>x; int IT=atoi(v[3]);
 for(int j=0;j<NC;j++){hard[j].assign(SZ,-1);use_[j].assign(SZ,0);
  for(int y=0;y<NY;y++)for(int x=0;x<NX;x++){D X=x*G,Y=y*G;bool bad=!in(X,Y,O);if(!bad){D d=1e9;for(size_t i=0,q=O.size()-1;i<O.size();q=i++)d=min(d,seg(X,Y,O[q],O[i]));bad=d<H[j]+.3;}
   if(X>ko[0]-H[j]-.1&&X<ko[2]+H[j]+.1&&Y>ko[1]-H[j]-.1&&Y<ko[3]+H[j]+.1)bad=1;if(bad)for(int l=0;l<3;l++)hard[j][id(l,x,y)]=-2;}
  for(auto&p:P){D r=H[j]+C;D a=1e9,b=-1e9,e=1e9,g=-1e9;for(auto&q:p.p){a=min(a,q.first);b=max(b,q.first);e=min(e,q.second);g=max(g,q.second);}
   for(int y=max(0,int((e-r)/G));y<=min(NY-1,int((g+r)/G)+1);y++)for(int x=max(0,int((a-r)/G));x<=min(NX-1,int((b+r)/G)+1);x++){D d=dist(x*G,y*G,p.p);
     if(j==4&&d<r&&d<.1+H[4]&&p.net>=0&&!p.th){for(int l=0;l<3;l++)hard[j][id(l,x,y)]=-2;} // no vias in pads
     else if(d<r)for(int l=0;l<3;l++)if(j==4||p.L>>l&1)mark(hard[j][id(l,x,y)],p.net);}}}
 for(int a=0;a<NC;a++)for(int b=0;b<NC;b++){D r=H[a]+H[b]+C-.001;if(a==4&&b==4)r=max(r,.56);int q=r/G+1;for(int x=-q;x<=q;x++)for(int y=-q;y<=q;y++)if(hypot(x*G,y*G)<r)dk[a*NC+b].push_back({x,y});}
 // nets
 auto cells=[&](Pad&p,int j){vector<int>o;D a=1e9,b=-1e9,e=1e9,g=-1e9;for(auto&q:p.p){a=min(a,q.first);b=max(b,q.first);e=min(e,q.second);g=max(g,q.second);}for(int y=e/G;y<=g/G+1;y++)for(int x=a/G;x<=b/G+1;x++)if(in(x*G,y*G,p.p)&&(dist(x*G,y*G,p.p)==0)){D ed=1e9;for(size_t i=0,q=p.p.size()-1;i<p.p.size();q=i++)ed=min(ed,seg(x*G,y*G,p.p[q],p.p[i]));if(ed<.045)continue;for(int l=0;l<3;l++)if(p.L>>l&1)o.push_back(id(l,x,y));}return o;};
 vector<vector<char>> near(n);for(int i=1;i<n;i++)if(K[i]>=1){near[i].assign(NX*NY,0);for(auto&p:P)if(p.net==i)for(int y=max(0,int(p.y/G)-22);y<min(NY,int(p.y/G)+22);y++)for(int x=max(0,int(p.x/G)-22);x<min(NX,int(p.x/G)+22);x++)if(dist(x*G,y*G,p.p)<1.0)near[i][y*NX+x]=1;}
 for(int i=1;i<n;i++){Net t;t.net=i;t.k=K[i];t.gnd=0;for(auto&p:P)if(p.net==i){auto c=cells(p,0);if(c.empty())cerr<<"no cell "<<p.r<<endl;t.pins.push_back(c);}if(t.pins.size()>1)R.push_back(t);}
 set<string> skip; for(auto&p:P)if(p.net==0&&p.th)skip.insert(p.r);
 for(auto&p:P)if(p.net==0&&!p.th&&!skip.count(p.r)){int q=0;if(p.r.substr(0,3)=="J4."&&isdigit(p.r[3])&&(q=stoi(p.r.substr(3)))>(MI?8:16)&&q<(MI?26:33)&&q%4)continue;Net t;t.net=0;t.k=K[0];t.gnd=1;auto c=cells(p,0);if(c.empty())cerr<<"no cell "<<p.r<<endl;t.pins={c};R.push_back(t);}
 hist.assign(SZ,0);vector<float>ds(SZ);vector<int>pr(SZ);vector<int>seen(SZ,0);int gen=0;
 vector<int>ord(R.size());iota(ord.begin(),ord.end(),0);auto sz=[&](int i){int a=1e9,b=-1e9,c=1e9,d=-1e9;for(auto&p:R[i].pins)if(p.size()){int q=p[0];a=min(a,q%NX);b=max(b,q%NX);c=min(c,q/NX%NY);d=max(d,q/NX%NY);}return (R[i].k==3?-5000:0)+b-a+d-c+(R[i].gnd?-2000:0);};sort(ord.begin(),ord.end(),[&](int a,int b){return sz(a)<sz(b);});
 D pf=.6;int best=1e9;
 for(int it=0;it<IT;it++){int fails=0;D len=0;int vias=0;
  for(int oi:ord){Net&t=R[oi]; if(it>3){bool bad=t.fail;for(auto&p:t.paths){for(size_t i=0;i<p.n.size()&&!bad;i++)if(use_[(int)p.c[i]][p.n[i]]>1)bad=1;if(bad)break;}if(!bad&&rand()%12)continue;}
   if(t.paths.size())add(t,-1);t.paths.clear();t.fail=0;
   vector<int> myv;
   auto cls=[&](int q){return t.k&&near[t.net].size()&&near[t.net][q%(NX*NY)]?(t.k==3?2:0):t.k;};
   auto ok=[&](int j,int q){int h=hard[j][q];return h==-1||h==t.net;};
   auto viaok=[&](int q){int r=q%(NX*NY);for(int l=0;l<3;l++)if(!ok(4,l*NX*NY+r))return false;for(int o:myv){int dx=o%NX-r%NX,dy=o/NX-r/NX;if((dx||dy)&&dx*dx+dy*dy<32)return false;}return true;};
   auto cost=[&](int j,int q){return (1+hist[q])*(1+pf*use_[j][q]);};
   vector<char>done(t.pins.size(),0);done[0]=1;vector<int>tree=t.pins[0];int left=t.pins.size()-1;if(t.gnd)left=1;
   vector<int> own; while(left>0){gen++;unordered_map<int,int>tg;if(!t.gnd)for(size_t i=0;i<t.pins.size();i++)if(!done[i])for(int q:t.pins[i])tg[q]=i;
    int b0=1e9,b1=-1e9,b2=1e9,b3=-1e9;for(auto&g:tg){int r=g.first%(NX*NY),X=r%NX,Y=r/NX;b0=min(b0,X);b1=max(b1,X);b2=min(b2,Y);b3=max(b3,Y);}auto hz=[&](int q)->float{if(t.gnd)return 0;int r=q%(NX*NY),X=r%NX,Y=r/NX;int a=max({0,b0-X,X-b1}),b=max({0,b2-Y,Y-b3});return max(a,b)+.414f*min(a,b);};
    priority_queue<pair<float,int>,vector<pair<float,int>>,greater<>>Q;for(int q:tree){if(seen[q]!=gen||ds[q]>0){seen[q]=gen;ds[q]=0;pr[q]=-1;Q.push({hz(q),q});}}
    int end=-1;while(!Q.empty()){auto[d,q]=Q.top();Q.pop();if(d>ds[q]+hz(q)+1e-3)continue;d=ds[q];if(t.gnd){ if(q<0)break;int r=q%(NX*NY);if(pr[q]!=-1&&viaok(q)&&use_[4][q]==0){end=q;break;}}else if(tg.count(q)){end=q;break;}
     int l=q/(NX*NY),y=q/NX%NY,x=q%NX;for(int a=-1;a<2;a++)for(int b=-1;b<2;b++)if(a||b){int X=x+a,Y=y+b;if(X<1||Y<1||X>=NX-1||Y>=NY-1)continue;int z=id(l,X,Y),j=cls(z);if(!ok(j,z))continue;float e=d+(a&&b?1.414:1)*cost(j,z)*(l==1?1.15:1);if(seen[z]!=gen||e<ds[z]-1e-4){seen[z]=gen;ds[z]=e;pr[z]=q;Q.push({e+hz(z),z});}}
     if(!t.gnd&&viaok(q)){float vc=0;for(int L=0;L<3;L++)vc+=cost(4,id(L,x,y));for(int L=0;L<3;L++)if(L!=l){int z=id(L,x,y);if(!ok(cls(z),z))continue;float e=d+(t.k==3?9:12)*vc/3;if(seen[z]!=gen||e<ds[z]-1e-4){seen[z]=gen;ds[z]=e;pr[z]=q;Q.push({e+hz(z),z});}}}}
    if(end<0){fails++;t.fail=1;break;}
    Path p;if(t.gnd){p.n.push_back(end);p.c.push_back(4);}for(int q=end;q!=-1;q=pr[q]){p.n.push_back(q);p.c.push_back(cls(q));if(pr[q]!=-1&&pr[q]/(NX*NY)!=q/(NX*NY)){p.n.push_back(q);p.c.push_back(4);}}
    for(size_t a=0;a<p.n.size();a++)if(p.c[a]==4)myv.push_back(p.n[a]%(NX*NY));t.paths.push_back(p);for(int q:p.n)tree.push_back(q);if(!t.gnd){int i=tg[end];done[i]=1;for(int q:t.pins[i])tree.push_back(q);}left--;}
   add(t,1);}
  int over=0;set<int>on;for(size_t i=0;i<R.size();i++)for(auto&p:R[i].paths){for(size_t a=0;a<p.n.size();a++){len+=.1;vias+=p.c[a]==4;int u=use_[(int)p.c[a]][p.n[a]];if(u>1){over++;on.insert(i);hist[p.n[a]]+=.3;}}}
  pf=min(pf*1.25,60.);if(it%5==4||it==0||over+fails==0)cout<<"it "<<it<<" over "<<over<<" nets "<<on.size()<<" fails "<<fails<<" len "<<len<<" vias "<<vias<<endl;
  if(over+fails<best||over+fails==0){best=over+fails;ofstream w(v[2]);for(auto&t:R){for(auto&p:t.paths)for(size_t i=0;i<p.n.size();i++){int q=p.n[i];w<<t.net<<" "<<N[t.net]<<" "<<(i==0)<<" "<<q/(NX*NY)<<" "<<q%NX*G<<" "<<q/NX%NY*G<<" "<<(int)p.c[i]<<"\n";}}
   if(over+fails==0)break;}
 }
 for(auto&t:R){if(t.fail)cout<<"FAIL "<<N[t.net]<<endl;set<string>w;for(auto&p:t.paths)for(size_t a=0;a<p.n.size();a++)if(use_[(int)p.c[a]][p.n[a]]>1&&w.empty()){w.insert("");cout<<"over "<<N[t.net]<<" at "<<p.n[a]%NX*G<<","<<p.n[a]/NX%NY*G<<" L"<<p.n[a]/(NX*NY)<<endl;}}
}
