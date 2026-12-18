// SPDX-License-Identifier: GPL-2.0-or-later
// Runs only inside this process. No audio device and no JACK connection.
#include <lv2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <string>
#include <vector>
#include <signal.h>
#include <sys/time.h>
#include <ucontext.h>
using namespace std;
using Params=array<float,12>;
const Params board={0.640625f,0.781250f,0.415459f,1.493961f,290.942017f,4043.604980f,-0.174107f,0.596618f,0.f,4.978261f,1.200000f,2.200483f};
const Params defaults={0.5f,0,0.5f,1.f,200,6000,0,0.5f,0,0.1f,3,2};
constexpr int rate=48000;
static double cpu(){
    timespec t;
    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)) abort();
    return t.tv_sec+1e-9*t.tv_nsec;
}
struct Plugin {
    const LV2_Descriptor *d;
    void *lib,*h;
    string name;
    Params p;
    float l[1024],r[1024],a[1024],b[1024];
    Plugin(const string &s):name(s) {
        string path="./"+s+".so";
        if(s=="stock" && getenv("GX_REFERENCE")) path=getenv("GX_REFERENCE");
        lib=dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL);
        if(!lib){fprintf(stderr,"%s\n",dlerror()); exit(1);}
        auto fn=(LV2_Descriptor_Function)dlsym(lib,"lv2_descriptor");
        if(!fn||!(d=fn(0))||fn(1)) abort();
        if(s=="stock" && strcmp(d->URI,"http://guitarix.sourceforge.net/plugins/gx_shimmizita_#_shimmizita_")) abort();
        if(s=="fast" && strcmp(d->URI,"urn:plugarikehitys:shimmizita-fast")) abort();
        const LV2_Feature* features[]={nullptr};
        h=d->instantiate(d,rate,"./",features);
        if(!h) abort();
        p=board;
        d->connect_port(h,0,a);d->connect_port(h,1,l);
        d->connect_port(h,2,b);d->connect_port(h,3,r);
        for(int i=0;i<12;i++)d->connect_port(h,4+i,&p[i]);
        if(d->activate)d->activate(h);
    }
    void run(int n){d->run(h,n);}
    ~Plugin(){
        if(d->deactivate)d->deactivate(h);
        d->cleanup(h);
        dlclose(lib);
    }
};
static vector<float> input;
void signalData(int n) {
    input.resize(n*2);
    // A stereo impulse, short pick transients and decaying harmonics with a tail.
    uint32_t seed=44;
    for(int i=0;i<n;++i){
        double t=(i%24000)/48000., f=55.*pow(2.,((i/24000)%7)*2./12.);
        seed=1664525u*seed+1013904223u;
        double noise=double(seed)/4294967296.-.5;
        double ph=6.283185307179586*f*t;
        double v=.019*exp(-5*t)*(sin(ph)+.24*sin(ph*2.013)+.3*cos(ph*6.99)+exp(-50*t)*noise);
        input[2*i]=v; input[2*i+1]=.9*v+.003*sin(ph*.5);
    }
    input[0]=.08f;input[179]=-.05f;
}
void setup(Plugin &q,const string &test,int pos,int n){
    q.p=board;
    if(test=="shift") q.p[8]=5.f;
    if(test=="down"){q.p[8]=-4.3f;q.p[6]=1.7f;q.p[2]=1.f;}
    if(test=="wet"||test=="impulse")q.p[2]=1.f;
    if(test=="defaults")q.p=defaults;
    if(test=="fixed"){q.p=defaults;q.p[8]=4;}
    if(test=="lfo"){q.p[0]=1;q.p[8]=-3;}
    if(test=="long"){q.p[10]=8;q.p[11]=8;q.p[2]=1;q.p[7]=1;q.p[8]=1.2f;}
    if(test=="moving"){
        q.p[2]=1;
        switch((pos/24000)%6){
        case 0: break;
        case 1:q.p[8]=2.4f;break;
        case 2:q.p[8]=0;q.p[9]=1;break;
        case 3:q.p[8]=-5;q.p[1]=0;break;
        case 4:q.p[8]=3;q.p[0]=1;break;
        case 5:q.p[8]=6;q.p[7]=.8f;q.p[6]=-3;break;
        }
    }
    bool impulse=test=="impulse", quiet=test=="silent";
    for(int i=0;i<n;++i){
        int k=pos+i;
        q.l[i]=impulse?(k==0?.1f:0.f):(quiet?0.f:input[2*k]);
        q.r[i]=impulse?(k==89?-.06f:0.f):(quiet?0.f:input[2*k+1]);
    }
}
struct Score {
    double ref=0,err=0,peak=0,maxout=0;
    long long changes=0,frames=0;
    void add(float x,float y){
        if(!isfinite(x)||!isfinite(y)){fprintf(stderr,"Non-finite audio\n");exit(2);}
        double e=double(x)-double(y);
        ref+=double(x)*x;err+=e*e;
        peak=max(peak,fabs(e));maxout=max(maxout,fabs(double(y)));
        changes+=memcmp(&x,&y,4)!=0;
        frames++;
    }
};
#ifdef __aarch64__
static volatile sig_atomic_t taken=0;
static uintptr_t samples[16000];
static void sample(int,siginfo_t*,void *ctx){
    if(taken<16000) samples[taken++]=((ucontext_t*)ctx)->uc_mcontext.pc;
}
void profile(Plugin &q,const string &test,int n,int frames){
    struct sigaction action={};
    action.sa_sigaction=sample;action.sa_flags=SA_SIGINFO;
    sigaction(SIGPROF,&action,nullptr);
    itimerval timer={{0,1000},{0,1000}},off={};
    setup(q,test,0,n);
    for(int i=0;i<100;++i)q.run(n);
    taken=0;
    if(setitimer(ITIMER_PROF,&timer,nullptr))abort();
    for(int pos=0;pos<frames;pos+=n)q.run(n);
    setitimer(ITIMER_PROF,&off,nullptr);
    for(int i=0;i<taken;++i){
        Dl_info info={};
        if(dladdr((void*)samples[i],&info))
            printf("%s %s %s %s %lx\n",test.c_str(),q.name.c_str(),info.dli_fname,info.dli_sname?info.dli_sname:"-",samples[i]-(uintptr_t)info.dli_fbase);
    }
}
#endif
int main(int argc,char **argv){
    if(argc<7){fprintf(stderr,"bench mode test block seconds repeats stock [variants...]\n");return 2;}
    string mode=argv[1],test=argv[2];
    int block=atoi(argv[3]),seconds=atoi(argv[4]),reps=atoi(argv[5]);
    if(block<1||block>1024||seconds<1||seconds>300||reps<1)return 2;
    int frames=rate*seconds;
    if(mode!="profile")signalData(frames);
    else signalData(1024);
    if(mode=="check"||mode=="render"){
        if(FILE* f=fopen("input.f32","rb")){
            size_t len=fread(input.data(),sizeof(float),input.size(),f);
            fill(input.begin()+len,input.end(),0.f);fclose(f);
        }else fill(input.begin()+2*(frames/2),input.end(),0.f);
    }
    for(int rep=0;rep<reps;rep++){
        vector<float> ref(frames*2);
        for(int ix=0;ix<argc-6;ix++){
            int k=mode=="time"?(ix+rep)%(argc-6):ix;
            Plugin q(argv[k+6]);
#ifdef __aarch64__
            if(mode=="profile"){profile(q,test,block,frames);continue;}
#endif
            if(mode=="time"){
                setup(q,test,0,block);
                for(int w=0;w<96;w++)q.run(block);
            }
            vector<double> times;times.reserve(frames/block+1);
            Score score;
            FILE *f=mode=="render"?fopen((q.name+".f32").c_str(),"wb"):nullptr;
            if(mode=="render"&&!f) abort();
            double total=0;
            for(int pos=0;pos<frames;pos+=block){
                int n=min(block,frames-pos);
                setup(q,test,pos,n);
                double t=cpu();q.run(n);t=cpu()-t;
                total+=t;
                if(n==block)times.push_back(t*1e6);
                if(mode=="time") continue;
                for(int i=0;i<n;++i){
                    float y[]={q.a[i],q.b[i]};
                    if(f && fwrite(y,4,2,f)!=2)abort();
                    for(int j=0;j<2;++j){
                        int idx=2*(pos+i)+j;
                        if(!k)ref[idx]=y[j];
                        score.add(ref[idx],y[j]);
                    }
                }
            }
            if(f)fclose(f);
            if(mode=="time"){
                sort(times.begin(),times.end());
                printf("%s,%s,%d,%d,%.5f,%.3f,%.3f,%.3f\n",test.c_str(),q.name.c_str(),block,rep,100*total/seconds,1e6*total*block/frames,times[times.size()/2],times[times.size()*99/100]);
            }else{
                printf("%s,%s,%d,%lld,%lld,%.3f,%.3f,%.3f,%.3f\n",test.c_str(),q.name.c_str(),block,score.frames,score.changes,10*log10(score.err/score.ref),10*log10(score.err/score.frames),20*log10(score.peak),20*log10(score.maxout));
            }
            fflush(stdout);
        }
    }
}
