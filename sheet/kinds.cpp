// kinds IN OUT sorts words into 256 kinds by the company they keep, then joins the most alike two by two into a tree.
#include <bits/stdc++.h>
using namespace std; typedef uint32_t u;
static double L[1<<21]; inline double xl(double x){int i=(int)x; return i<2?0:L[i];}
int main(int c,char**v){ for(int i=1;i<(1<<21);i++)L[i]=i*log2(i); if(c!=3)return 1; int K=256; FILE*f=fopen(v[1],"rb"); if(!f)return 1; u V,N; fread(&V,4,1,f);fread(&N,4,1,f); vector<u> s(N); fread(&s[0],4,N,f); for(u&x:s)x>>=2;
 vector<int> cnt(V); for(u a:s)cnt[a]++;
 vector<vector<pair<int,int>>> nx(V),pv(V); {vector<uint64_t> b; for(u i=1;i<N;i++)b.push_back((uint64_t)s[i-1]<<32|s[i]); sort(b.begin(),b.end()); for(size_t i=0;i<b.size();){size_t j=i;while(j<b.size()&&b[j]==b[i])j++; u p=b[i]>>32,q=b[i]; nx[p].push_back({q,j-i});pv[q].push_back({p,j-i}); i=j;}}
 vector<int> cl(V); for(u i=0;i<V;i++)cl[i]=i<(u)K?i:i%K;
 vector<int> M(K*K),R(K); for(u i=1;i<N;i++)M[cl[s[i-1]]*K+cl[s[i]]]++; for(u i=0;i<V;i++)R[cl[i]]+=cnt[i];
 for(int it=0;it<14;it++){int mv=0; vector<int> rn(K),rp(K); for(u w=0;w<V;w++){int a=cl[w],self=0,cw=cnt[w]; fill(rn.begin(),rn.end(),0);fill(rp.begin(),rp.end(),0);
  for(auto&q:nx[w])if(q.first==(int)w)self=q.second;else rn[cl[q.first]]+=q.second; for(auto&q:pv[w])if(q.first!=(int)w)rp[cl[q.first]]+=q.second;
  vector<int> tn,tp; for(int k=0;k<K;k++){if(rn[k])tn.push_back(k);if(rp[k])tp.push_back(k);}
  for(int k:tn)M[a*K+k]-=rn[k]; for(int k:tp)M[k*K+a]-=rp[k]; M[a*K+a]-=self; R[a]-=cw; int best=a;double bs=-1e300;
  for(int b=0;b<K;b++){double d=-2*(xl(R[b]+cw)-xl(R[b])); for(int k:tn)if(k!=b)d+=xl(M[b*K+k]+rn[k])-xl(M[b*K+k]); for(int k:tp)if(k!=b)d+=xl(M[k*K+b]+rp[k])-xl(M[k*K+b]); d+=xl(M[b*K+b]+rn[b]+rp[b]+self)-xl(M[b*K+b]); if(d>bs+1e-9){bs=d;best=b;}}
  for(int k:tn)M[best*K+k]+=rn[k]; for(int k:tp)M[k*K+best]+=rp[k]; M[best*K+best]+=self; R[best]+=cw; cl[w]=best; mv+=best!=a;} if(!mv)break; }
 // tree by greedy merging
 vector<vector<double>> P(K,vector<double>(K)); for(int i=0;i<K*K;i++)P[i/K][i%K]=M[i]; vector<double> r(R.begin(),R.end()); vector<int> live(K); iota(live.begin(),live.end(),0); vector<array<int,2>> kid(2*K,{-1,-1}); vector<int> name(K); iota(name.begin(),name.end(),0); int nn=K;
 auto loss=[&](int a,int b){double d=0; for(int k:live){ if(k==a||k==b)continue; d+=xl(P[a][k])+xl(P[b][k])-xl(P[a][k]+P[b][k])+xl(P[k][a])+xl(P[k][b])-xl(P[k][a]+P[k][b]);} d+=xl(P[a][a])+xl(P[a][b])+xl(P[b][a])+xl(P[b][b])-xl(P[a][a]+P[a][b]+P[b][a]+P[b][b]); d+=2*(xl(r[a]+r[b])-xl(r[a])-xl(r[b])); return d;};
 while(live.size()>1){double bs=1e300;int A=0,B=0; for(size_t i=0;i<live.size();i++)for(size_t j=i+1;j<live.size();j++){double d=loss(live[i],live[j]); if(d<bs){bs=d;A=live[i];B=live[j];}} 
  kid[nn]={name[A],name[B]}; name[A]=nn++; for(int k:live)if(k!=A&&k!=B){P[A][k]+=P[B][k];P[k][A]+=P[k][B];} P[A][A]+=P[A][B]+P[B][A]+P[B][B]; r[A]+=r[B]; live.erase(find(live.begin(),live.end(),B)); }
 vector<string> code(2*K); for(int i=nn-1;i>=K;i--){code[kid[i][0]]=code[i]+"0";code[kid[i][1]]=code[i]+"1";} double av=0; for(int i=0;i<K;i++)av+=code[i].size()*(double)R[i]; 
 f=fopen(v[2],"w"); fprintf(f,"%d\n",K); for(int i=0;i<K;i++)fprintf(f,"%s\n",code[i].c_str()); for(u i=0;i<V;i++)fprintf(f,"%d\n",cl[i]); fclose(f); double mi=0; for(int x:M)mi+=xl(x); for(int x:R)mi-=2*xl(x); printf("K%d avg depth %.2f  mi %.0f\n",K,av/N,mi/8);
}
