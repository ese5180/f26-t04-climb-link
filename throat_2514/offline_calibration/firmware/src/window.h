#pragma once
#include <stdint.h>
#include <stdbool.h>
enum { WINDOW=40001, HOP=80 };
struct span { int64_t left,right,core; };
void window_add(int64_t tick,const int16_t *raw,int n);
float window_sample(int64_t tick);
bool window_missing(int64_t tick);
int window_spans(struct span *out,int capacity,int64_t *last_display_end);
int64_t window_first(void);
int64_t window_last(void);
int64_t window_display_left(void);
