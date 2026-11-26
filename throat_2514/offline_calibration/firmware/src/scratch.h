#pragma once
#include "window.h"
#include "voice.h"

enum { PAD=27, CHUNK=256, FRAMES=WINDOW/HOP+1, BINS=55, MAX_SPECTRA=WINDOW/HOP+2 };
typedef struct { float z[4][2]; } filter;
union throat_scratch {
    struct {
        filter checkpoints[(WINDOW+2*PAD)/CHUNK+1];
        float tmp[CHUNK], energy[FRAMES], rms[FRAMES], sorted[FRAMES];
    } segment;
    uint16_t histogram[4096];
    float background[BINS][24];
    float band_power[MAX_SPECTRA][BANDS];
};
extern union throat_scratch throat_scratch;
