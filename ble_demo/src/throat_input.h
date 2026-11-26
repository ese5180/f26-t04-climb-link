#pragma once
#include <stdbool.h>
int throat_start(void);
bool throat_needs_phone(void);
bool throat_phone_mode(void);
void throat_poll(void);
void throat_link_ready(void);
