/* Host-only runner: key inputs are real sample ticks, not implied 8 kHz indices. */
#include "firmware/src/window.h"
#include "firmware/src/voice.h"
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(int argc,char **argv){
#ifdef _WIN32
    _setmode(0,_O_BINARY);_setmode(1,_O_BINARY);
#endif
    int mode=argc>1 ? argv[1][0] : 'f';
    struct model m;
    if(mode=='m' && fread(&m,sizeof(m),1,stdin)!=1) return 2;
    voice_init();
    uint32_t tick;int16_t raw;
    while(fread(&tick,4,1,stdin)==1){
        if(fread(&raw,2,1,stdin)!=1) return 2;
        window_add(tick,&raw,1);
    }
    struct span spans[16];int64_t display;
    int n=window_spans(spans,16,&display);
    for(int i=0;i<n;i++){
        float v[DIM];struct span s=spans[i];
        if(!voice_extract(s.left,s.right,mode=='e',v)) continue;
        int32_t indices[2]={(int32_t)s.left,(int32_t)s.right};
        fwrite(indices,4,2,stdout);
        if(mode=='m'){int w=voice_match(&m,v);fwrite(&w,sizeof(w),1,stdout);}
        else fwrite(v,sizeof(float),DIM,stdout);
    }
    return 0;
}
