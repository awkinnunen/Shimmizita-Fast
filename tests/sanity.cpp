// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/shimmizita.cpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <limits>
int main(){
    std::mt19937 gen(6873);
    std::uniform_real_distribution<float> val(0,1);
    auto d=lv2_descriptor(0);
    assert(d&& !lv2_descriptor(1));
    for(double sr:{44100.,48000.,96000.}){
        LV2_Handle a=d->instantiate(d,sr,"./",nullptr), b=d->instantiate(d,sr,"./",nullptr);
        assert(a && b);
        float control[Ports]={};
        float x[6][1025];
        for(auto h:{a,b}){
            for(unsigned k=Source;k<Ports;k++)d->connect_port(h,k,&control[k]);
            d->connect_port(h,In,h==a?x[0]:x[4]);d->connect_port(h,InR,h==a?x[1]:x[5]);
            d->connect_port(h,Out,h==a?x[2]:x[4]);d->connect_port(h,OutR,h==a?x[3]:x[5]);
            d->activate(h);
        }
        for(unsigned j=0;j<800;j++){
            for(unsigned k=Source;k<Ports;k++)
                control[k]=minimum[k]+val(gen)*(maximum[k]-minimum[k]);
            if(j%3==0)control[Shift]=0;
            if(j%5==0)control[Depth]=0;
            if(j%7==0)control[Source]=1;
            if(j%10==0)control[Mix]=0;
            if(j%13==0)control[Low]=std::numeric_limits<float>::quiet_NaN();
            if(j%19==0)control[Shift]=6,control[Mode]=3,control[Depth]=1,control[Source]=0;
            if(j%23==0)control[PitchMix]=1;
            const int sizes[]={0,1,3,7,63,64,127,128,255,256,257,511,1025};
            const int n=sizes[j%13];
            for(int i=0;i<n;++i){
                x[0][i]=x[4][i]=(val(gen)-.5f)*.35f;
                x[1][i]=x[5][i]=(val(gen)-.5f)*.35f;
            }
            if(j%101==0){d->activate(a);d->activate(b);}
            d->run(a,n);d->run(b,n);
            for(int i=0;i<n;i++){
                for(int ch=0;ch<2;ch++){
                    assert(std::isfinite(x[2+ch][i]));
                    assert(x[2+ch][i]==x[4+ch][i]);
                    if(control[Mix]==0)assert(x[ch][i]==x[2+ch][i]);
                }
            }
        }
        d->cleanup(a);d->cleanup(b);
    }
    for(int k=-100000;k<=100000;++k){
        double x=k/25000.;
        assert(std::abs(ratio(x)/std::exp2(x)-1.)<1e-15);
    }
    printf("%s: variable buffers, in-place stereo, reactivation, dry, automation, exp2 OK\n",uri);
}
