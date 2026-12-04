#include "../Source/RiserEngine.h"
#include <cstdio>
#include <chrono>
#include <random>
using namespace ressac;
static double rms(const std::vector<float>& v, size_t a, size_t b){ double s=0; for(size_t i=a;i<b;++i) s+=v[i]*v[i]; return std::sqrt(s/(b-a)); }
static double hfRatio(const Stereo& s, double sr){ detail::Biquad h; h.set(true,6000,sr); double hs=0, fs=0; for(size_t i=0;i<s.size();++i){ float y=h.process(s.l[i]); hs+=y*y; fs+=s.l[i]*s.l[i]; } return hs/fs; }
int main(){
  double sr=48000; Stereo src; src.resize((size_t)(2*sr)); std::mt19937 g(1); std::normal_distribution<float> nd;
  // 0-0.25 s : sifflante "sss" (bruit filtré aigu), puis voyelle harmonique
  detail::Biquad hp; hp.set(true,6500,sr);
  for(size_t i=0;i<src.size();++i){ double t=i/sr; float x=0;
    if(t<0.25) x=0.5f*hp.process(nd(g));
    else for(int h=1;h<8;++h) x+= (float)(0.25/h*std::sin(2*M_PI*220*h*t))*(float)std::exp(-(t-0.25)*1.5);
    src.l[i]=x; src.r[i]=x; }
  int fails=0;
  for(int mode=0; mode<4; ++mode){
    Params p; p.sampleRate=sr; p.riserSeconds=2; p.sourceSeconds=1;
    if(mode==1){ p.fxSweep=p.fxShimmer=p.fxPulse=p.fxPitch=p.fxDrive=true; }
    if(mode==2){ p.tailSeconds=0.3f; p.width=1.8f; p.curve=1; }
    if(mode==3){ p.riserSeconds=8; p.size=1; p.damping=1; }
    auto t0=std::chrono::steady_clock::now(); Stereo o=render(src,p);
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();
    size_t nR=(size_t)(p.riserSeconds*sr), exp=nR+(size_t)(p.tailSeconds*sr);
    bool finite=true; float pk=0; size_t pkAt=0; for(size_t i=0;i<o.size();++i){ if(!std::isfinite(o.l[i])||!std::isfinite(o.r[i])) finite=false; float a=std::max(std::abs(o.l[i]),std::abs(o.r[i])); if(a>pk){pk=a;pkAt=i;} }
    printf("mode %d: len=%zu (attendu %zu) finite=%d peak=%.3f @%.2fs  %.0f ms\n  env:",mode,o.size(),exp,finite,pk,pkAt/sr,ms);
    double prev=0; int rises=0; for(int k=0;k<8;++k){ double r=rms(o.l,k*nR/8,(k+1)*nR/8); printf(" %.1f",20*std::log10(r+1e-12)); if(r>prev) ++rises; prev=r; } printf(" dB (%d/8 en hausse)\n",rises);
    double corr=0,ll=0,rr=0; for(size_t i=0;i<o.size();++i){corr+=o.l[i]*o.r[i]; ll+=o.l[i]*o.l[i]; rr+=o.r[i]*o.r[i];} printf("  corr L/R=%.2f  dernier=%.4f premier=%.5f\n",corr/std::sqrt(ll*rr),o.l.back(),o.l[0]);
    if(o.size()!=exp||!finite||std::abs(pk-0.891f)>0.01||rises<(mode==1?6:8)||pkAt<nR*0.7) { ++fails; printf("  ECHEC\n"); }
  }
  // dé-esseur : la part d'aigus du résultat doit baisser nettement
  Params a; a.sampleRate=sr; a.sourceSeconds=0.4f; a.deEss=0; a.highCutHz=20000; Params b=a; b.deEss=1;
  double r0=hfRatio(render(src,a),sr), r1=hfRatio(render(src,b),sr);
  printf("de-esseur: part d'aigus %.3f -> %.3f (%.1f dB)\n",r0,r1,10*std::log10(r1/r0)); if(r1>r0*0.5){++fails; printf("  ECHEC\n");}
  // voyelle seule : le dé-esseur ne doit presque rien changer
  Stereo vow; vow.l.assign(src.l.begin()+(long)(0.3*sr),src.l.end()); vow.r=vow.l;
  Stereo va=render(vow,a), vb=render(vow,b); double d=0,e=0; for(size_t i=0;i<va.size();++i){ d+=(va.l[i]-vb.l[i])*(va.l[i]-vb.l[i]); e+=va.l[i]*va.l[i]; }
  printf("voyelle: ecart avec/sans de-esseur %.1f dB\n",10*std::log10(d/e+1e-12)); if(d/e>0.02){++fails; printf("  ECHEC\n");}
  // profondeur de pulsation : à 0 la montée reste lisse, à 1 elle est hachée (mesure : variation d'enveloppe sur 10 ms)
  auto chop=[&](float depth,float hz){ Params q; q.sampleRate=sr; q.riserSeconds=2; q.fxPulse=true; q.pulseDepth=depth; q.pulseHz=hz; q.curve=0; Stereo o=render(src,q);
    size_t w=(size_t)(0.010*sr), n=o.size()/2; double acc=0; int cnt=0, prevOk=0; double prev=0;
    for(size_t i=n/2;i+w<o.size()-w;i+=w){ double r=rms(o.l,i,i+w); if(prevOk&&r>1e-9&&prev>1e-9){ acc+=std::abs(std::log(r/prev)); ++cnt; } prev=r; prevOk=1; }
    return acc/std::max(1,cnt); };
  double c0=chop(0.0f,16), c5=chop(0.5f,16), c1=chop(1.0f,16), c32=chop(1.0f,32);
  printf("pulsation : variation d'enveloppe profondeur 0=%.3f  0.5=%.3f  1=%.3f  (1/32 : %.3f)\n",c0,c5,c1,c32);
  if(!(c0<c5 && c5<c1 && c1>5*c0 && c32>c1*0.8)){++fails; printf("  ECHEC\n");}
  printf(fails? "ECHECS: %d\n":"TOUT OK\n",fails); return fails; }
