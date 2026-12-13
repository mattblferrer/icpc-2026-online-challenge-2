#include <bits/stdc++.h>
#include <immintrin.h>
using namespace std;using ll=long long;
#define forn(i,n) for(int i=0;i<n;++i)
#define fore(i,a,b) for(int i=a;i<b;++i)
#define all(x) x.begin(),x.end()
#define pb(...) push_back(__VA_ARGS__)
#define sz(x) (int)x.size()
using vvi=vector<vector<int>>;using vi=vector<int>;using vll=vector<ll>;using vd=vector<double>;using vc=vector<char>;using vf=vector<float>;using ld=long double;
#define dbg(x)
struct Reader{vc buf;size_t p=0;explicit Reader(FILE*f){size_t cap=1<<22,len=0;buf.resize(cap);while(true){size_t got=fread(buf.data()+len,1,cap-len,f);len+=got;if(len<cap)break;cap*=2;
buf.resize(cap);}buf.resize(len);buf.pb('\0');}void skip(){while(p<buf.size()&&(buf[p]==' '||buf[p]=='\n'||buf[p]=='\r'||buf[p]=='\t'||buf[p]=='\v'||buf[p]=='\f'))++p;}ll readInt(){skip();
bool neg=false;if(buf[p]=='-'||buf[p]=='+')neg=buf[p++]=='-';ll v=0;while(buf[p]>='0'&&buf[p]<='9')v=v*10+(buf[p++]-'0');return neg? -v:v;}ll readMilli(){skip();ll ip=0;
while(buf[p]>='0'&&buf[p]<='9')ip=ip*10+(buf[p++]-'0');ll fp=0;int nd=0;if(buf[p]=='.'){++p;while(buf[p]>='0'&&buf[p]<='9'){if(nd<3)fp=fp*10+(buf[p]-'0'),++nd;++p;}}while(nd<3)fp*=10,++nd;
return ip*1000+fp;}};int N;ll L0,B;vll Qm;vll O,pin,pout;vi SRm;ll QsumM;double dLog;int M;vi eu,ev;vvi preds,succs;vi lo,hi;const int SR_SHIFT=13,SR_MASK=(1<<SR_SHIFT)-1;
inline int SRv(int a,int b){return SRm[a*N+b];}inline int S(int a,int b){return SRv(a,b)>>SR_SHIFT;}inline int R(int a,int b){return SRv(a,b)&SR_MASK;}void readInput(){Reader in(stdin);
N=(int)in.readInt();L0=in.readInt();B=in.readInt();Qm.resize(N),O.resize(N),pin.resize(N),pout.resize(N);QsumM=0;double s1=0,s2=0;forn(i,N){Qm[i]=in.readMilli();O[i]=in.readInt();pin[i]=in.readInt();
pout[i]=in.readInt();QsumM+=Qm[i];const double x=log((O[i]+1.0)*(pin[i]+1.0));s1+=x,s2+=x*x;}dLog=sqrt(max(0.0,s2/N-s1/N*(s1/N)));SRm.assign((size_t)N*N,0);
forn(i,N*N)SRm[i]=(int)in.readMilli()<<SR_SHIFT;forn(i,N*N)SRm[i]|=(int)in.readMilli();M=(int)in.readInt();eu.resize(M),ev.resize(M);preds.assign(N,{}),succs.assign(N,{});forn(k,M){
eu[k]=(int)in.readInt()-1;ev[k]=(int)in.readInt()-1;succs[eu[k]].pb(ev[k]);preds[ev[k]].pb(eu[k]);}lo.resize(N),hi.resize(N);forn(i,N)lo[i]=(int)in.readInt(),hi[i]=(int)in.readInt();}struct Eval{
bool valid=false;const char*reason="";ll cost=0;ll Gm=0,Em=0;ld points=0;};inline double logObjective(ll Gm,ll Em,ll cost){
return log((double)(QsumM+Gm)*1e-3)-(double)cost/(double)B-0.002*1e-3*(double)Em;}Eval fullEval(const vi &perm){Eval e;if(sz(perm)!=N)return e.reason="wrong length",e;vi pos(N,-1);forn(k,N){
int a=perm[k];if(a<0||a>=N)return e.reason="agent identifier outside [1,N]",e;if(pos[a]>=0)return e.reason="duplicate agent",e;if(k+1<lo[a]||k+1>hi[a])return e.reason="position interval violated",e;
pos[a]=k;}forn(k,M)if(pos[eu[k]]>=pos[ev[k]])return e.reason="precedence constraint violated",e;ll context=L0,cost=0,Gm=0,Em=0;forn(k,N){int a=perm[k];cost+=pin[a]*context+pout[a]*O[a];context+=O[a];
if(k+1<N)Gm+=S(a,perm[k+1]),Em+=R(a,perm[k+1]);}e.cost=cost,e.Gm=Gm,e.Em=Em;if(cost>B)return e.reason="token-cost budget exceeded",e;e.valid=true;const ld q=(ld)QsumM/1000;
const ld upper=q+100.0L*(N-1);const ld quality=upper==0?1:(q+(ld)Gm/1000)/upper;e.points=100.0L*quality*expl(-(ld)cost/B)*expl(-0.002L*((ld)Em/1000));return e;}void printEval(const Eval&e,ostream&os){
if(!e.valid){os<<"valid: no\nreason: "<<e.reason<<"\npoints: 0.0000000000\n";return;}os<<"valid: yes\ncost: "<<e.cost<<" / "<<B<<"\n"
<<fixed<<setprecision(6)<<"gain: "<<(ld)e.Gm/1000<<"\nrisk: "<<(ld)e.Em/1000<<"\n"<<setprecision(10)<<"points: "<<e.points<<"\n";}void printOrder(const vi &perm){string s;s.reserve(N*4);forn(k,N){
if(k)s+=' ';s+=to_string(perm[k]+1);}s+='\n';fwrite(s.data(),1,s.size(),stdout);}const auto T_START=chrono::steady_clock::now();
inline double elapsed(){return chrono::duration<double>(chrono::steady_clock::now()-T_START).count();}const double TIME_LIMIT=4.7;mt19937_64 rng(20261210);ll costOf(const vi &perm){
ll context=L0,cost=0;for(int a:perm)cost+=pin[a]*context+pout[a]*O[a],context+=O[a];return cost;}vi tl,tr,topo;vector<bitset<500>>anc,desc_;bool tightOk=false;bool tightenIntervals(){tl=lo,tr=hi;
vi indeg(N);forn(v,N)indeg[v]=(int)preds[v].size();topo.clear();forn(v,N)if(!indeg[v])topo.pb(v);for(size_t h=0;h<topo.size();++h)for(int s:succs[topo[h]])if(--indeg[s]==0)topo.pb(s);
if(sz(topo)!=N)return false;anc.assign(N,{}),desc_.assign(N,{});for(int v:topo)for(int u:preds[v])anc[v]|=anc[u],anc[v].set(u);for(int h=N-1;h>=0;--h){int v=topo[h];
for(int s:succs[v])desc_[v]|=desc_[s],desc_[v].set(s);}forn(v,N){tl[v]=max(tl[v],1+(int)anc[v].count());tr[v]=min(tr[v],N-(int)desc_[v].count());}for(int v:topo)
for(int u:preds[v])tl[v]=max(tl[v],tl[u]+1);for(int h=N-1;h>=0;--h){int v=topo[h];for(int s:succs[v])tr[v]=min(tr[v],tr[s]-1);}forn(v,N)if(tl[v]>tr[v])return false;return true;}vd skey;
inline bool edfBefore(int a,int b){if(tr[a]!=tr[b])return tr[a]<tr[b];if(skey[a]!=skey[b])return skey[a]<skey[b];return a<b;}bool edfComplete(int k0,const vc &placed,const vi &rem,vi *out){
static vi cnt;cnt=rem;auto rcmp=[](int a,int b){return edfBefore(b,a);};priority_queue<int,vi,decltype(rcmp)>ready(rcmp);priority_queue<pair<int,int>,vector<pair<int,int>>,greater<>>waiting;forn(v,N)
if(!placed[v]&&cnt[v]==0)waiting.push({tl[v],v});for(int t=k0;t<=N;++t){while(!waiting.empty()&&waiting.top().first<=t)ready.push(waiting.top().second),waiting.pop();if(ready.empty())return false;
int v=ready.top();ready.pop();if(tr[v]<t)return false;if(out)out->push_back(v);for(int s:succs[v])if(--cnt[s]==0)waiting.push({tl[s],s});}return true;}void setSmithKeys(double noise){skey.assign(N,0);
normal_distribution<double>nd(0.0,1.0);forn(a,N){skey[a]=(double)O[a]/(double)pin[a];if(noise>0)skey[a]*=exp(noise*nd(rng));}}vi greedyConstruct(){const int CAP=8;vc placed(N,0);
vi rem(N),avail,cand,perm;forn(v,N){rem[v]=(int)preds[v].size();if(!rem[v])avail.pb(v);}auto place=[&](int v){placed[v]=1;for(int s:succs[v])--rem[s];};auto unplace=[&](int v){placed[v]=0;
for(int s:succs[v])++rem[s];};for(int k=1;k<=N;++k){cand.clear();for(int v:avail)if(tl[v]<=k)cand.pb(v);if(cand.empty())return{};int e=cand[0];for(int v:cand)if(edfBefore(v,e))e=v;if(tr[e]<k)return{};
int pick=e;if(tr[e]>k){sort(all(cand),[](int a,int b){return skey[a]!=skey[b]?skey[a]<skey[b]:a<b;});int tries=0;for(int c:cand){if(c==e|| ++tries>CAP)break;if(tr[c]<k)continue;place(c);
bool ok=edfComplete(k+1,placed,rem,nullptr);unplace(c);if(ok){pick=c;break;}}}place(pick);perm.pb(pick);avail.erase(find(all(avail),pick));for(int s:succs[pick])if(rem[s]==0)avail.pb(s);}return perm;}
vi SRt;struct CostLS{vi perm,pos;vll PO,PP;vi slR,slL;vi ed;ll cost=0;void init(const vi &p){perm=p;pos.assign(N,0);PO.assign(N+1,0),PP.assign(N+1,0);slR.assign(N,0),slL.assign(N,0);ed.assign(N,0);
refresh(0,N-1);cost=costOf(perm);}void refresh(int from,int to){for(int p=from;p<=to;++p){const int a=perm[p];pos[a]=p;PO[p+1]=PO[p]+O[a];PP[p+1]=PP[p]+pin[a];slR[p]=hi[a]-1-p;slL[p]=p-(lo[a]-1);}
for(int p=max(0,from-1),e=min(N-2,to);p<=e;++p)ed[p]=SRv(perm[p],perm[p+1]);}ll delta(int i,int j,int k)const{ll SOA=PO[j+1]-PO[i],SPA=PP[j+1]-PP[i];ll SOB=PO[k+1]-PO[j+1],SPB=PP[k+1]-PP[j+1];
return SOB*SPA-SOA*SPB;}bool valid(int i,int j,int k)const{int lenA=j-i+1,lenB=k-j;for(int p=i;p<=j;++p)if(slR[p]<lenB)return false;for(int p=j+1;p<=k;++p)if(slL[p]<lenA)return false;if(lenA<=lenB){
for(int p=i;p<=j;++p)for(int s:succs[perm[p]])if(pos[s]>j&&pos[s]<=k)return false;}else{for(int p=j+1;p<=k;++p)for(int u:preds[perm[p]])if(pos[u]>=i&&pos[u]<=j)return false;}return true;}
void apply(int i,int j,int k,ll d){rotate(perm.begin()+i,perm.begin()+j+1,perm.begin()+k+1);refresh(i,k);cost+=d;}ll swapDelta(int p,int q)const{int x=perm[p],y=perm[q];
ll SOM=PO[q]-PO[p+1],SPM=PP[q]-PP[p+1];return(pin[x]-pin[y])*SOM+(O[y]-O[x])*SPM+O[y]*pin[x]-O[x]*pin[y];}bool swapValid(int p,int q)const{int x=perm[p],y=perm[q];if(q+1>hi[x]||p+1<lo[y])return false;
for(int s:succs[x])if(pos[s]<=q)return false;for(int u:preds[y])if(pos[u]>=p)return false;return true;}void applySwap(int p,int q,ll d){swap(perm[p],perm[q]);refresh(p,q);cost+=d;}
bool descend(int L,double deadline){bool any=false,improved=true;while(improved&&elapsed()<deadline){improved=false;for(int i=0;i+1<N;++i){bool moved=false;fore(j,i,min(i+L,N-1)&& !moved){
int lenA=j-i+1,maxB=INT_MAX;for(int p=i;p<=j;++p)maxB=min(maxB,hi[perm[p]]-1-p);if(maxB<=0)break;fore(k,j+1,N&&k-j<=maxB){int b=perm[k];if(k-lenA<lo[b]-1)break;bool bad=false;for(int u:preds[b])
if(pos[u]>=i&&pos[u]<=j){bad=true;break;}if(bad)break;ll d=delta(i,j,k);if(d<0){apply(i,j,k,d);moved=improved=any=true;break;}}}}fore(k,1,N){bool moved=false;for(int j=k-1;j>=max(0,k-L)&& !moved;--j){
int lenB=k-j,maxA=INT_MAX;for(int p=j+1;p<=k;++p)maxA=min(maxA,p-(lo[perm[p]]-1));if(maxA<=0)break;for(int i=j;i>=0&&j-i+1<=maxA;--i){int a=perm[i];if(i+lenB>hi[a]-1)break;bool bad=false;
for(int s:succs[a])if(pos[s]>j&&pos[s]<=k){bad=true;break;}if(bad)break;ll d=delta(i,j,k);if(d<0){apply(i,j,k,d);moved=improved=any=true;break;}}}}for(int p=0;p+2<N;++p){int x=perm[p];
if(p+1<lo[x])continue;fore(q,p+2,N&&q+1<=hi[x]){ll d=swapDelta(p,q);if(d<0&&swapValid(p,q)){applySwap(p,q,d);improved=any=true;x=perm[p];}}}}return any;}void kick(int moves){if(N<2)return;
for(int m=0,tries=0;m<moves&&tries<50*moves;++tries){if(rng()%3==0){int p=(int)(rng()%N),q=(int)(rng()%N);if(p>q)swap(p,q);if(q-p<2|| !swapValid(p,q))continue;applySwap(p,q,swapDelta(p,q));++m;
continue;}int lenA=1+(int)(rng()%3),lenB=1+(int)(rng()%8);if(rng()&1)swap(lenA,lenB);if(lenA+lenB>N)continue;int i=(int)(rng()%(N-lenA-lenB+1));int j=i+lenA-1,k=j+lenB;if(!valid(i,j,k))continue;
apply(i,j,k,delta(i,j,k));++m;}}};inline void checkState(const CostLS&,const char*){}vi buildInitial(){if(!(tightOk=tightenIntervals())){}setSmithKeys(0);vi start=greedyConstruct();if(start.empty()){
vc placed(N,0);vi rem(N);forn(v,N)rem[v]=(int)preds[v].size();edfComplete(1,placed,rem,&start);if(sz(start)!=N){start.resize(N);iota(all(start),0);}}const int L=8;CostLS cur;cur.init(start);
checkState(cur,"greedy");cur.descend(L,TIME_LIMIT);checkState(cur,"descent");CostLS best=cur;int ils=0;for(int it=0;best.cost>B&&elapsed()<TIME_LIMIT;++it,++ils){if(it%20==19){setSmithKeys(0.3);
vi p=greedyConstruct();if(p.empty())continue;cur.init(p);}else{cur=best;cur.kick(2+(int)(rng()%6));checkState(cur,"kick");}cur.descend(L,TIME_LIMIT);checkState(cur,"ils descent");
if(cur.cost<=best.cost)best=cur;}return best.perm;}struct SAState:CostLS{ll Gm=0,Em=0;void initSA(const vi &p){init(p);recomputeGE();}void recomputeGE(){Gm=Em=0;
for(int k=0;k+1<N;++k)Gm+=S(perm[k],perm[k+1]),Em+=R(perm[k],perm[k+1]);}void deltaGE(int i,int j,int k,ll&dG,ll&dE)const{const int a0=perm[i],a1=perm[j],b0=perm[j+1],b1=perm[k];
int p=SRv(b1,a0),m=SRv(a1,b0);dG=(ll)(p>>SR_SHIFT)-(m>>SR_SHIFT);dE=(ll)(p&SR_MASK)-(m&SR_MASK);if(i>0){const int x=perm[i-1];p=SRv(x,b0),m=SRv(x,a0);dG+=(ll)(p>>SR_SHIFT)-(m>>SR_SHIFT);
dE+=(ll)(p&SR_MASK)-(m&SR_MASK);}if(k+1<N){const int y=perm[k+1];p=SRv(a1,y),m=SRv(b1,y);dG+=(ll)(p>>SR_SHIFT)-(m>>SR_SHIFT);dE+=(ll)(p&SR_MASK)-(m&SR_MASK);}}
void swapDeltaGE(int p,int q,ll&dG,ll&dE)const{const int x=perm[p],y=perm[q],u=perm[p+1],v=perm[q-1];int p1=SRv(y,u),p2=SRv(v,x),m1=SRv(x,u),m2=SRv(v,y);
dG=(ll)(p1>>SR_SHIFT)+(p2>>SR_SHIFT)-(m1>>SR_SHIFT)-(m2>>SR_SHIFT);dE=(ll)(p1&SR_MASK)+(p2&SR_MASK)-(m1&SR_MASK)-(m2&SR_MASK);if(p>0){const int a=perm[p-1];p1=SRv(a,y),m1=SRv(a,x);
dG+=(ll)(p1>>SR_SHIFT)-(m1>>SR_SHIFT);dE+=(ll)(p1&SR_MASK)-(m1&SR_MASK);}if(q+1<N){const int w=perm[q+1];p1=SRv(x,w),m1=SRv(y,w);dG+=(ll)(p1>>SR_SHIFT)-(m1>>SR_SHIFT);
dE+=(ll)(p1&SR_MASK)-(m1&SR_MASK);}}};const double LN_ZERO= -1e6;inline double lnQG(ll qgM){return qgM>0?log((double)qgM*1e-3):LN_ZERO;}inline double fOf(ll Gm,ll Em,ll cost){
return lnQG(QsumM+Gm)-(double)cost/(double)B-0.002e-3*(double)Em;}inline double deltaF(ll qgM,ll dG,ll dE,ll dC){double dg;if(dG==0)dg=0;else if(qgM>0&&qgM+dG>0){const double x=(double)dG/(double)qgM;
dg=fabs(x)<0.02?x*(1-x*(0.5-x*(1.0/3-x*0.25))):log1p(x);}else dg=lnQG(qgM+dG)-lnQG(qgM);return dg-(double)dC/(double)B-0.002e-3*(double)dE;}struct ExpTable{static constexpr int SZ=4096;
static constexpr double ZMAX=30.0,SCALE=SZ/ZMAX;double t[SZ+2];ExpTable(){for(int i=0;i<=SZ+1;++i)t[i]=exp(-(double)i/SCALE);}};const ExpTable EXPT;inline double fastExpNeg(double z){
const double u=z*ExpTable::SCALE;const int i=(int)u;if(i>=ExpTable::SZ)return 0.0;return EXPT.t[i]+(u-i)*(EXPT.t[i+1]-EXPT.t[i]);}long long hbMis=0;struct HBF{ll qg;double iq,ib;
explicit HBF(ll q):qg(q),iq(q>0?1.0/(double)q:0),ib(1.0/(double)B){}inline double operator()(ll dG,ll dE,ll dC)const{double dg=0;if(dG!=0){if(qg>0&&qg+dG>0){const double x=(double)dG*iq;
dg=fabs(x)<0.02?x*(1-x*(0.5-x*(1.0/3-x*0.25))):log1p(x);}else dg=lnQG(qg+dG)-lnQG(qg);}return dg-(double)dC*ib-0.002e-3*(double)dE;}};template<bool CHK>
int sweepR(const SAState&s,int i,int j,const HBF&F,double*df,int*ix,int&cnt){if(j>=N-1)return 0;const int lenA=j-i+1,kc=min(N-1,j+64);int msl=INT_MAX;for(int p=i;p<=j;++p)
if((msl=min(msl,s.slR[p]))<=0)return 0;const int kv=(int)min<ll>(kc,(ll)j+msl);const ll SOA=s.PO[j+1]-s.PO[i],SPA=s.PP[j+1]-s.PP[i],O1=s.PO[j+1],P1=s.PP[j+1];
const int*rI= &SRt[(size_t)s.perm[i]*N],*rJ= &SRm[(size_t)s.perm[j]*N];ll cG= -(ll)(s.ed[j]>>SR_SHIFT),cE= -(ll)(s.ed[j]&SR_MASK);if(i>0){const int p=SRv(s.perm[i-1],s.perm[j+1]),m=s.ed[i-1];
cG+=(ll)(p>>SR_SHIFT)-(m>>SR_SHIFT),cE+=(ll)(p&SR_MASK)-(m&SR_MASK);}int n=0,c=cnt;bool ok=true;const int NN=N;for(int k=j+1;k<=(CHK?kc:kv);++k){const int b=s.perm[k];if(ok){
bool bad=k>kv||s.slL[k]<lenA;for(int u:preds[b])if((unsigned)(s.pos[u]-i)<=(unsigned)(j-i)){bad=true;break;}if(bad){if(!CHK)break;ok=false;}}++n;const ll dC=(s.PO[k+1]-O1)*SPA-SOA*(s.PP[k+1]-P1);
const int pn=rI[b];ll dG=cG+(pn>>SR_SHIFT),dE=cE+(pn&SR_MASK);if(k+1<NN){const int q=rJ[s.perm[k+1]],m=s.ed[k];dG+=(ll)(q>>SR_SHIFT)-(m>>SR_SHIFT),dE+=(ll)(q&SR_MASK)-(m&SR_MASK);}if(CHK){ll eG,eE;
s.deltaGE(i,j,k,eG,eE);hbMis+=(ok!=s.valid(i,j,k))+(dC!=s.delta(i,j,k))+(dG!=eG)+(dE!=eE);}if(CHK&& !ok)continue;df[c]=F(dG,dE,dC),ix[c]=k,c+=s.cost+dC<=B;}cnt=c;return n;}template<bool CHK>
int sweepL(const SAState&s,int j,int k,const HBF&F,double*df,int*ix,int&cnt){if(j<0)return 0;const int lenB=k-j,ic=max(0,j+1-64);int msl=INT_MAX;for(int p=j+1;p<=k;++p)
if((msl=min(msl,s.slL[p]))<=0)return 0;const int iv=(int)max<ll>(ic,(ll)j+1-msl);const ll SOB=s.PO[k+1]-s.PO[j+1],SPB=s.PP[k+1]-s.PP[j+1],O1=s.PO[j+1],P1=s.PP[j+1];
const int*rK= &SRm[(size_t)s.perm[k]*N],*rB= &SRt[(size_t)s.perm[j+1]*N];ll cG= -(ll)(s.ed[j]>>SR_SHIFT),cE= -(ll)(s.ed[j]&SR_MASK);if(k+1<N){const int p=SRv(s.perm[j],s.perm[k+1]),m=s.ed[k];
cG+=(ll)(p>>SR_SHIFT)-(m>>SR_SHIFT),cE+=(ll)(p&SR_MASK)-(m&SR_MASK);}int n=0,c=cnt;bool ok=true;for(int i=j;i>=(CHK?ic:iv);--i){const int a=s.perm[i];if(ok){bool bad=i<iv||s.slR[i]<lenB;
for(int v:succs[a])if((unsigned)(s.pos[v]-j-1)<(unsigned)lenB){bad=true;break;}if(bad){if(!CHK)break;ok=false;}}++n;const ll dC=SOB*(P1-s.PP[i])-(O1-s.PO[i])*SPB;const int pn=rK[a];
ll dG=cG+(pn>>SR_SHIFT),dE=cE+(pn&SR_MASK);if(i>0){const int q=rB[s.perm[i-1]],m=s.ed[i-1];dG+=(ll)(q>>SR_SHIFT)-(m>>SR_SHIFT),dE+=(ll)(q&SR_MASK)-(m&SR_MASK);}if(CHK){ll eG,eE;s.deltaGE(i,j,k,eG,eE);
hbMis+=(ok!=s.valid(i,j,k))+(dC!=s.delta(i,j,k))+(dG!=eG)+(dE!=eE);}if(CHK&& !ok)continue;df[c]=F(dG,dE,dC),ix[c]=i,c+=s.cost+dC<=B;}cnt=c;return n;}struct FastRng{uint64_t s;
explicit FastRng(uint64_t seed):s(seed?seed:88172645463325252ULL){}inline uint64_t next(){s^=s>>12,s^=s<<25,s^=s>>27;return s*2685821657736338717ULL;}};const uint32_t SWAP_PCT=25;
inline uint32_t fld(uint64_t w,int f){return(uint32_t)(w>>(16*f))&0xFFFFu;}inline int scale16(uint32_t u,uint32_t n){return(int)((u*n)>>16);}constexpr uint32_t pct16(uint32_t p){return(p<<16)/100;}
inline int lenOf(uint32_t u,uint32_t v){if(u<pct16(15))return 1;if(u<pct16(35))return 2+scale16(v,3);if(u<pct16(65))return 5+scale16(v,8);return 13+scale16(v,100-12);}
inline int distOf(uint32_t u,uint32_t v){if(u<pct16(50))return 2+scale16(v,3);if(u<pct16(80))return 5+scale16(v,12);if(u<pct16(95))return 17+scale16(v,48);return 65+scale16(v,436);}struct Move{
bool isSwap;int i,j,k;uint32_t ru;int hb,xi,xe;};const uint32_t TGT_PCT=50;vi candSucc,candPred;int candK=0;void buildCandidates(double qgReal){candK=min(10,N-1);
candSucc.assign((size_t)N*max(candK,1),0);candPred.assign((size_t)N*max(candK,1),0);if(candK<=0)return;const double lam=0.002*qgReal;vector<pair<double,int>>v(N);forn(a,N){int c=0;forn(b,N)
if(b!=a)v[c++]={-(S(a,b)-lam*R(a,b)),b};partial_sort(v.begin(),v.begin()+candK,v.begin()+c);forn(t,candK)candSucc[(size_t)a*candK+t]=v[t].second;}forn(b,N){int c=0;forn(a,N)
if(a!=b)v[c++]={-(S(a,b)-lam*R(a,b)),a};partial_sort(v.begin(),v.begin()+candK,v.begin()+c);forn(t,candK)candPred[(size_t)b*candK+t]=v[t].second;}}
inline bool sampleTargeted(FastRng&r,uint64_t w,const CostLS&st,Move&m){int a,b;const int x=scale16(fld(w,1),(uint32_t)N),t=scale16(fld(w,2),(uint32_t)candK);const uint32_t g=fld(w,3);
if(g&0x8000u)a=x,b=candSucc[(size_t)x*candK+t];else b=x,a=candPred[(size_t)x*candK+t];const int pa=st.pos[a],pb=st.pos[b];if(pb==pa+1)return false;const bool side=g&0x4000u;
if((g&0x3FFFu)<(25<<14)/100){int p,q;if(side)p=pa+1,q=pb;else p=pb-1,q=pa;if(p>q)swap(p,q);if(p<0||q>=N||q-p<2)return false;m.isSwap=true,m.i=p,m.k=q;m.ru=(uint32_t)(r.next()>>32);return true;}
m.isSwap=false;const uint64_t w2=r.next();m.ru=(uint32_t)(w2>>32);const int len=lenOf(fld(w2,0),fld(w2,1));if(pb>pa+1){if(side){m.i=pa+1,m.j=pb-1,m.k=min(N-1,pb+len-1);}else{
m.j=pa,m.k=pb-1,m.i=max(0,pa-len+1);}m.hb=side?1:2,m.xi=pa+1,m.xe=pb-1;}else{m.i=pb,m.k=pa;if(side)m.j=min(pa-1,pb+len-1);else m.j=max(pb,pa-len);}return true;}uint32_t thTgt=0,thSwap=0,thSwapFb=0;
void setMoveMix(){thTgt=(candK>0&&N>=4)?pct16(TGT_PCT):0;thSwapFb=N>=3?pct16(SWAP_PCT):0;thSwap=thTgt+(uint32_t)(((uint64_t)(65536-thTgt)*thSwapFb)>>16);}
inline void sampleAny(FastRng&r,Move&m,const CostLS&st){uint64_t w=r.next();bool isSwap;m.hb=0;if(fld(w,0)<thTgt){if(sampleTargeted(r,w,st,m))return;w=r.next();isSwap=fld(w,0)<thSwapFb;}else{
isSwap=fld(w,0)<thSwap;}const uint64_t w2=r.next();m.ru=(uint32_t)(w2>>32);m.isSwap=isSwap;if(isSwap){const int d=min(distOf(fld(w,1),fld(w,2)),N-1);m.i=scale16(fld(w,3),(uint32_t)(N-d));m.k=m.i+d;
return;}const int lenA=min(lenOf(fld(w,1),fld(w,2)),N-1);const int lenB=min(lenOf(fld(w,3),fld(w2,0)),N-lenA);m.i=scale16(fld(w2,1),(uint32_t)(N-lenA-lenB+1));m.j=m.i+lenA-1;m.k=m.j+lenB;
if(50>=100&&0)m.hb=3;else{const uint64_t w3=r.next();if(fld(w3,0)<pct16(50))m.hb=0?3:1+(int)(fld(w3,1)&1);}m.xi=scale16(fld(w2,1),(uint32_t)(N-lenA+1)),m.xe=m.xi+lenA-1;}
inline void checkSA(const SAState&,const char*){}void randomWalk(SAState&s,FastRng&r,int moves){for(int m=0,tries=0;m<moves&&tries<200*moves;++tries){Move mv;sampleAny(r,mv,s);ll dC,dG,dE;
if(mv.isSwap){dC=s.swapDelta(mv.i,mv.k);if(s.cost+dC>B|| !s.swapValid(mv.i,mv.k))continue;s.swapDeltaGE(mv.i,mv.k,dG,dE);s.applySwap(mv.i,mv.k,dC);}else{dC=s.delta(mv.i,mv.j,mv.k);
if(s.cost+dC>B|| !s.valid(mv.i,mv.j,mv.k))continue;s.deltaGE(mv.i,mv.j,mv.k,dG,dE);s.apply(mv.i,mv.j,mv.k,dC);}s.Gm+=dG,s.Em+=dE;++m;}}inline double deltaFExact(ll qgM,ll dG,ll dE,ll dC){double dg=0;
if(dG!=0)dg=(qgM>0&&qgM+dG>0)?log1p((double)dG/(double)qgM):lnQG(qgM+dG)-lnQG(qgM);return dg-(double)dC/(double)B-0.002e-3*(double)dE;}vi polishOrder(const vi &start,double deadline){SAState s;
s.initSA(start);const int K=candK;long long moves=0,sweeps=0,evals=0,swapMoves=0;[[maybe_unused]]const double t0=elapsed(),f0=fOf(s.Gm,s.Em,s.cost);int bt=0,bi=0,bj=0,bk=0;ll bdC=0,bdG=0,bdE=0;
double bdf=1e-12;auto commit=[&](int type,int i,int j,int k,ll dC,ll dG,ll dE){if(type==1)s.apply(i,j,k,dC);else s.applySwap(i,k,dC),++swapMoves;s.Gm+=dG,s.Em+=dE;++moves;};
auto tryBlock=[&](int i,int j,int k)->bool{++evals;const ll dC=s.delta(i,j,k);if(s.cost+dC>B)return false;ll dG,dE;s.deltaGE(i,j,k,dG,dE);const double df=deltaFExact(QsumM+s.Gm,dG,dE,dC);
if(df<=bdf|| !s.valid(i,j,k))return false;if(0==0)return commit(1,i,j,k,dC,dG,dE),true;bt=1,bi=i,bj=j,bk=k,bdC=dC,bdG=dG,bdE=dE,bdf=df;return false;};auto trySwap=[&](int p,int q)->bool{
if(p>q)swap(p,q);if(p<0||q>=N||q-p<2)return false;++evals;const ll dC=s.swapDelta(p,q);if(s.cost+dC>B)return false;ll dG,dE;s.swapDeltaGE(p,q,dG,dE);const double df=deltaFExact(QsumM+s.Gm,dG,dE,dC);
if(df<=bdf|| !s.swapValid(p,q))return false;if(0==0)return commit(2,p,0,q,dC,dG,dE),true;bt=2,bi=p,bk=q,bdC=dC,bdG=dG,bdE=dE,bdf=df;return false;};auto scanRow=[&](int i)->bool{bt=0,bdf=1e-12;
const int x1=s.perm[i];const int*px1= &candPred[(size_t)x1*K];if(i>=1){const int a=s.perm[i-1];const int*sa= &candSucc[(size_t)a*K];forn(t,K){const int j=s.pos[sa[t]]-1;if(j<i)continue;forn(u,K){
const int k=s.pos[px1[u]];if(k>j&&tryBlock(i,j,k))return true;}const int*sxe= &candSucc[(size_t)s.perm[j]*K];forn(u,K){const int k=s.pos[sxe[u]]-1;if(k>j&&tryBlock(i,j,k))return true;}}}forn(u,K){
const int k=s.pos[px1[u]];if(k<i+1||k>N-2)continue;const int*pc= &candPred[(size_t)s.perm[k+1]*K];forn(v,K){const int j=s.pos[pc[v]];if(j>=i&&j<k&&tryBlock(i,j,k))return true;}}
const int*sx= &candSucc[(size_t)x1*K];forn(t,K){const int pb=s.pos[sx[t]];if(trySwap(i+1,pb)||trySwap(i,pb-1))return true;}forn(t,K){const int pa=s.pos[px1[t]];
if(trySwap(pa+1,i)||trySwap(i-1,pa))return true;}if(bt){commit(bt,bi,bj,bk,bdC,bdG,bdE);return true;}return false;};bool timeUp=false,improved=true;while(improved&& !timeUp){improved=false;++sweeps;
forn(i,N){if(elapsed()>=deadline){timeUp=true;break;}while(scanRow(i)){improved=true;if(elapsed()>=deadline)break;}}}checkSA(s,"polish end");return s.perm;}vi consOrd;
void hungarian(int n,vd &A,vi &su){vd u(n+1),v(n+1),mv(n+1);vi p(n+1),way(n+1);vc used(n+1);for(int i=1;i<=n;++i){p[0]=i;int j0=0;fill(all(mv),1e18),fill(all(used),0);do{used[j0]=1;int i0=p[j0],j1=0;
double d=1e18;const double*r= &A[(size_t)(i0-1)*n];for(int j=1;j<=n;++j)if(!used[j]){double c=r[j-1]-u[i0]-v[j];if(c<mv[j])mv[j]=c,way[j]=j0;if(mv[j]<d)d=mv[j],j1=j;}for(int j=0;j<=n;++j)
if(used[j])u[p[j]]+=d,v[j]-=d;else mv[j]-=d;j0=j1;}while(p[j0]);do{int j1=way[j0];p[j0]=p[j1],j0=j1;}while(j0);}su.assign(n,0);for(int j=1;j<=n;++j)su[p[j]-1]=j-1;forn(i,n)
forn(j,n)A[(size_t)i*n+j]=A[(size_t)i*n+j]-u[i+1]-v[j+1];}struct Ent{double r;int v,id;};struct Assign{vc al;vd A;vi su;vector<vector<Ent>>row;}asg;double asgF=0;void buildAssign(double gain= -1){
const int n=N+1;vc &al=asg.al;vd &A=asg.A;vi &su=asg.su;al.assign((size_t)n*n,0),A.resize((size_t)n*n);forn(u,N)forn(v,N)al[(size_t)u*n+v]= !(u==v||anc[u][v]||(desc_[u][v]&&(anc[v]&desc_[u]).any())||
max(tl[u],tl[v]-1)>min(tr[u],tr[v]-1));forn(v,N)al[(size_t)N*n+v]=tl[v]==1,al[(size_t)v*n+N]=tr[v]==N;double G=0,mx=0,Q=QsumM/1000.0;forn(u,N){int r=0;forn(v,N)r=max(r,S(u,v));
G+=r/1000.0,mx=max(mx,r/1000.0);}G-=mx;if(gain>=0)G=gain;double qg=1;fore(it,gain>=0,2){if(Q+G>0)qg=Q+G;const double lam=0.002*(Q+G);forn(x,n)forn(y,n)
A[(size_t)x*n+y]=al[(size_t)x*n+y]? -(x<N&&y<N?S(x,y)-lam*R(x,y):0.0):1e9;hungarian(n,A,su);if(gain>=0)break;G=0;forn(x,N)if(su[x]<N)G+=S(x,su[x])/1000.0;}asgF=1.0/(1000.0*(Q+G>0?Q+G:qg));}
struct Beam{double kappa=1.4,op=300*0.01;double w=4096,wmax=16384;double tEnd=0;};vi construct(const Beam&bs){if(asg.su.empty())buildAssign();const int n=N+1;const double fG=asgF;ll constC=0;
forn(v,N)constC+=L0*pin[v]+pout[v]*O[v];const vc &al=asg.al;const vd &A=asg.A;const vi &su=asg.su;auto rc=[&](int x,int y){return A[(size_t)x*n+y];};vi so(N),sr(N),eo(N),er(n),le(N),te(N);
iota(all(so),0),iota(all(eo),0);sort(all(so),[](int a,int b){ll x=O[a]*pin[b],y=O[b]*pin[a];return x!=y?x<y:a<b;});sort(all(eo),edfBefore);forn(i,N)er[eo[i]]=i,le[i]=tl[eo[i]],te[i]=tr[eo[i]];er[N]=N;
vd cv(N);vi sp(n),se(n);vd pIn(n,0),pOut(n,0);forn(y,n){double a=1e18,b=1e18;forn(x,n){if(y!=su[x]&&al[(size_t)x*n+y])a=min(a,rc(x,y));if(x!=su[y]&&al[(size_t)y*n+x])b=min(b,rc(y,x));}
pIn[er[y]]=a<1e17?max(0.0,a):0,pOut[er[y]]=b<1e17?max(0.0,b):0;se[er[y]]=er[su[y]],sp[er[su[y]]]=er[y];}const double op=0.5*bs.op;forn(v,N)cv[v]=op*pIn[v];const double cvm= *max_element(all(cv));
ll acc=0;const int NW=(N+63)>>6;vi po(N+1),qo(N+1),sq,os(N),ps(N);vector<pair<int,uint64_t>>pm;vll oe(N),pe(N),dl(N);vvi rel(N+2);auto red=[](int u,int v){return(anc[v]&desc_[u]).any();};forn(i,N){
const int v=eo[i];uint64_t m[8]={};for(int u:preds[v])if(!red(u,v))m[er[u]>>6]|=1ULL<<(er[u]&63);forn(w,NW)if(m[w])pm.pb({w,m[w]});for(int s:succs[v])if(!red(v,s))sq.pb(er[s]);
po[i+1]=sz(pm),qo[i+1]=sz(sq),oe[i]=O[v],pe[i]=pin[v],rel[le[i]].pb(i);}forn(i,N)os[i]=(int)O[so[i]],ps[i]=(int)pin[so[i]],so[i]=er[so[i]],sr[so[i]]=i;mt19937_64 zr(12345);vector<uint64_t>zb(N),zl(N);
forn(v,N)zb[er[v]]=zr(),zl[er[v]]=zr();struct St{uint64_t ue[8],us[8];uint64_t av[8];int bO[8],bP[8];unsigned char nu[8];int last;double reg;ll lb;uint64_t h;double oi,oo;};struct Ch{double reg;ll lb;
int v;double oi,oo;};struct Key{double sc;uint32_t t,i;};struct Act{Ent x;double q,z;};vector<Key>ks,k2;vi kb,kc;St s0{};s0.last=N,s0.lb=constC;forn(i,N){const uint64_t b=1ULL<<(i&63);
s0.ue[i>>6]|=b,s0.us[i>>6]|=b,s0.bO[i>>6]+=os[i],s0.bP[i>>6]+=ps[i],++s0.nu[i>>6];if(po[i]==po[i+1]&&le[i]==1)s0.av[i>>6]|=b;}for(int v:so)s0.lb+=acc*pe[v],acc+=oe[v];{vi rem(N);
forn(v,N)rem[v]=(int)preds[v].size();if(!edfComplete(1,vc(N,0),rem,nullptr))return{};}const int W0=(int)min({bs.wmax,2.4e7/N,max(1.0,bs.w*250000.0/((double)N*N))});vector<uint32_t>tree;
vector<size_t>lv(N+2,0);tree.reserve((size_t)W0*N);auto&row0=asg.row;if(row0.empty()){row0.resize(n);forn(L,n){forn(i,N)row0[L].pb({rc(L<N?eo[L]:N,eo[i]),i,eo[i]});
sort(row0[L].begin(),row0[L].end(),[](const Ent&a,const Ent&b){return a.r!=b.r?a.r<b.r:a.id<b.id;});}}vector<vector<Ent>>row=row0;vector<Act>act;vi ra(n),rb(n),rx(n),rk(n,0);int Wb=W0;
vector<St>beam{s0},nb;vector<Ch>ch;const double tb=elapsed();[[maybe_unused]]double done=0,rT=0,rP=0,lastP=0,tl0=tb;double use=1;const double kB=bs.kappa/(double)B*(1-1e-12);
[[maybe_unused]]int wmin=W0,redos=0;int HBITS=4;while((1<<HBITS)<4*W0)++HBITS;vector<uint64_t>hk(1<<HBITS);vi hs(1<<HBITS,0);int stamp=0;for(int k=1;k<=N;++k){const double t=elapsed();
rT=0.95*rT+t-tl0,rP=0.95*rP+lastP,tl0=t;if(done>=8.0*W0||t-tb>0.05*(bs.tEnd-tb))Wb=(int)max(128.0,min((double)W0,(bs.tEnd-t)*rP/(rT*(N-k+1))));const int nP=sz(beam);done+=nP,lastP=nP;
uint64_t un[8]={},aa[8]={},is[8];fill(is,is+8,~0ULL);for(const St&s:beam)forn(w,8)un[w]|=s.ue[w],aa[w]|=s.av[w],is[w]&=s.us[w];int iO[8],iP[8],nU=0;forn(w,NW)nU+=__builtin_popcountll(un[w]);
for(int i=0,aO=0,aP=0;i<N;++i){if(!(i&63))iO[i>>6]=aO,iP[i>>6]=aP;dl[so[i]]=(ll)os[i]*aP-(ll)ps[i]*aO;if(is[i>>6]>>(i&63)&1)aO+=os[i],aP+=ps[i];}act.clear();lv[k]=tree.size();
const int step=k<N?max(1,nP/64):1;double mg=1.3,cut;again:cut=1e300,ch.clear(),ks.clear();forn(ph,2){for(int pi=0;pi<nP;pi+=ph?1:step){if(ph&&pi%step==0)continue;const St&s=beam[pi];int e= -1;
forn(w,NW&&e<0)if(s.av[w])e=w*64+__builtin_ctzll(s.av[w]);if(e<0)continue;const int L=s.last;const double*rL= &A[(size_t)(L<N?eo[L]:N)*n];auto pl=[&](int a){return!(s.ue[a>>6]>>(a&63)&1);};
const int y=se[L];const bool yu=y==N|| !pl(y);const double ooL=yu?s.oo:s.oo-pOut[L];const double sb=(s.reg+op*((yu?s.oi+pIn[y]:s.oi)+ooL))*fG+kB*(double)s.lb;const double lim=cut-sb+1e-9*(1+fabs(sb));
Ent cd[8+2];int m=1,ts= -1;cd[0]={rL[eo[e]],e,eo[e]};if(te[e]>k){auto&rw=row[L];if(rk[L]!=k){rk[L]=k;auto out=[&](const Ent&x){return!(un[x.v>>6]>>(x.v&63)&1);};
if(sz(rw)*4>nU*5)rw.erase(remove_if(all(rw),out),rw.end());ra[L]=sz(act);int i=0;for(;i<sz(rw)&&sz(act)<ra[L]+20;++i)if(aa[rw[i].v>>6]>>(rw[i].v&63)&1)act.pb({rw[i],0,0});rx[L]=i,rb[L]=sz(act);
double z=i<sz(rw)?(rw[i].r-cvm)*fG:1e300;for(int j=rb[L]-1;j>=ra[L];--j){Act&a=act[j];a.q=(a.x.r-cv[a.x.v])*fG+kB*(double)dl[a.x.v],a.z=z=min(z,a.q);}}int c=0;
const Act*a=act.data()+ra[L],*ae=act.data()+rb[L];for(;a<ae&&c<8&&a->z<=lim;++a){const int b=s.av[a->x.v>>6]>>(a->x.v&63)&1;cd[m]=a->x,m+=b&(a->q<=lim)&(a->x.v!=e),c+=b;}if(a==ae)
fore(i,rx[L],sz(rw)&&c<8)if(s.av[rw[i].v>>6]>>(rw[i].v&63)&1){++c;if(rw[i].v!=e)cd[m++]=rw[i];}}forn(j,m){const int v=cd[j].v;Ch c;c.v=v,c.reg=s.reg+cd[j].r+(k==N?rc(cd[j].id,N):0.0);
double oi=s.oi,oo=ooL;const int x=sp[v];if(x!=L){if(x==N||pl(x))oi-=pIn[v];else if(x!=v)oo+=pOut[x];}if(y!=v&&yu)oi+=pIn[y];if(k==N)oi=oo=0;c.oi=oi,c.oo=oo;const double g=(c.reg+op*(oi+oo))*fG;
c.lb=s.lb+dl[v];if(g+kB*(double)c.lb>=cut)continue;if(v!=e){for(int w=0,q=k;ts<0;++w){if(w==NW)ts=N;else if(te[w*64]>=q+s.nu[w])q+=s.nu[w];else for(uint64_t x=s.ue[w];x;x&=x-1,++q){
const int b=te[w*64+__builtin_ctzll(x)];if(b==q||b==N){ts=b;break;}}}if(te[v]>ts)continue;}const int q=sr[v],qw=q>>6;ll aO= -iO[qw],aP= -iP[qw];forn(w,qw)aO+=s.bO[w],aP+=s.bP[w];
for(uint64_t x=s.us[qw]& ~is[qw]&((1ULL<<(q&63))-1);x;x&=x-1)aO+=os[qw*64+__builtin_ctzll(x)],aP+=ps[qw*64+__builtin_ctzll(x)];c.lb+=oe[v]*aP-pe[v]*aO;if(c.lb>B)continue;
const double sc=g+bs.kappa*(double)c.lb/(double)B;if(sc>=cut)continue;ks.pb({sc,(uint32_t)pi<<9|cd[j].id,(uint32_t)ch.size()}),ch.pb(c);}}const size_t q=(size_t)(Wb*use*mg*((nP-1)/step+1)/nP);
if(!ph&&step>1&&q<ks.size()){nth_element(ks.begin(),ks.begin()+q,ks.end(),[](const Key&a,const Key&b){return a.sc<b.sc;});cut=nextafter(ks[q].sc,1e300);
ks.erase(remove_if(all(ks),[&](const Key&x){return x.sc>=cut;}),ks.end());}}const int nk=sz(ks),NB=nk/2+1;double ka=1e300,kz= -1e300;for(const Key&x:ks)ka=min(ka,x.sc),kz=max(kz,x.sc);
const double kf=kz>ka?(NB-1)/(kz-ka):0;kb.resize(nk),k2.resize(nk),kc.assign(NB+1,0);forn(j,nk)++kc[(kb[j]=max(0,min(NB-1,(int)((ks[j].sc-ka)*kf))))+1];for(int j=1;j<=NB;++j)kc[j]+=kc[j-1];
forn(j,nk)k2[kc[kb[j]]++]=ks[j];nb.clear(),++stamp;int i=0;for(int d=0,bk=0;i<nk&&sz(nb)<Wb;++i){if(i==d){while(d==i)d=kc[bk++];if(d-i>1)
sort(k2.begin()+i,k2.begin()+d,[](const Key&a,const Key&b){return a.sc!=b.sc?a.sc<b.sc:a.t<b.t;});}const Ch&c=ch[k2[i].i];const St&p=beam[k2[i].t>>9];const int v=c.v,r=sr[v];
const uint64_t key=(p.h^zb[v])^zl[v];size_t hi=(key*0x9E3779B97F4A7C15ULL)>>(64-HBITS);while(hs[hi]==stamp&&hk[hi]!=key)hi=(hi+1)&((1<<HBITS)-1);if(hs[hi]==stamp)continue;hs[hi]=stamp,hk[hi]=key;
nb.pb(p);St&t=nb.back();t.ue[v>>6]&= ~(1ULL<<(v&63)),t.av[v>>6]&= ~(1ULL<<(v&63)),--t.nu[v>>6];t.us[r>>6]&= ~(1ULL<<(r&63)),t.bO[r>>6]-=os[r],t.bP[r>>6]-=ps[r];auto ready=[&](int s){
fore(j,po[s],po[s+1])if(pm[j].second&t.ue[pm[j].first])return;t.av[s>>6]|=1ULL<<(s&63);};fore(j,qo[v],qo[v+1])if(le[sq[j]]<=k)ready(sq[j]);for(int s:rel[k+1])ready(s);tree.pb(k2[i].t);
t.last=v,t.reg=c.reg,t.lb=c.lb,t.h^=zb[v],t.oi=c.oi,t.oo=c.oo;}if(sz(nb)<Wb&&cut<1e300){++redos,mg*=2,tree.resize(lv[k]);goto again;}if(nb.empty())return{};
use=max((double)i/(double)nb.size(),use*0.95);swap(beam,nb);}ld bestP= -1;vi perm(N),best;forn(i,sz(beam)){for(int j=N,q=i;j>=1;--j){const uint32_t t=tree[lv[j]+q];perm[j-1]=t&511,q=t>>9;}
Eval e=fullEval(perm);if(e.valid&&e.points>bestP)bestP=e.points,best=perm;}return best;}
#ifndef PRICE
#define PRICE 1
#endif
#if PRICE && !defined(__x86_64__)
#undef PRICE
#define PRICE 0
#endif
#if PRICE
#define AVX __attribute__((target("avx2,fma")))
AVX void gemv(const float*const*rows,int nr,const float*z,const int*B,int nb,float*out){int i=0;for(;i+8<=nr;i+=8){const float*const*r=rows+i;
__m256 a0=_mm256_setzero_ps(),a1=a0,a2=a0,a3=a0,a4=a0,a5=a0,a6=a0,a7=a0;forn(l,nb){const int j=B[l];const __m256 x=_mm256_loadu_ps(z+l*8);
a0=_mm256_fmadd_ps(x,_mm256_loadu_ps(r[0]+j),a0),a1=_mm256_fmadd_ps(x,_mm256_loadu_ps(r[1]+j),a1);a2=_mm256_fmadd_ps(x,_mm256_loadu_ps(r[2]+j),a2),a3=_mm256_fmadd_ps(x,_mm256_loadu_ps(r[3]+j),a3);
a4=_mm256_fmadd_ps(x,_mm256_loadu_ps(r[4]+j),a4),a5=_mm256_fmadd_ps(x,_mm256_loadu_ps(r[5]+j),a5);a6=_mm256_fmadd_ps(x,_mm256_loadu_ps(r[6]+j),a6),a7=_mm256_fmadd_ps(x,_mm256_loadu_ps(r[7]+j),a7);}
a0=_mm256_hadd_ps(_mm256_hadd_ps(a0,a1),_mm256_hadd_ps(a2,a3));a4=_mm256_hadd_ps(_mm256_hadd_ps(a4,a5),_mm256_hadd_ps(a6,a7));
_mm256_storeu_ps(out+i,_mm256_add_ps(_mm256_permute2f128_ps(a0,a4,0x20),_mm256_permute2f128_ps(a0,a4,0x31)));}for(;i<nr;++i){__m256 a=_mm256_setzero_ps();
forn(l,nb)a=_mm256_fmadd_ps(_mm256_loadu_ps(z+l*8),_mm256_loadu_ps(rows[i]+B[l]),a);float t[8];_mm256_storeu_ps(t,a);out[i]=t[0]+t[1]+t[2]+t[3]+t[4]+t[5]+t[6]+t[7];}}
AVX void gemvT(const float*const*rows,const float*y,int nr,const int*B,int nb,float*out){forn(l,nb)_mm256_storeu_ps(out+l*8,_mm256_setzero_ps());int i=0;for(;i+8<=nr;i+=8){const float*const*r=rows+i;
const __m256 y0=_mm256_set1_ps(y[i]),y1=_mm256_set1_ps(y[i+1]),y2=_mm256_set1_ps(y[i+2]),y3=_mm256_set1_ps(y[i+3]);
const __m256 y4=_mm256_set1_ps(y[i+4]),y5=_mm256_set1_ps(y[i+5]),y6=_mm256_set1_ps(y[i+6]),y7=_mm256_set1_ps(y[i+7]);forn(l,nb){const int j=B[l];
__m256 a=_mm256_fmadd_ps(y0,_mm256_loadu_ps(r[0]+j),_mm256_loadu_ps(out+l*8));a=_mm256_fmadd_ps(y1,_mm256_loadu_ps(r[1]+j),a);a=_mm256_fmadd_ps(y2,_mm256_loadu_ps(r[2]+j),a);
a=_mm256_fmadd_ps(y3,_mm256_loadu_ps(r[3]+j),a);a=_mm256_fmadd_ps(y4,_mm256_loadu_ps(r[4]+j),a);a=_mm256_fmadd_ps(y5,_mm256_loadu_ps(r[5]+j),a);a=_mm256_fmadd_ps(y6,_mm256_loadu_ps(r[6]+j),a);
_mm256_storeu_ps(out+l*8,_mm256_fmadd_ps(y7,_mm256_loadu_ps(r[7]+j),a));}}for(;i<nr;++i){const __m256 x=_mm256_set1_ps(y[i]);
forn(l,nb)_mm256_storeu_ps(out+l*8,_mm256_fmadd_ps(x,_mm256_loadu_ps(rows[i]+B[l]),_mm256_loadu_ps(out+l*8)));}}AVX float mulMax(float*a,const float*u,const float*w,const int*B,int nb){
__m256 x=_mm256_setzero_ps();forn(l,nb){const __m256 y=_mm256_mul_ps(_mm256_loadu_ps(u+B[l]),_mm256_loadu_ps(w+B[l]));_mm256_storeu_ps(a+l*8,y),x=_mm256_max_ps(x,y);}float t[8];_mm256_storeu_ps(t,x);
const float m= *max_element(t,t+8);const __m256 s=_mm256_set1_ps(1/max(m,1e-37f));forn(l,nb)_mm256_storeu_ps(a+l*8,_mm256_mul_ps(_mm256_loadu_ps(a+l*8),s));return m;}
AVX void nodeRow(const float*add,const float*c0,const float*c1,const float*c2,const int*lo,const int*hi,int k,float T,float P,const int*B,int nb,float*p){const __m256 none=_mm256_set1_ps(-1e30f);
__m256 mx=none;{const __m256 t=_mm256_set1_ps(T),q=_mm256_set1_ps(P);const __m256i kk=_mm256_set1_epi32(k);forn(l,nb){const int j=B[l];
__m256 w=_mm256_fnmadd_ps(_mm256_loadu_ps(c2+j),q,_mm256_fnmadd_ps(_mm256_loadu_ps(c1+j),t,_mm256_loadu_ps(c0+j)));w=_mm256_add_ps(w,_mm256_loadu_ps(add+j));
const __m256i bad=_mm256_or_si256(_mm256_cmpgt_epi32(_mm256_loadu_si256((const __m256i*)(lo+j)),kk),_mm256_cmpgt_epi32(kk,_mm256_loadu_si256((const __m256i*)(hi+j))));
w=_mm256_blendv_ps(w,none,_mm256_castsi256_ps(bad));_mm256_storeu_ps(p+j,w),mx=_mm256_max_ps(mx,w);}}float mt[8];_mm256_storeu_ps(mt,mx),mx=_mm256_set1_ps(*max_element(mt,mt+8));forn(l,nb){
const int j=B[l];const __m256 w=_mm256_loadu_ps(p+j);const __m256 x=_mm256_max_ps(_mm256_sub_ps(w,mx),_mm256_set1_ps(-69.f));
const __m256 n=_mm256_round_ps(_mm256_mul_ps(x,_mm256_set1_ps(1.44269504f)),8);const __m256 r=_mm256_fnmadd_ps(n,_mm256_set1_ps(0.69314718f),x);
__m256 y=_mm256_fmadd_ps(r,_mm256_set1_ps(0.0416667f),_mm256_set1_ps(0.1666667f));y=_mm256_fmadd_ps(y,r,_mm256_set1_ps(0.5f));y=_mm256_fmadd_ps(y,r,_mm256_set1_ps(1.f));
y=_mm256_fmadd_ps(y,r,_mm256_set1_ps(1.f));const __m256i e=_mm256_slli_epi32(_mm256_add_epi32(_mm256_cvtps_epi32(n),_mm256_set1_epi32(127)),23);y=_mm256_mul_ps(y,_mm256_castsi256_ps(e));
_mm256_storeu_ps(p+j,_mm256_and_ps(y,_mm256_cmp_ps(w,_mm256_set1_ps(-1e29f),_CMP_GT_OQ)));}}AVX float addVisits(const float*f,const float*b,const int*B,int nb,float*x){
const __m256 g=_mm256_set1_ps(1e15f);__m256 a=_mm256_setzero_ps();forn(l,nb)a=_mm256_fmadd_ps(_mm256_mul_ps(_mm256_loadu_ps(f+l*8),g),_mm256_mul_ps(_mm256_loadu_ps(b+B[l]),g),a);float t[8];
_mm256_storeu_ps(t,a);const float s=t[0]+t[1]+t[2]+t[3]+t[4]+t[5]+t[6]+t[7];const __m256 q=_mm256_set1_ps(1e15f/max(s,1e-30f));forn(l,nb){
const __m256 y=_mm256_mul_ps(_mm256_mul_ps(_mm256_loadu_ps(f+l*8),g),_mm256_mul_ps(_mm256_loadu_ps(b+B[l]),q));_mm256_storeu_ps(x+B[l],_mm256_add_ps(_mm256_loadu_ps(x+B[l]),y));}return s;}struct Cd{
float q;int v;};AVX int pick(const float*a,const float*b,int m,float g,Cd*o){__m256 x=_mm256_set1_ps(1e30f);
for(int j=0;j<m;j+=8)x=_mm256_min_ps(x,_mm256_add_ps(_mm256_loadu_ps(a+j),_mm256_loadu_ps(b+j)));float t[8];_mm256_storeu_ps(t,x),x=_mm256_set1_ps(min(*min_element(t,t+8)+g,1e29f));int n=0;
for(int j=0;j<m;j+=8){const __m256 y=_mm256_add_ps(_mm256_loadu_ps(a+j),_mm256_loadu_ps(b+j));int k=_mm256_movemask_ps(_mm256_cmp_ps(y,x,_CMP_LT_OQ));if(k)_mm256_storeu_ps(t,y);
for(;k;k&=k-1)o[n++]={t[__builtin_ctz(k)],j+__builtin_ctz(k)};}return n;}AVX void axpyP(float*out,float c,const float*g,const int*B,int nb){const __m256 x=_mm256_set1_ps(c);
forn(l,nb)_mm256_storeu_ps(out+B[l],_mm256_fmadd_ps(x,_mm256_loadu_ps(g+l*8),_mm256_loadu_ps(out+B[l])));}struct Pricer{int k0=0,m=0,ld=0;double t=0,c=0;vf rc;vd rs,re;vi lo,hi;vd O,pin,pi,Ts,Ps;
vd q,x,vis;vi id;float*Ks;vf K,Kb,nu,b,f;double all=0,sec=0,unit=0;vvi row[2],blk[2];bool few=false;int lastA=0;int left=0;bool useA=false,keepP=false;int addSet= -1;vd Am;vf addM,pmg;vi dirtyAg,pos;
void setT(double nt){t=nt,left=0,addSet= -1,K.resize(rc.size());for(size_t i=0;i<K.size();++i)K[i]=rc[i]>1e8?0.f:max(1e-30f,expf((float)(-rc[i]/t)));}void open(int k){k0=k;if(left-- >0)return;
few=false,id.clear();forn(v,N)if(x[v]>0||q[v]>0)id.pb(v);m=sz(id),ld=(m+15)& ~15,addSet= -1,pos.assign(N,-1);forn(i,m)pos[id[i]]=i;Kb.assign((size_t)m*ld+16,0),Ks=Kb.data();while((size_t)Ks&63)++Ks;
forn(i,m)forn(j,m)Ks[(size_t)i*ld+j]=K[(size_t)id[i]*((N+7)& ~7)+id[j]];}bool pass(int rp=1,bool fwd=true){const double t0=elapsed();const size_t sz=(size_t)(N+1)*ld;const int a=few;lastA=a;
nu.resize(sz),b.resize(sz),f.resize(sz);vf c0(ld),c1(ld),c2(ld),none(ld),as(ld),ae(ld),z(ld),out(ld+8),xn(ld),xs(ld),one(ld,1);vd s(N+1);vi l(ld,1<<20),h(ld,-1),act;vector<const float*>rows;forn(i,m){
const int v=id[i];if(x[v]>0)l[i]=lo[v],h[i]=hi[v];c0[i]=(float)((pi[v]-c*pin[v]*Ts[k0])/t),c1[i]=(float)(c*pin[v]/t),c2[i]=(float)(c*O[v]/t);as[i]=(float)(-rs[v]/t),ae[i]=(float)(-re[v]/t);}
auto add=[&](int a,int k,int i){row[a][k].pb(i);if(blk[a][k].empty()||blk[a][k].back()!=(i& ~7))blk[a][k].pb(i& ~7);};if(!a){forn(y,2){row[y].resize(N+1),blk[y].resize(N+1);
for(int k=0;k<=N;++k)row[y][k].clear(),blk[y][k].clear();}forn(i,m)for(int k=max(k0+1,l[i]);k<=min(N,h[i]);++k)add(0,k,i);}auto bad=[&](){return a&&(few=false,pass(rp,fwd));};
const float nit=(float)(-1/t);auto val=[&](int i,int k){return(float)Am[(size_t)id[i]*(N+2)+k]*nit+(k==1?as[i]:k==N?ae[i]:0.f);};if(useA){addM.resize(sz);if(addSet<0){for(int B0=0;B0<m;B0+=8){
int k1=1<<20,k2= -1;fore(i,B0,B0+8&&i<m)k1=min(k1,l[i]),k2=max(k2,h[i]);for(int k=max(k1,k0+1);k<=min(k2,N);++k)forn(y,8)addM[(size_t)k*ld+B0+y]=B0+y<m?val(B0+y,k):0.f;}addSet=0;}else
for(int v:dirtyAg){const int i=pos[v];if(i>=0&&x[v]>0)for(int k=max(k0+1,l[i]);k<=min(N,h[i]);++k)addM[(size_t)k*ld+i]=val(i,k);}dirtyAg.clear();}if(keepP&&fwd)pmg.resize(sz);for(int k=k0+1;k<=N;++k)
nodeRow(useA? &addM[(size_t)k*ld]:k==1?as.data():k==N?ae.data():none.data(),c0.data(),c1.data(),c2.data(),l.data(),h.data(),k,
(float)(Ts[k-1]-Ts[k0]),(float)Ps[k],blk[a][k].data(),(int)blk[a][k].size(),&nu[(size_t)k*ld]);fill(&b[(size_t)N*ld],&b[(size_t)N*ld]+ld,1.f);auto from=[&](int k){act.clear(),rows.clear();
if(k>k0+rp+3||(k>k0&& !a))act=row[a][k];else forn(i,m)if(k==k0?q[id[i]]>0:l[i]<=k&&k<=h[i])act.pb(i);for(int i:act)rows.pb(&Ks[(size_t)i*ld]);};for(int k=N-1;k>=max(1,k0);--k){
float*bk= &b[(size_t)k*ld];const vi &B=blk[a][k+1];const int nb=sz(B);if(!(mulMax(z.data(),bk+ld,&nu[(size_t)(k+1)*ld],B.data(),nb)>0))return bad();from(k);
gemv(rows.data(),sz(rows),z.data(),B.data(),nb,out.data());float mx=0;for(size_t i=0;i<act.size();++i)mx=max(mx,out[i]);if(!(mx>0))return bad();fill(bk,bk+ld,0.f);
for(size_t i=0;i<act.size();++i)bk[act[i]]=out[i]/mx;}if(fwd){if(k0){float mx=0,*fk= &f[(size_t)k0*ld];forn(i,m)mx=max(mx,fk[i]=(float)q[id[i]]/max(b[(size_t)k0*ld+i],1e-30f));forn(i,m)fk[i]/=mx;}
for(int k=k0+1;k<=N;++k){float*fk= &f[(size_t)k*ld];const vi &B=blk[a][k];const int nb=sz(B);const float*u=one.data();if(k>1){from(k-1);for(size_t i=0;i<act.size();++i)out[i]=fk[act[i]-ld];
gemvT(rows.data(),out.data(),sz(rows),B.data(),nb,z.data());forn(y,nb)copy(&z[y*8],&z[y*8]+8,fk+B[y]);u=fk;}if(!(mulMax(z.data(),u,&nu[(size_t)k*ld],B.data(),nb)>0))return bad();
forn(y,nb)copy(&z[y*8],&z[y*8]+8,fk+B[y]);s[k]=addVisits(z.data(),&b[(size_t)k*ld],B.data(),nb,k>k0+4*rp?xs.data():xn.data());if(keepP){float*pr= &pmg[(size_t)k*ld];fill(pr,pr+ld,0.f);
const double sc=1e30/max(s[k],1e-30);forn(l,nb)forn(y,8)pr[B[l]+y]=(float)((double)z[l*8+y]*b[(size_t)k*ld+B[l]+y]*sc);}}if(!a)for(int k=k0+1;k<=N;++k)for(int i:row[0][k])
if(1e30*f[(size_t)k*ld+i]*b[(size_t)k*ld+i]>=s[k]*1e-5*min((double)xs[i],x[id[i]]))add(1,k,i);forn(i,m)vis[id[i]]=xn[i]+xs[i];if(!a)few=true,left=4;}const double dt=elapsed()-t0;
all+=dt,sec=0.95*sec+dt,unit=0.95*unit+(fwd+1)*(N-k0);return true;}double step(vd &d,double eta,double mu){double e=0;forn(v,N)if(x[v]>0){e+=fabs(vis[v]-x[v]);
d[v]=mu*d[v]-eta*t*max(-30.0,min(30.0,log(max(vis[v],1e-30)/x[v])));pi[v]+=d[v];}return e;}};struct X24{uint64_t sb[8];double lo[8],hi[8];};alignas(32)uint64_t q2M[16][4];
alignas(32)double q2O[520],q2P[520];AVX void q2blk(const double*O,const double*P,uint64_t l,uint64_t h,double&sO,double&sP){__m256d a0=_mm256_setzero_pd(),a1=a0,b0=a0,b1=a0;for(int i=0;i<64;i+=8){
a0=_mm256_add_pd(a0,_mm256_and_pd(_mm256_load_pd(O+i),_mm256_load_pd((double*)q2M[l>>i&15])));a1=_mm256_add_pd(a1,_mm256_and_pd(_mm256_load_pd(O+i+4),_mm256_load_pd((double*)q2M[l>>(i+4)&15])));
b0=_mm256_add_pd(b0,_mm256_and_pd(_mm256_load_pd(P+i),_mm256_load_pd((double*)q2M[h>>i&15])));b1=_mm256_add_pd(b1,_mm256_and_pd(_mm256_load_pd(P+i+4),_mm256_load_pd((double*)q2M[h>>(i+4)&15])));}
double t[4],u[4];_mm256_storeu_pd(t,_mm256_add_pd(a0,a1)),_mm256_storeu_pd(u,_mm256_add_pd(b0,b1));sO=(t[0]+t[1])+(t[2]+t[3]),sP=(u[0]+u[1])+(u[2]+u[3]);}vi priced(double G,double w,double tEnd){
[[maybe_unused]]const double t00=elapsed();buildAssign(G);const int n=N+1,NW=(N+63)>>6;Pricer P;vi so(N),eo(N),er(N),le(N),te(N);iota(all(so),0),iota(all(eo),0);sort(all(eo),edfBefore);
forn(i,N)er[eo[i]]=i,le[i]=tl[eo[i]],te[i]=tr[eo[i]];sort(all(so),[&](int a,int b){ll x=O[eo[a]]*pin[eo[b]],y=O[eo[b]]*pin[eo[a]];return x!=y?x<y:a<b;});
P.lo=le,P.hi=te,P.rc.resize((size_t)N*((N+7)& ~7),1e9f),P.rs.resize(N),P.re.resize(N),P.O.resize(N),P.pin.resize(N);
P.pi.assign(N,0),P.Ts.assign(N+1,0),P.Ps.assign(N+1,0),P.q.assign(N,0),P.x.assign(N,1),P.vis.assign(N,0);P.c=1/(asgF*(double)B);forn(i,N){const int u=eo[i];
P.rs[i]=max(0.0,asg.A[(size_t)N*n+u]),P.re[i]=max(0.0,asg.A[(size_t)u*n+N]),P.O[i]=(double)O[u],P.pin[i]=(double)pin[u];forn(j,N)P.rc[(size_t)i*((N+7)& ~7)+j]=(float)max(0.0,asg.A[(size_t)u*n+eo[j]]);
}auto reference=[&](int k){double a=0;vd xo(N+2,0),yo(N+2,0);forn(v,N)a+=P.O[v]*(1-P.x[v]);double pos=k;for(int v:so)for(double r=P.x[v];r>1e-9;){const int j=min(N,(int)floor(pos+1e-9)+1);
const double y=j==N?r:min(r,max(1e-9,j-pos));xo[j]+=y*P.O[v],yo[j]+=y*P.pin[v],pos+=y,r-=y;}P.Ts[k]=a,P.Ps[N]=0;for(int j=k+1;j<=N;++j)P.Ts[j]=P.Ts[j-1]+xo[j];
for(int j=N;j>k;--j)P.Ps[j-1]=P.Ps[j]+yo[j];};reference(0);forn(v,N){double x=1e300;for(int k=le[v];k<=te[v];++k)x=min(x,P.c*(P.pin[v]*P.Ts[k-1]+P.O[v]*P.Ps[k]));P.pi[v]=x;}vi po(N+1),qo(N+1),sq;
vector<pair<int,uint64_t>>pm;vvi rel(N+2),inc(N);auto red=[](int u,int v){return(anc[v]&desc_[u]).any();};struct Arc{int u,v,r0,r1,off;};vector<Arc>arcs;ll sumR=0;forn(i,N){const int v=eo[i];
uint64_t mk[8]={};for(int u:preds[v])if(!red(u,v))mk[er[u]>>6]|=1ULL<<(er[u]&63);forn(a,NW)if(mk[a])pm.pb({a,mk[a]});for(int s:succs[v])if(!red(v,s)){const int w=er[s],r0=max(le[w],1);sq.pb(w);
if(r0<=te[i])inc[i].pb(sz(arcs)),inc[w].pb(sz(arcs)),arcs.pb({i,w,r0,te[i],(int)sumR}),sumR+=te[i]-r0+1;}po[i+1]=sz(pm),qo[i+1]=sz(sq),rel[le[i]].pb(i);}const bool pmOn=2>0;const int S=N+2;
vf mu,dmu,suf;vd Ca,pe;vc xd(N,0),nd;if(pmOn)mu.assign(sumR,0),dmu=suf=mu,Ca.assign((size_t)N*S,0),P.Am=Ca,P.useA=P.keepP=true;[[maybe_unused]]int nPre=0,nMu=0,nR2=0,nR1=0;
[[maybe_unused]]double muT=0;auto rowA=[&](int b,double*A){fill(A,A+S,0.0);for(int j:inc[b]){const Arc&e=arcs[j];if(P.x[e.u]>0&&P.x[e.v]>0)for(int kk=max(e.r0,P.k0+1);kk<=e.r1;++kk){
const double m=mu[e.off+kk-e.r0];if(e.v==b)A[kk]+=m;else A[kk-1]-=m;}}for(int j=N;j>=0;--j)A[j]+=A[j+1];};auto timed=[&](auto f){const double t0=elapsed();f();const double dt=elapsed()-t0;
P.all+=dt,P.sec+=dt,muT+=dt;};auto muStep=[&](){timed([&](){const int k0=P.k0,L=P.ld;nd.assign(N,0);for(const Arc&e:arcs)if(P.x[e.u]>0&&P.x[e.v]>0&&max(e.r0,k0+1)<=e.r1)nd[e.u]=nd[e.v]=1;forn(i,P.m)
if(nd[P.id[i]]){double c=1-P.x[P.id[i]],*C= &Ca[(size_t)P.id[i]*S];C[k0]=c;for(int j=k0+1;j<=N;++j)c+=P.pmg[(size_t)j*L+i],C[j]=c;}const double ce=0.0005*P.t;for(const Arc&e:arcs)
if(P.x[e.u]>0&&P.x[e.v]>0){const double*Cv= &Ca[(size_t)e.v*S],*Cu= &Ca[(size_t)e.u*S];double sa=0;for(int kk=e.r1,b0=e.off-e.r0;kk>=max(e.r0,k0+1);--kk){float&m=mu[b0+kk],&dd=dmu[b0+kk];
const float o=m;dd=(float)(0.5*dd+ce*(Cv[kk]-Cu[kk-1])),m=max(0.f,(float)(m+dd)),dd=m-o;sa+=m,suf[b0+kk]=(float)sa;}}forn(b,N)rowA(b,&P.Am[(size_t)b*S]);P.addSet= -1,++nMu;});};auto drop=[&](){
timed([&](){vi af;forn(a,N)if(!xd[a]&& !(P.x[a]>0)){xd[a]=1;for(int j:inc[a])af.pb(arcs[j].u^arcs[j].v^a);}sort(all(af)),af.erase(unique(all(af)),af.end());for(int b:af)
if(!xd[b])rowA(b,&P.Am[(size_t)b*S]),P.dirtyAg.pb(b);});};auto effP=[&](int k){pe=P.pi;if(pmOn)for(const Arc&e:arcs){const int lo=max(e.r0,k+1);
if(P.x[e.u]>0&&P.x[e.v]>0&&lo<=e.r1)pe[e.u]+=1*(double)suf[e.off+lo-e.r0],pe[e.v]-=1*(double)suf[e.off+lo-e.r0];}};vd d(N,0);[[maybe_unused]]double err=0;int its=60;for(int it=0;;++it){
const double t=2.3*1000*pow(5.0,1-min(1.0,floor(8*it/(0.6*its))/8));if(t!=P.t)P.setT(t),P.open(0);if(!(it%3))P.few=false;if(!P.pass())return{};if(it>=its)break;
if(!it)its=max(10,min(its,(int)(0.25*(tEnd-elapsed())/P.sec)));err=P.step(d,0.1,0.8);if(pmOn){muStep(),++nPre;}}effP(0);mt19937_64 zr(12345);vector<uint64_t>zb(N),zl(N);forn(v,N)zb[v]=zr(),zl[v]=zr();
struct St{uint64_t ue[8],av[8];unsigned char nu[8];int last;uint64_t h;double g,pu;ll ph;};struct Key{double sc;uint64_t h;uint32_t t;int dq;};const bool qOn=3>0||1>0;struct QE{int u,w;};
vector<vector<QE>>oi(N),oo(N),mq(N),rq(N);vll cv(N,0),cl(N,0),sv(N,0);ll svx=0;if(qOn){const int m=P.m,L=P.ld,A=P.lastA;vf M((size_t)m*L,0.f),g(L+8),out(L+8);vector<const float*>rows;vi us;
for(int k=2;k<=N;++k){const vi &B=P.blk[A][k];const int nb=sz(B);const float*fk= &P.f[(size_t)(k-1)*L],*nk= &P.nu[(size_t)k*L],*bk= &P.b[(size_t)k*L];forn(l,nb)
forn(y,8)g[l*8+y]=nk[B[l]+y]*1e15f*bk[B[l]+y];us.clear(),rows.clear();for(int i:P.row[A][k-1])if(fk[i]>0)us.pb(i),rows.pb(&P.Ks[(size_t)i*L]);if(us.empty()|| !nb)continue;
gemv(rows.data(),sz(rows),g.data(),B.data(),nb,out.data());double tot=0;for(size_t i=0;i<us.size();++i)tot+=(double)fk[us[i]]*out[i];if(!(tot>0))continue;
for(size_t i=0;i<us.size();++i)axpyP(&M[(size_t)us[i]*L],(float)(fk[us[i]]/tot),g.data(),B.data(),nb);}vd xi(m,0),xo(m,0);forn(i,m)forn(j,m){float&w=M[(size_t)i*L+j];w*=P.Ks[(size_t)i*L+j];
xo[i]+=w,xi[j]+=w;}vector<pair<float,int>>c;forn(j,m)forn(y,2){const double a=y?1:3,x=y?xo[j]:xi[j];if(!(a>0&&x>0))continue;c.clear();forn(i,m){const float w=y?M[(size_t)j*L+i]:M[(size_t)i*L+j];
if(w>0&&i!=j)c.pb({w,i});}const int p=min(sz(c),8);
partial_sort(c.begin(),c.begin()+p,c.end(),[](const pair<float,int> &a,const pair<float,int> &b){return a.first!=b.first?a.first>b.first:a.second<b.second;});forn(z,p){
const int w=(int)llround(P.t*a*c[z].first/x*256.0);if(w>0)(y?oo:oi)[P.id[j]].pb({P.id[c[z].second],w});}}forn(v,N){for(const QE&e:oi[v])mq[v].pb(e),rq[e.u].pb({v,e.w}),cl[e.u]+=e.w,sv[v]+=e.w;
for(const QE&e:oo[v])mq[v].pb(e),mq[e.u].pb({v,e.w}),cv[e.u]+=e.w,sv[v]+=e.w;}forn(v,N)svx=max(svx,sv[v]);}auto plw=[](const St&s,const QE*x,const QE*e){ll a=0;
for(;x!=e;++x)a+=x->w& -(int)(~s.ue[x->u>>6]>>(x->u&63)&1);return a;};auto aOf=[&](const St&s){return s.last<N?cl[s.last]-plw(s,rq[s.last].data(),rq[s.last].data()+rq[s.last].size()):0LL;};St s0{};
s0.last=N;forn(i,N){s0.ue[i>>6]|=1ULL<<(i&63),++s0.nu[i>>6],s0.g+=pe[i],s0.pu+=P.pin[i];if(po[i]==po[i+1]&&le[i]==1)s0.av[i>>6]|=1ULL<<(i&63);}const bool q2on=1.71>0&&dLog>=2.5;
const double W2=1.71*P.c;vi q2R(N);vd q2g(N),q2n(N);vector<X24>bx,nbx;auto q2G=[&](vd &g){double A=0,Bp=0;forn(v,N)Bp+=P.x[v]*P.pin[v];
for(int v:so)Bp-=P.x[v]*P.pin[v],g[v]=P.pin[v]*A+P.O[v]*Bp,A+=P.x[v]*P.O[v];};auto q2B=[&](const uint64_t*ue,X24&X){X={};forn(v,N)if(ue[v>>6]>>(v&63)&1){const int r=q2R[v];X.sb[r>>6]|=1ULL<<(r&63);
fore(a,(r>>6)+1,8)X.lo[a]+=q2O[r];forn(a,(r>>6))X.hi[a]+=q2P[r];}};auto q2D=[&](const X24&X,int v){const int r=q2R[v],w=r>>6,b=r&63;const uint64_t z=X.sb[w];double sO,sP;
q2blk(q2O+w*64,q2P+w*64,z&((1ULL<<b)-1),z& ~((2ULL<<b)-1),sO,sP);return-(q2P[r]*(X.lo[w]+sO)+q2O[r]*(X.hi[w]+sP));};auto q2SC=[&](const X24&X){double a=0,c=0;forn(w,8)for(uint64_t z=X.sb[w];z;z&=z-1){
const int r=w*64+__builtin_ctzll(z);c+=a*q2P[r],a+=q2O[r];}return c;};if(q2on){forn(i,N)q2R[so[i]]=i;forn(i,520)q2O[i]=i<N?P.O[so[i]]:0,q2P[i]=i<N?P.pin[so[i]]:0;
forn(i,64)q2M[i>>2][i&3]= -(uint64_t)(i>>2>>(i&3)&1);X24 x0;q2G(q2g),q2B(s0.ue,x0);const double sc=q2SC(x0);double sg=0;forn(v,N)sg+=q2g[v];s0.g+=W2*(sc-sg),bx.pb(x0);}const int W0=131072;(void)w;
vector<uint32_t>tree;vector<size_t>lv(N+2,0);tree.reserve(min((size_t)W0*N,(size_t)5000000));int Wb=W0,stamp=0,rp=1,np=2,nRep=0;vector<uint64_t>hk(4*W0+64,0);vi kb,kc,ra(n),rk(n,0);vc ok;
vector<St>beam{s0},nb;beam.reserve(W0),nb.reserve(W0);vector<Key>ks;vector<pair<uint64_t,int>>k2;vector<Cd>act;const vf zero(N+8,0);const int NS=(N+7)& ~7;vf node(NS),avail(NS),gap(n,8000.f);
vd co(N),dv(N),sum(W0+1);vi lc(n),sm(W0+1,0);uint64_t un[8]={},aa[8]={},ia[8];double p0=s0.pu;forn(a,8)aa[a]=s0.av[a],un[a]=ia[a]=s0.ue[a];vector<QE>mc;vi mo(N+1,0);vll mb(N,0);
static const auto pc8=[]{array<unsigned char,256>c{};fore(y,1,256)c[y]=(unsigned char)(c[y>>1]+(y&1));return c;}();const double tb=elapsed();if(tb>tEnd-0.2)return{};
[[maybe_unused]]auto priceTime=[&](int k,int r){double s=0;for(int j=(k/r+1)*r;j<N-2;j+=r)s+=(np+1)*P.sec/P.unit*(N-j);return s;};[[maybe_unused]]double done=0,rT=0,rP=0,lastP=0,tl0=tb,sec0=P.all;
[[maybe_unused]]int wmin=W0,redos=0;double use=1;for(int k=1;k<=N;++k){const double t=elapsed()-P.all+sec0;rT=0.95*rT+t-tl0,rP=0.95*rP+lastP,tl0=t;rp=1,np=2;
if(priceTime(k,rp)>0.4*(tEnd-elapsed()))np=1;while(rp<4&&priceTime(k,rp)>0.6*(tEnd-elapsed()))++rp;const double left=max((1-0.6)*(tEnd-elapsed()),tEnd-elapsed()-priceTime(k,rp));
if(done>=8.0*W0||elapsed()-tb>0.05*(tEnd-tb))Wb=(int)max(128.0,min((double)W0,left*rP/(rT*(N-k+1))));wmin=min(wmin,Wb);if(tree.size()+Wb>5000000){vc al(tree.size(),0);vector<uint32_t>id(tree.size());
fill(al.begin()+lv[k-1],al.end(),1);for(int l=k-1;l>1;--l)for(size_t i=lv[l],e=l<k-1?lv[l+1]:tree.size();i<e;++i)if(al[i])al[lv[l-1]+(tree[i]>>9)]=1;size_t w=0,p=0;fore(l,1,k){
const size_t b=lv[l],e=l<k-1?lv[l+1]:tree.size(),o=w;for(size_t i=b;i<e;++i)if(al[i])id[i]=(uint32_t)(w-o),tree[w++]=(l>1?id[p+(tree[i]>>9)]<<9:0)|(tree[i]&511);p=b,lv[l]=o;}tree.resize(w);}int HB_=4;
while((1<<HB_)<2*Wb)++HB_;const int nP=sz(beam);done+=nP,lastP=nP;p0-=1e-9;const double cT=P.c*P.Ts[k];forn(v,NS)node[v]=0,avail[v]=v<N&&(aa[v>>6]>>(v&63)&1)?0:1e30f;forn(i,P.m){const int v=P.id[i];
const double h=k<N? -P.t*log(max(1e-37f,P.b[(size_t)k*P.ld+i])):P.re[v];co[v]=P.c*P.O[v],node[v]=(float)(h-pe[v]+cT*P.pin[v]+co[v]*(p0-P.pin[v])+(k==1?P.rs[v]:0)),avail[v]+=node[v];}
act.clear(),lv[k]=tree.size();if(qOn){mc.clear();forn(v,N){mb[v]=0;if(un[v>>6]>>(v&63)&1)for(const QE&x:mq[v]){const int w=x.u>>6,b=x.u&63;if(!(un[w]>>b&1))mb[v]+=x.w;else if(!(ia[w]>>b&1))mc.pb(x);}
mo[v+1]=sz(mc);}}const int step=k<N?max(1,nP/64):1;double mg=1.3,cut;const int TOP=24;again:cut=1e300,ks.clear();forn(ph,2){for(int pi=0;pi<nP;pi+=ph?1:step){if(ph&&pi%step==0)continue;
const St&s=beam[pi];int e= -1;forn(a,NW&&e<0)if(s.av[a])e=a*64+__builtin_ctzll(s.av[a]);if(e<0)continue;const int L=s.last;const float*rL=L<N? &P.rc[(size_t)L*NS]:zero.data();const ll AL=qOn?aOf(s):0;
const double base=s.g-cT*s.pu+(double)s.ph*(1/256.0),dlo=(double)(AL-svx)*(1/256.0);const double lim=cut-base-dlo,dp=s.pu-p0;auto add=[&](double q,int v){double sc=base+q+co[v]*dp;
if(q2on)sc+=W2*(q2g[v]+q2D(bx[pi],v));ll dq=0;if(qOn){if(sc+(double)(AL-sv[v])*(1/256.0)>=cut)return;dq=AL+cv[v]-mb[v]-plw(s,mc.data()+mo[v],mc.data()+mo[v+1]),sc+=(double)dq*(1/256.0);}
if(sc<cut)ks.pb({sc,s.h^zb[v]^zl[v],(uint32_t)pi<<9|v,(int)dq});};add(rL[e]+node[e],e);if(te[e]<=k)continue;if(rk[L]!=k){rk[L]=k,ra[L]=sz(act);act.resize(ra[L]+NS+1);Cd*p= &act[ra[L]];int m;
for(float&g=gap[L];;g*=2){m=pick(rL,avail.data(),NS,g,p);if(m>3*TOP)g*=0.8f;if(m>=TOP||g>1e9)break;}auto lt=[](const Cd&a,const Cd&b){return a.q!=b.q?a.q<b.q:a.v<b.v;};
if(m>TOP)nth_element(p,p+TOP,p+m,lt),m=TOP;sort(p,p+m,lt);p[m]={1e30f,-1},act.resize(ra[L]+m+1);}int ts= -1,sp=0,sq=k;auto feas=[&](int v){const int tv=te[v];while(ts<0){if(sp>=N){ts=N;break;}
if(te[sp]>=tv)return true;const int y=sp>>6;if(!(sp&63)&&te[sp]>=sq+s.nu[y]){sq+=s.nu[y],sp+=64;continue;}const unsigned z0=(unsigned)(s.ue[y]>>(sp&63))&255;
if(te[sp]>=sq+pc8[z0]){sq+=pc8[z0],sp+=8;continue;}for(unsigned z=z0;z;z&=z-1,++sq){const int b=te[sp+__builtin_ctz(z)];if(b==sq||b==N){ts=b;break;}}sp+=8;}return tv<=ts;};const Cd*a= &act[ra[L]];
for(int c=0;c<8&&a->q<lim&&a->v>=0;++a){const int v=a->v;if(!(s.av[v>>6]>>(v&63)&1))continue;++c;if(v==e)continue;if(feas(v))add(a->q,v);}}const size_t q=(size_t)(Wb*use*mg*((nP-1)/step+1)/nP);
if(!ph&&step>1&&q<ks.size()){nth_element(ks.begin(),ks.begin()+q,ks.end(),[](const Key&a,const Key&b){return a.sc<b.sc;});cut=nextafter(ks[q].sc,1e300);
ks.erase(remove_if(all(ks),[&](const Key&x){return x.sc>=cut;}),ks.end());}}const int nk=sz(ks),NB=nk/2+1;double ka=1e300,kz= -1e300;for(const Key&x:ks)ka=min(ka,x.sc),kz=max(kz,x.sc);
const double kf=kz>ka?(NB-1)/(kz-ka):0;kb.resize(nk),k2.resize(nk),ok.assign(nk,0),kc.assign(NB+1,0);forn(j,nk)++kc[(kb[j]=max(0,min(NB-1,(int)((ks[j].sc-ka)*kf))))+1];
for(int j=1;j<=NB;++j)kc[j]+=kc[j-1];forn(j,nk)k2[kc[kb[j]]++]={ks[j].h,j};++stamp;int i=0,nn=0;auto slot=[&](int j){return(k2[j].first*0x9E3779B97F4A7C15ULL)>>(64-HB_);};for(;i<nk&&nn<Wb;++i){
if(i+16<nk)__builtin_prefetch(&hk[slot(i+16)]);const uint64_t key=(k2[i].first& ~4095ULL)|stamp;size_t hi=slot(i);while((hk[hi]&4095)==(unsigned)stamp&&hk[hi]!=key)hi=(hi+1)&((1<<HB_)-1);
if(hk[hi]==key)continue;hk[hi]=key,ok[k2[i].second]=1,++nn;}if(nn<Wb&&cut<1e300){++redos,mg*=2;goto again;}nb.clear(),fill(un,un+8,0),fill(aa,aa+8,0),fill(ia,ia+8,~0ULL),fill(all(lc),0),p0=1e300;
forn(j,nk){if(!ok[j])continue;const St&p=beam[ks[j].t>>9];const int v=ks[j].t&511;nb.pb(p);St&t=nb.back();t.ue[v>>6]&= ~(1ULL<<(v&63)),t.av[v>>6]&= ~(1ULL<<(v&63)),--t.nu[v>>6];auto ready=[&](int s){
fore(j,po[s],po[s+1])if(pm[j].second&t.ue[pm[j].first])return;t.av[s>>6]|=1ULL<<(s&63);};fore(j,qo[v],qo[v+1])if(le[sq[j]]<=k)ready(sq[j]);for(int s:rel[k+1])ready(s);
t.ph+=ks[j].dq,t.pu-=P.pin[v],t.h^=zb[v],t.last=v;t.g+=(p.last<N?P.rc[(size_t)p.last*NS+v]:P.rs[v])+P.c*P.O[v]*t.pu-pe[v]+(k==N?P.re[v]:0);if(q2on){const int pj=(int)(ks[j].t>>9),r=q2R[v],w=r>>6;
const double dsc=q2D(bx[pj],v),d=W2*(q2g[v]+dsc);t.g+=d,nbx.pb(bx[pj]);X24&X=nbx.back();X.sb[w]&= ~(1ULL<<(r&63));forn(a,8)X.lo[a]-=a>w?q2O[r]:0,X.hi[a]-=a<w?q2P[r]:0;}tree.pb((ks[j].t>>9)<<9|eo[v]);
forn(a,NW)un[a]|=t.ue[a],aa[a]|=t.av[a],ia[a]&=t.ue[a];++lc[v],p0=min(p0,t.pu);}if(nb.empty())return{};use=max((double)i/(double)nb.size(),use*0.95);swap(beam,nb),swap(bx,nbx),nbx.clear();
if(k%rp||k>=N-2)continue;const int z=sz(beam),st=(z+2047)/2048;const vd old=pe;if(np==1)P.step(d,0.2,0.6);uint64_t cn[12][8]={};int ns=0;for(int j=0;j<z;j+=st,++ns){uint64_t y[8];
copy(beam[j].ue,beam[j].ue+8,y);for(int l=0,go=1;l<12&&go;++l){uint64_t o=0;forn(a,8){const uint64_t c=cn[l][a]&y[a];cn[l][a]^=y[a],y[a]=c,o|=c;}go=o!=0;}}forn(v,N){int c=0;
forn(l,12)c|=(int)(cn[l][v>>6]>>(v&63)&1)<<l;P.q[v]=lc[v]/(double)z,P.x[v]=un[v>>6]>>(v&63)&1?max((double)c,0.5)/ns:0;}reference(k);P.open(k);const bool stp=pmOn&&2>1&&(np>1||1)&&nRep++ %2==0;
if(pmOn)drop();P.keepP=stp;if(!P.pass(rp))return{};if(np>1){P.step(d,0.2,0.6);if(stp)muStep();if(!P.pass(rp,false))return{};}effP(k);if(stp&&np==1)muStep();forn(v,N)dv[v]=pe[v]-old[v];if(q2on){
q2G(q2n);forn(v,N)dv[v]-=W2*(q2n[v]-q2g[v]);swap(q2g,q2n);}float tab[64][256];forn(a,NW*8){tab[a][0]=0;fore(y,1,256){const int v=a*8+__builtin_ctz(y);tab[a][y]=tab[a][y&(y-1)]+(v<N?dv[v]:0);}}
const int G=min(k,2);forn(j,z){St&s=beam[j];double p=0;uint32_t a=j;forn(l,G){const uint32_t y=tree[lv[k-l]+a];p+=dv[er[y&511]],a=y>>9;}if(sm[a]!=k){double u=p;forn(w,NW){const uint64_t y=s.ue[w];
const auto*T=tab+w*8;u+=((T[0][y&255]+T[1][y>>8&255])+(T[2][y>>16&255]+T[3][y>>24&255]))+((T[4][y>>32&255]+T[5][y>>40&255])+(T[6][y>>48&255]+T[7][y>>56]));}sm[a]=k,sum[a]=u;}s.g+=sum[a]-p;}}
ld bestP= -1;vi perm(N),best;forn(i,sz(beam)){for(int j=N,q=i;j>=1;--j){const uint32_t t=tree[lv[j]+q];perm[j-1]=t&511,q=t>>9;}const Eval e=fullEval(perm);
if(e.valid&&e.points>bestP)bestP=e.points,best=perm;}return best;}
#endif
struct Anneal{double stop=4.7;double tm=1;bool restarts=true;ll iters=0;};vi anneal(const vi &start,const Anneal&as){if(N<2||elapsed()>=as.stop)return start;SAState cur;cur.initSA(start);
if(cur.cost>B|| !fullEval(start).valid)return start;checkSA(cur,"start");FastRng R(0x9E3779B97F4A7C15ULL);if(TGT_PCT>0)buildCandidates((double)(QsumM+cur.Gm)*1e-3);setMoveMix();
SRt.resize((size_t)N*N);forn(a,N)forn(b,N)SRt[(size_t)b*N+a]=SRm[(size_t)a*N+b];vd hdf(2*64+2);vi hix(2*64+2);double hbAcc=0;HBF F(QsumM+cur.Gm);long long nextChk=0;vd samp;samp.reserve(4000);
long long calValid=0;forn(t,40000&&sz(samp)<4000){Move m;sampleAny(R,m,cur);ll dC,dG,dE;if(m.isSwap){dC=cur.swapDelta(m.i,m.k);if(cur.cost+dC>B|| !cur.swapValid(m.i,m.k))continue;
cur.swapDeltaGE(m.i,m.k,dG,dE);}else{dC=cur.delta(m.i,m.j,m.k);if(cur.cost+dC>B|| !cur.valid(m.i,m.j,m.k))continue;cur.deltaGE(m.i,m.j,m.k,dG,dE);}++calValid;
double df=fabs(deltaF(QsumM+cur.Gm,dG,dE,dC));if(df>0&&df<1e3)samp.pb(df);}if(calValid==0)return start;double T0=1e-3;if(!samp.empty()){nth_element(samp.begin(),samp.begin()+samp.size()/2,samp.end());
T0=samp[samp.size()/2]*1.0;}T0*=as.tm;const double T_END=T0*3e-2;checkSA(cur,"calibration");double curF=fOf(cur.Gm,cur.Em,cur.cost);double bestF=curF;[[maybe_unused]]const double startF=curF;
vi best=cur.perm;const double tStart=elapsed();const double saStop=as.stop-0.03;[[maybe_unused]]const double span=max(1e-9,saStop-tStart);double T=T0,Tend=T_END;bool sw=false;double consF= -1e18;
if(!consOrd.empty()){SAState c;c.initSA(consOrd);consF=fOf(c.Gm,c.Em,c.cost);}long long iters=0,accepted=0,improvedBest=0,budgetRej=0,validRej=0;const long long RESYNC=1<<20;
long long nextResync=RESYNC;double frac=0,runStart=0,runBestF=curF,lastImp=0,Trun0=T0;[[maybe_unused]]int restarts=0;auto accept=[&](){++accepted;curF=fOf(cur.Gm,cur.Em,cur.cost);
if(curF>runBestF)runBestF=curF,lastImp=frac;if(curF>bestF){bestF=curF;best=cur.perm;++improvedBest;}if(accepted>=nextResync){nextResync+=RESYNC;cur.cost=costOf(cur.perm);cur.recomputeGE();
curF=fOf(cur.Gm,cur.Em,cur.cost);}};while(true){if(iters>=nextChk){nextChk=iters+256;double now=elapsed();if(now>=saStop)break;frac=(now-tStart)/span;if(!sw&&frac>=0.8&&consF>bestF){
cur.initSA(consOrd),sw=true;checkSA(cur,"switch");curF=bestF=runBestF=consF,best=cur.perm,++improvedBest;runStart=lastImp=frac,Trun0=T0*0.1,Tend=T_END*0.1;}
if(!sw&&as.restarts&&0.25>0&&frac-lastImp>0.25&&1-frac>0.2){if(1==0)cur.initSA(start);else cur.initSA(best),randomWalk(cur,R,200);checkSA(cur,"restart");curF=fOf(cur.Gm,cur.Em,cur.cost);
if(curF>bestF)bestF=curF,best=cur.perm,++improvedBest;runBestF=curF,runStart=lastImp=frac,Trun0=T0*1.0;++restarts;}T=Trun0*pow(Tend/Trun0,(frac-runStart)/(1-runStart));}++iters;Move m;
sampleAny(R,m,cur);if(m.hb){if(F.qg!=QsumM+cur.Gm)F=HBF(QsumM+cur.Gm);int c=0,n=0;if(m.hb&1)n+=sweepR<false>(cur,m.xi,m.xe,F,hdf.data(),hix.data(),c);
if(m.hb&2)n+=sweepL<false>(cur,m.xi-1,m.xe,F,hdf.data(),hix.data(),c);hbAcc+=2.25+n*0.25-1;const long long add=(long long)hbAcc;iters+=add,hbAcc-=(double)add;double mx=0;forn(t,c)mx=max(mx,hdf[t]);
const double iS=ExpTable::SCALE/T;auto wt=[&](double z){const double v=min(z*iS,(double)ExpTable::SZ);const int q=(int)v;return EXPT.t[q]+(v-q)*(EXPT.t[q+1]-EXPT.t[q]);};double tot=wt(mx);
forn(t,c)tot+=hdf[t]=wt(mx-hdf[t]);double u=(double)m.ru*0x1p-32*tot;int pick=0;for(;pick<c;++pick)if((u-=hdf[pick])<0)break;if(pick==c){continue;}const int v=hix[pick];
const int i=v>m.xe?m.xi:v,j=v>m.xe?m.xe:m.xi-1,k=v>m.xe?v:m.xe;const ll dC=cur.delta(i,j,k);ll dG,dE;cur.deltaGE(i,j,k,dG,dE);cur.apply(i,j,k,dC);cur.Gm+=dG,cur.Em+=dE;accept();continue;}
const ll dC=m.isSwap?cur.swapDelta(m.i,m.k):cur.delta(m.i,m.j,m.k);if(cur.cost+dC>B){++budgetRej;continue;}ll dG,dE;if(m.isSwap)cur.swapDeltaGE(m.i,m.k,dG,dE);else cur.deltaGE(m.i,m.j,m.k,dG,dE);
double df=deltaF(QsumM+cur.Gm,dG,dE,dC);if(df<0){if(df< -30*T)continue;if((double)m.ru*0x1p-32>=fastExpNeg(-df/T))continue;}if(m.isSwap? !cur.swapValid(m.i,m.k): !cur.valid(m.i,m.j,m.k)){++validRej;
continue;}if(m.isSwap)cur.applySwap(m.i,m.k,dC);else cur.apply(m.i,m.j,m.k,dC);cur.Gm+=dG,cur.Em+=dE;accept();}checkSA(cur,"end");if(N>=3&&candK>0){if(0){SAState b;b.initSA(best);
buildCandidates((double)(QsumM+b.Gm)*1e-3);}best=polishOrder(best,as.stop);}return best;}int main(int argc,char**argv){readInput();if(argc>=2){ifstream f(argv[1]);vi perm;ll x;
while(f>>x)perm.pb((int)x-1);printEval(fullEval(perm),cerr);return 0;}vi init=buildInitial(),out=init;Eval eInit=fullEval(init),eOut=eInit;auto take=[&](const vi &p,[[maybe_unused]]const char*name){
Eval e=fullEval(p);const bool better=e.valid&&(!eOut.valid||e.points>eOut.points);if(better)out=p,eOut=e;return e;};Anneal full;auto polished=[&](const vi &p,double stop){if(p.empty())return p;
if(!candK)buildCandidates((double)(QsumM+fullEval(p).Gm)*1e-3);return polishOrder(p,stop);};bool con=M>0;forn(v,N)con|=lo[v]!=1||hi[v]!=N;if(N>=3&&con&&tightOk&&elapsed()<TIME_LIMIT/2){
setSmithKeys(0);Beam bs;auto build=[&](double w,double t){bs.w=w,bs.tEnd=t;vi p=construct(bs);const Eval e=fullEval(p);if(e.valid&&(consOrd.empty()||e.points>fullEval(consOrd).points))consOrd=p;};
build(1?1024:4096,elapsed()+(1?0.25:0.6));if(1&&consOrd.empty())build(4096,elapsed()+0.6);if(1&&eInit.valid&& !consOrd.empty()){const Eval eC=take(polished(consOrd,elapsed()+0.03),"narrow beam");
Anneal sh;sh.stop=elapsed()+0.3,sh.restarts=false;vi keep;swap(keep,consOrd);const Eval eS=take(anneal(init,sh),"short SA");swap(keep,consOrd);
const double lead=(double)(logl(eC.points)-logl(eS.points));if(lead>((double)eS.cost>0.6*(double)B?0.005:(-0.07))){bs.wmax=max(bs.wmax,65536.0);bool ok=false;
#if PRICE
if(__builtin_cpu_supports("avx2")&&__builtin_cpu_supports("fma")){const Assign a=asg;const double g=asgF;vi p=priced((double)eOut.Gm/1000.0,1024,TIME_LIMIT-0.3);const Eval e=fullEval(p);
if(e.valid&&e.points>fullEval(consOrd).points)consOrd=p,ok=true;asg=a,asgF=g;}
#endif
if(!ok)build(32768,TIME_LIMIT-0.3);full.tm=0.03,full.restarts=false,init=fullEval(consOrd).points>eOut.points?consOrd:out;}}if(!consOrd.empty())full.stop-=0.03;}
if(fullEval(init).valid)take(anneal(init,full),"SA");if(!consOrd.empty())take(polished(consOrd,TIME_LIMIT),"construction");printOrder(out);}
