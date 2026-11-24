#pragma once
#include <stdbool.h>
#include <stdint.h>
enum { BLOCK=128, BANDS=12, STEPS=32, DIM=BANDS*STEPS, WORDS=4, REPS=6 };
struct model { uint32_t format; float centroid[WORDS][DIM]; float duration[WORDS]; };
float voice_duration(void);
float voice_median(float *v,int n);
void voice_init(void);
bool voice_extract(int64_t left,int64_t right,bool enroll,float *v);
int voice_match(const struct model *model, const float feature[DIM]);
