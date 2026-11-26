#include "voice.h"
#include "window.h"
#include <math.h>
#include <string.h>
#include "scratch.h"
enum { FFT=256 };
static int64_t origin;
static float duration_s;
float voice_duration(void){return duration_s;}
static float win[FFT],tw_re[FFT/2],tw_im[FFT/2],re[FFT],im[FFT];

static unsigned reverse[FFT];

static float order_value(int64_t start,int n,int rank){
    int value=0;
    while(value<4095 && rank>=throat_scratch.histogram[value]) rank-=throat_scratch.histogram[value++];
    int integral=0;
    for(int j=0;j<n;j++) integral+=(window_sample(start+j)==value);
    if(integral>rank) return value;
    float lo=value,hi=value+1;
    for(int k=0;k<16;k++){
        float mid=(lo+hi)*.5f;
        int below=0;
        for(int j=0;j<n;j++){
            float x=window_sample(start+j);
            below+=(x>=value && x<=mid);
        }
        if(below>rank) hi=mid; else lo=mid;
    }
    return hi;
}
static float sample_median(int64_t start,int n){
    memset(throat_scratch.histogram,0,sizeof(throat_scratch.histogram));
    for(int j=0;j<n;j++) throat_scratch.histogram[(int)window_sample(start+j)]++;
    return .5f*(order_value(start,n,(n-1)/2)+order_value(start,n,n/2));
}
void voice_init(void)
{
    for(unsigned i=0;i<FFT;i++){
        unsigned j=0;
        for(int bit=0;bit<8;bit++) j=(j<<1)|((i>>bit)&1);
        reverse[i]=j;
        win[i]=.5f-.5f*cosf(6.2831853f*i/FFT);
        if(i<FFT/2){
            tw_re[i]=cosf(6.2831853f*i/FFT);
            tw_im[i]=-sinf(6.2831853f*i/FFT);
        }
    }

}
/* Same 256-point Hann spectrum and bins 3..57 as paired_features.py. */
static void spectrum(int center,int n,float mean)
{
    for(int i=0;i<FFT;i++){
        int pos=center+i-FFT/2;
        re[reverse[i]]=pos<0 || pos>=n ? 0 : (window_sample(origin+pos)-mean)*win[i];
        im[reverse[i]]=0;
    }
    for(int span=2;span<=FFT;span*=2){
        for(int start=0;start<FFT;start+=span){
            for(int k=0;k<span/2;k++){
                int a=start+k,b=a+span/2,w=k*FFT/span;
                float r=tw_re[w]*re[b]-tw_im[w]*im[b];
                float v=tw_im[w]*re[b]+tw_re[w]*im[b];
                re[b]=re[a]-r; im[b]=im[a]-v; re[a]+=r; im[a]+=v;
            }
        }
    }
}
float voice_median(float *v,int n)
{
    for(int i=1;i<n;i++){
        float x=v[i]; int j=i;
        while(j && v[j-1]>x){v[j]=v[j-1];j--;}
        v[j]=x;
    }
    return .5f*(v[(n-1)/2]+v[n/2]);
}

bool voice_extract(int64_t left,int64_t right,bool enroll,float *v){
    origin=left-800;
    int n=(int)(right-left)+1600;
    if(n<=1600 || origin<window_first() || origin+n-1>window_last()) return false;
    if(enroll){
        int misses=0;
        int64_t first=-1,last=-1;
        for(int j=0;j<=n && origin+j<=window_last();j++){
            if(window_missing(origin+j)){misses++;continue;}
            if(first<0) first=j;
            last=j;
            float raw=window_sample(origin+j);
            if(raw<=1 || raw>=4094) return false;
        }
        if(first<0 || last<=first || (n+1-misses)<.92f*(last-first+1)) return false;
    }
    int frames=(n+HOP-1)/HOP+1;
    float mean=sample_median(origin,n), floor[BINS],peak=0,norm=0;


    int quiet_frames=0;
    for(int f=0;f<frames;f++){
        int pos=f*HOP;
        if(!((pos>=128 && pos<520) || (pos>n-520 && pos<n-128))) continue;
        spectrum(pos,n,mean);
        for(int k=0;k<BINS;k++) throat_scratch.background[k][quiet_frames]=re[k+3]*re[k+3]+im[k+3]*im[k+3];
        quiet_frames++;
    }
    if(!quiet_frames) return false;
    for(int k=0;k<BINS;k++) floor[k]=voice_median(throat_scratch.background[k],quiet_frames);
    duration_s=(n-1600)/8000.f;
    for(int f=0;f<frames;f++){
        spectrum(f*HOP,n,mean);
        int k=0;
        for(int b=0;b<BANDS;b++){
            float p=0;
            for(int j=0;j<(b<7?5:4);j++,k++){
                p+=fmaxf(0,re[k+3]*re[k+3]+im[k+3]*im[k+3]-floor[k]);
            }
            throat_scratch.band_power[f][b]=p; peak=fmaxf(peak,p);
        }
    }
    peak=fmaxf(peak,0.0212097f);
    for(int t=0;t<STEPS;t++){
        int x=t*(frames-1);
        int a=x/(STEPS-1), b=a+1<frames?a+1:a;
        float blend=(x%(STEPS-1))/(float)(STEPS-1);
        for(int k=0;k<BANDS;k++){
            float p=log1pf(100*throat_scratch.band_power[a][k]/peak);
            float q=log1pf(100*throat_scratch.band_power[b][k]/peak);
            float value=p+(q-p)*blend;
            v[k*STEPS+t]=value; norm+=value*value;
        }
    }
    if(norm==0) return true;
    float scale=1/sqrtf(norm);
    for(int i=0;i<DIM;i++) v[i]*=scale;
    return true;
}

int voice_match(const struct model *model,const float feature[DIM])
{
    float best=-1,second=-1, scores[WORDS];
    int winner=-1;
    for(int w=0;w<WORDS;w++){
        float dot=0;
        for(int i=0;i<DIM;i++) dot+=model->centroid[w][i]*feature[i];
        scores[w]=dot;
        if(dot>best){second=best; best=dot; winner=w;}
        else if(dot>second) second=dot;
    }
    if(best<.75f) return -1;
    if(best-second>=.02f) return winner;
    for(int w=0;w<WORDS;w++){
        if(model->duration[w]<=0) return -1;
        float distance=logf(duration_s/model->duration[w])/.5f;
        scores[w]=.85f*scores[w]+.15f*expf(-.5f*distance*distance);
    }
    if(scores[winner]<.75f) return -1;
    for(int w=0;w<WORDS;w++){
        if(w!=winner && scores[winner]-scores[w]<.02f) return -1;
    }
    return winner;
}
