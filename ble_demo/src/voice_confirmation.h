/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "app_commands.h"

void voice_confirmation_init(void);
int voice_confirmation_request(enum app_command command);
void voice_confirmation_offer(enum app_command command, int64_t speech_ms);
void voice_confirmation_poll(void);
bool voice_confirmation_pending(void);
void voice_confirmation_status(void);
#ifndef CONFIG_CLIMBLINK_VOICE_DIRECT
void voice_confirmation_capture(void);
#endif
void voice_confirmation_human_ack(void);
#ifdef CONFIG_CLIMBLINK_VOICE_DIRECT
void voice_confirmation_note_direct_send(void);
#endif
void voice_confirmation_reply(const char *message);
