// SPDX-License-Identifier: GPL-2.0-or-later
// Shimmizita Fast, adapted 2026 from the Guitarix Gxshimmizita Faust DSP.
// Original Guitarix LV2: Copyright (C) 2012 Hermann Meyer, Andreas Degert,
// Pete Shorthose, Steve Poskitt. See upstream/ for the Faust equations,
// generated code, original authors and license notices.
#include <lv2.h>
#include <algorithm>
#ifdef __aarch64__
#include <arm_neon.h>
#endif
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

namespace {
// Double-precision delay lines and feedback matrix.
using Sample=double;
constexpr const char* uri="urn:plugarikehitys:shimmizita-fast";
constexpr unsigned chunk=128;
constexpr double pi=3.141592653589793;
constexpr double sqrtEighth=0.35355339059327373;
enum Port { Out, In, OutR, InR, Source, Depth, Mix, Env, Low, High,
            Mode, PitchMix, Shift, Speed, DecayLow, DecayHigh, Ports };
constexpr float initial[Ports]={0,0,0,0, .5f,0,.5f,1,200,6000,0,.5f,0,.1f,3,2};
constexpr float minimum[Ports]={0,0,0,0, 0,0,0,.1f,50,1500,-3,0,-6,.1f,1,1};
constexpr float maximum[Ports]={0,0,0,0, 1,1,1,3,1000,23520,3,1,6,10,8,8};

// Same indexing and phase as the original Faust oscillator. Never initialize
// shared data or allocate memory in the audio callback.
struct Tables {
    double sine[65536], powers[257];
    Tables(){
        for(int i=0;i<65536;i++)sine[i]=std::sin((2*pi/65536)*i);
        for(int i=0;i<=256;i++)powers[i]=std::exp2((i-128)/32.);
    }
};
const Tables tables;

// 2^x, split at the nearest 1/32 octave. |r| <= ln(2)/64.
// Taylor remainder <= exp(|r|)*|r|^7/7! < 4e-18 before FP rounding.
inline double ratio(double x) {
#ifdef USE_LIBM
    return std::exp2(std::min(1000.,x));
#else
    if(__builtin_expect(!(std::abs(x)<=4),0))return std::exp2(std::min(1000.,x));
    const double k=std::nearbyint(32*x);
    const double r=(x-k/32)*0.69314718055994530942;
    const double a=r*r;
    const double e=1+a*(.5+a*(1./24+a*(1./720)));
    const double o=1+a*(1./6+a*(1./120));
    return tables.powers[128+int(k)]*(e+r*o);
#endif
}
inline void ratios(double* buf,unsigned n) {
    unsigned i=0;
#if defined(__aarch64__) && !defined(USE_LIBM)
    for(;i+1<n;i+=2){
        const auto x=vld1q_f64(buf+i);
        if(__builtin_expect(!(vmaxvq_f64(vabsq_f64(x))<=4.),0)){
            buf[i]=ratio(buf[i]);buf[i+1]=ratio(buf[i+1]);continue;
        }
        const auto k=vrndnq_f64(x*32.);
        const auto idx=vcvtq_s64_f64(k);
        const auto r=(x-k*(1./32))*.69314718055994530942;
        const auto a=r*r;
        const auto e=1.+a*(.5+a*(1./24+a*(1./720)));
        const auto o=1.+a*(1./6+a*(1./120));
        const float64x2_t t={tables.powers[128+idx[0]],tables.powers[128+idx[1]]};
        vst1q_f64(buf+i,t*(e+r*o));
    }
#endif
    for(;i<n;i++)buf[i]=ratio(buf[i]);
}
inline double advance(double d,double factor) {
    // Match the generated order and the sign convention of fmod.
    const double q=(2049.+d)-factor;
    return q-2048*std::trunc(q*(1./2048));
}

struct Lane {
    // Delay sizes in the 48 kHz design, with the original wrap masks for
    // other rates. Position points to the oldest sample (read before write).
    std::vector<Sample> ap,fb;
    unsigned apPos=0,fbPos=0;
    double t60=0, shelf=0,lp=0,gain=0,exponent=0,constantRatio=1;
    double x1=0,x2=0,low=0,mid=0,env=0,phase=0;
    // Keep the original signed-phase wrapping behaviour even on very large
    // excursions. Separate history for every voice, including at zero shift.
    Sample pitch[65536];
    void init(double sr,unsigned i){
        constexpr double total[]={.153129,.210389,.127837,.256891,.174713,.192303,.125,.219991};
        constexpr double comb[]={.020346,.024421,.031604,.027333,.022904,.029291,.013458,.019123};
        constexpr unsigned apMask[]={1023,2047,2047,2047,2047,2047,1023,1023};
        constexpr unsigned fbMask[]={8191,16383,8191,16383,8191,8191,8191,16383};
        const unsigned n=unsigned(.5+sr*total[i]),m=unsigned(.5+sr*comb[i]);
        ap.resize(1+((m-1)&apMask[i]));
        fb.resize((n-m)&fbMask[i]);
        t60=(-6.907755278982138*n)/sr;
    }
    void clear(){
        apPos=fbPos=0;
        x1=x2=low=mid=env=phase=0;
        std::fill(ap.begin(),ap.end(),0.);
        std::fill(fb.begin(),fb.end(),0.);
        std::fill_n(pitch,65536,0.);
    }
    inline double shifted(unsigned pos,double d) const {
        const int i=int(d);
        const double frac=d-i;
        const unsigned a=pos-i;
        const double first=pitch[a&65535]*(1-frac)+pitch[(a-1)&65535]*frac;
        if(d>=1024.)return first;
        const double w=d/1024.;
        // In the usual range the two interpolation points are 2048 apart.
        // On an extreme transient fmod can also return a negative value.
        const int j=d>=0?2048+i:int(d+2048.);
        const unsigned b=pos-j;
        const double g=d>=0?frac:d+2048.-j;
        const double second=pitch[b&65535]*(1-g)+pitch[(b-1)&65535]*g;
        return first*w+second*(1-w);
    }
};
struct Engine {
    float *port[Ports]={};
    float prev[Ports]={};
    double sr,alpha,beta,release,follow,step,lfoGain,depth,blend,dry,wet;
    double osc=0;
    unsigned pos=0,limit=chunk;
    Lane lane[8];
    Sample bus[8][chunk]; double mod[chunk];
    explicit Engine(double rate):sr(rate){
        for(unsigned j=0;j<8;j++){
            lane[j].init(rate,j);
            limit=std::min({limit,unsigned(lane[j].ap.size()),unsigned(lane[j].fb.size())});
        }
    }
    void reset(){
        for(auto& l:lane)l.clear();
        osc=0;pos=0;
    }
    void controls(){
        bool dirty=false;
        for(int k=Source;k<Ports;k++){
            float v=port[k]?*port[k]:initial[k];
            v=std::isfinite(v)?std::min(maximum[k],std::max(minimum[k],v)):initial[k];
            if(prev[k]!=v){dirty=true;prev[k]=v;}
        }
        if(!dirty)return;
        const double cot=1./std::tan(pi/sr*prev[Low]);
        alpha=(cot-1)/(1+cot);
        beta=1./(1+cot);
        const double c=std::cos(2*pi/sr*prev[High]);
        release=std::exp(-(1./sr/prev[Env]));
        follow=6*(1.-prev[Source]);
        step=1./sr*prev[Speed];
        lfoGain=.5*prev[Source];
        depth=prev[Depth];
        blend=prev[PitchMix];
        wet=prev[Mix]; dry=1-wet;
        const double mode=prev[Mode];
        constexpr double positive[]={.5,1./3,.5,.25,.5,.125,.5,1./3};
        constexpr double negative[]={.2,-.5,1./3,-.5,1./6,-1./3,1./3,.5};
        for(int j=0;j<8;j++){
            Lane &l=lane[j];
            const double g=std::exp(l.t60/prev[DecayHigh]),s=g*g;
            const double a=1.-c*s,b=1.-s,m=a/b;
            const double r=std::sqrt(std::max(0.,a*a/(b*b)-1.));
            l.shelf=std::exp(l.t60/prev[DecayLow])/g-1;
            l.lp=m-r;
            l.gain=g*((1.+r)-m);
            l.exponent=(1./12)*(prev[Shift]*(1.+mode*(mode<0?negative[j]:positive[j])));
            l.constantRatio=std::exp2(.5*l.exponent);
        }
    }
    // Both delays exceed the tile length. This breaks the sample-at-a-time
    // dependency without introducing latency. Feedback gets written later.
    static void allpass(Lane& l,Sample sign,const float* input,Sample *out,unsigned n){
        unsigned ap=l.apPos,fb=l.fbPos;
        for(unsigned i=0;i<n;){
            const unsigned run=std::min({n-i,unsigned(l.ap.size())-ap,unsigned(l.fb.size())-fb});
            Sample* __restrict aa=l.ap.data()+ap;
            const Sample* __restrict rr=l.fb.data()+fb;
            Sample* __restrict y=out+i;
            const float* x=input+i;
            for(unsigned k=0;k<run;k++){
                const Sample delayed=aa[k];
                const Sample v=(x[k]+rr[k])-sign*delayed;
                aa[k]=v;
                y[k]=delayed+sign*v;
            }
            ap+=run;fb+=run;i+=run;
            if(ap==l.ap.size())ap=0;
            if(fb==l.fb.size())fb=0;
        }
        l.apPos=ap;
    }
    void matrix(const float* in,const float* inR,float* out,float* outR,unsigned n) {
        for(unsigned k=0;k<n;k++){
            // Eight-point Walsh-Hadamard transform in natural line order.
            const Sample a=bus[0][k]+bus[1][k], b=bus[0][k]-bus[1][k];
            const Sample c=bus[2][k]+bus[3][k], d=bus[2][k]-bus[3][k];
            const Sample e=bus[4][k]+bus[5][k], f=bus[4][k]-bus[5][k];
            const Sample g=bus[6][k]+bus[7][k], h=bus[6][k]-bus[7][k];
            const Sample u=a+c,v=b+d,w=a-c,x=b-d;
            const Sample r=e+g,s=f+h,t=e-g,z=f-h;
            bus[0][k]=u+r;bus[1][k]=v+s;bus[2][k]=w+t;bus[3][k]=x+z;
            bus[4][k]=u-r;bus[5][k]=v-s;bus[6][k]=w-t;bus[7][k]=x-z;
            const Sample left=in[k],right=inR[k];
            out[k]=float(dry*left+wet*(((bus[0][k]+bus[2][k])+bus[4][k])+bus[6][k]));
            outR[k]=float(dry*right+wet*(((bus[1][k]+bus[3][k])+bus[5][k])+bus[7][k]));
        }
    }
    enum Path { Centre, Constant, LFO, Full };
    template<Path path>
    void feedback(Lane& l,const Sample *x,unsigned n){
        double x1=l.x1,x2=l.x2,lo=l.low,m=l.mid,env=l.env,d=l.phase;
        unsigned fb=l.fbPos;
        const unsigned capacity=l.fb.size();
        Sample* __restrict dst=l.fb.data();
        const double a=alpha,b=beta,p=l.lp,g=l.gain,h=l.shelf;
        const double rel=release,att=1-release,mix=blend,normal=1-blend;
        double held[chunk],factors[chunk];
        for(unsigned k=0;k<n;k++){
            lo=a*lo+b*(x1+x2);
            m=p*m+g*(x1+h*lo);
            x2=x1;x1=x[k];
            const double y=1e-20+sqrtEighth*m;
            const double amp=std::abs(y);
            env=rel*std::max(amp,env)+att*amp;
            if(path==Centre){
                // Centre means phase zero, not just shift zero. Preserve
                // the second tap and all history across control changes.
                const unsigned i=pos+k;
                l.pitch[i&65535]=y;
                dst[fb]=normal*y+mix*l.pitch[(i-2048)&65535];
                if(++fb==capacity)fb=0;
            }else held[k]=y;
            if(path==Full||path==LFO)
                factors[k]=l.exponent*(.5+depth*(mod[k]+(path==Full?follow*env:0.)));
        }
        if(path==Full||path==LFO)
            ratios(factors,n);
        if(path!=Centre) for(unsigned k=0;k<n;k++){
            const unsigned i=pos+k;
            const double y=held[k];
            l.pitch[i&65535]=y;
            d=advance(d,path==Constant?l.constantRatio:factors[k]);
            const double tap=l.shifted(i,d);
            dst[fb]=normal*y+mix*tap;
            if(++fb==capacity)fb=0;
        }
        l.x1=x1;l.x2=x2;l.low=lo;l.mid=m;l.env=env;l.phase=d;l.fbPos=fb;
    }
    void process(unsigned frames){
        controls();
        for(unsigned at=0;at<frames;){
            const unsigned n=std::min(limit,frames-at);
            const float *left=port[In]+at,*right=port[InR]+at;
            for(int j=0;j<8;j++)allpass(lane[j],(j&1)?-.6:.6,(j&1)?right:left,bus[j],n);
            matrix(left,right,port[Out]+at,port[OutR]+at,n);
            const bool fixed=prev[Shift]==0||depth==0;
            double ph=osc;
            for(unsigned k=0;k<n;k++){
                ph+=step; if(ph>=1)ph-=1;
                if(!fixed)mod[k]=lfoGain*tables.sine[unsigned(65536*ph)&65535];
            }
            osc=ph;
            for(int j=0;j<8;j++){
                Lane& l=lane[j];
                if(l.exponent==0 && l.phase==0) feedback<Centre>(l,bus[j],n);
                else if(fixed) feedback<Constant>(l,bus[j],n);
                else if(follow==0) feedback<LFO>(l,bus[j],n);
                else feedback<Full>(l,bus[j],n);
            }
            pos+=n;at+=n;
        }
    }
};
const LV2_Descriptor desc={
    uri,
    [](const LV2_Descriptor*,double sr,const char*,const LV2_Feature*const*)->LV2_Handle{
        if(!(sr>=8000 && sr<=192000))return nullptr;
        try{
            Engine *e=new Engine(sr);
            if(!e->limit){delete e;return nullptr;}
            e->reset();
            return e;
        }catch(...){return nullptr;}
    },
    [](LV2_Handle h,uint32_t k,void* v){if(k<Ports)static_cast<Engine*>(h)->port[k]=static_cast<float*>(v);},
    [](LV2_Handle h){static_cast<Engine*>(h)->reset();},
    [](LV2_Handle h,uint32_t n){static_cast<Engine*>(h)->process(n);},
    nullptr,[](LV2_Handle h){delete static_cast<Engine*>(h);},nullptr
};
}
LV2_SYMBOL_EXPORT const LV2_Descriptor *lv2_descriptor(uint32_t n){return n?nullptr:&desc;}
