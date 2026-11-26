#pragma once
#include "voice.h"
void monitor_init(void);
void monitor_samples(int64_t tick,const int16_t *samples);
void monitor_state(int64_t tick,uint8_t phase,uint8_t progress,uint8_t reason,
                   uint8_t last,int64_t left,int64_t right);
void monitor_preview(int64_t tick,int64_t left,int64_t right);
