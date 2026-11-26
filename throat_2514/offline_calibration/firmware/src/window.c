/* Snapshot implementation of activity.live_intervals + whole_word.whole_words.
 * Store forward-filter checkpoints, not a second full five-second float buffer. */
#include "window.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "scratch.h"
union throat_scratch throat_scratch;
static int16_t ring[WINDOW];
static int count,head;
static int64_t end_tick=-1;
int64_t window_first(void){return end_tick-count+1;}
int64_t window_last(void){return end_tick;}
static int at(int64_t tick){
    int i=head-1-(int)(end_tick-tick);
    return i<0?i+WINDOW:i;
}
static void append(int16_t v){
    ring[head++]=v;
    if(head==WINDOW) head=0;
    if(count<WINDOW) count++;
}
void window_add(int64_t tick,const int16_t *raw,int n){
    if(!count || tick<=end_tick || tick-end_tick>=WINDOW){
        head=count=0;
    }else{
        for(int64_t t=end_tick+1;t<tick;t++) append(-1);
    }
    for(int j=0;j<n;j++) append(raw[j]);
    end_tick=tick+n-1;
}
bool window_missing(int64_t t){return ring[at(t)]==-1;}
float window_sample(int64_t t){
    int value=ring[at(t)];
    if(value!=-1) return value;
    int64_t a=t,b=t;
    while(a>window_first() && window_missing(a)) a--;
    while(b<end_tick && window_missing(b)) b++;
    if(window_missing(a)) return ring[at(b)];
    return ring[at(a)]+(float)(t-a)/(b-a)*(ring[at(b)]-ring[at(a)]);
}
static const float sos[4][5]={
 {.03118583f,.06237165f,.03118583f,-.51151458f,.10938507f},
 {1,2,1,-.59654357f,.51499229f},{1,-2,1,-1.86302295f,.86866980f},
 {1,-2,1,-1.94637081f,.95137240f}};

static filter initial(float x){
    filter f={{{.1774602f*x,.00836307f*x},{.70004283f*x,-.25932173f*x},
               {-.90868885f*x,.90868885f*x},{0,0}}};
    return f;
}
static float step(filter *f,float x){
    for(int k=0;k<4;k++){
        const float *c=sos[k]; float *z=f->z[k],y=c[0]*x+z[0];
        z[0]=c[1]*x-c[3]*y+z[1]; z[1]=c[2]*x-c[4]*y; x=y;
    }
    return x;
}
static int cmp(const void *a,const void *b){
    float x=*(const float *)a,y=*(const float *)b;return (x>y)-(x<y);
}
static float padded(int i,int n,int64_t base){
    i-=PAD;
    if(i<0) return 2*window_sample(base)-window_sample(base-i);
    if(i>=n) return 2*window_sample(end_tick)-window_sample(end_tick-(i-n+1));
    return window_sample(base+i);
}
static int emit(int64_t a,int64_t b,int64_t first,struct span *out,int used,int cap){
    if(end_tick-b>=2800 && a-2800>=first && used<cap)
        out[used++]=(struct span){a-2000,b+800,a};
    return used;
}
static int64_t display_left=-1;
int64_t window_display_left(void){return display_left;}
int window_spans(struct span *out,int cap,int64_t *last_display_end){
    filter *checkpoints=throat_scratch.segment.checkpoints;
    float *tmp=throat_scratch.segment.tmp, *energy=throat_scratch.segment.energy;
    float *rms=throat_scratch.segment.rms, *sorted=throat_scratch.segment.sorted;
    *last_display_end=display_left=-1;
    if(count<4000) return 0;
    int64_t first=window_first();
    while(first<=end_tick && window_missing(first)) first++;
    int missing=0;
    for(int64_t t=first;t<=end_tick;t++){
        if(window_missing(t)){ if(++missing>=160) return 0; }else missing=0;
    }
    int64_t base=((first+79)/80)*80;
    int n=(int)(end_tick-base+1), ext=n+2*PAD;
    if(n<400) return 0;
    filter f=initial(padded(0,n,base)); float last=0;
    for(int i=0;i<ext;i++){
        if(i%CHUNK==0) checkpoints[i/CHUNK]=f;
        last=step(&f,padded(i,n,base));
    }
    filter reverse=initial(last);
    memset(energy,0,sizeof(throat_scratch.segment.energy));
    for(int block=(ext-1)/CHUNK;block>=0;block--){
        int start=block*CHUNK,len=ext-start;
        if(len>CHUNK) len=CHUNK;
        f=checkpoints[block];
        for(int j=0;j<len;j++) tmp[j]=step(&f,padded(start+j,n,base));
        for(int j=len-1;j>=0;j--){
            float y=step(&reverse,tmp[j]); int pos=start+j-PAD;
            if(pos>=0 && pos<n) energy[pos/HOP]+=y*y;
        }
    }
    int frames=(n-400)/HOP+1;
    for(int i=0;i<frames;i++){
        float e=0;for(int j=0;j<5;j++) e+=energy[i+j];
        sorted[i]=rms[i]=sqrtf(e/400.f);
    }
    qsort(sorted,frames,sizeof(float),cmp);
    int q=(frames-1)/4;
    float bg=sorted[q]+((frames-1)%4)*.25f*(sorted[q+(q+1<frames)]-sorted[q]);
    float lo=fmaxf(bg+(.0015f*4096/3.6f),1.35f*bg);
    float hi=fmaxf(bg+(.0025f*4096/3.6f),1.65f*bg);
    int used=0;
    int64_t word_start=-1,word_end=-1;
    for(int i=0;i<frames;){
        if(rms[i]<=lo){i++;continue;}
        int a=i,b=i,high=0;
        while(i<frames){
            if(rms[i]>lo){b=i+1;high+=(rms[i]>hi);}
            else if(i-b>=6) break;
            i++;
        }
        if(b-a<5 || high<2) continue;
        int64_t start=base+a*HOP+200,end=base+b*HOP+200;
        if(word_start<0 || start-word_end>=2800){
            if(word_start>=0) used=emit(word_start,word_end,first,out,used,cap);
            word_start=start;
        }
        word_end=end;
    }
    if(word_start>=0){
        *last_display_end=word_end+800;
        display_left=word_start-2000;
        used=emit(word_start,word_end,first,out,used,cap);
    }
    return used;
}
