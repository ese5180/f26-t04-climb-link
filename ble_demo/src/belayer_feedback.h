/* SPDX-License-Identifier: Apache-2.0 */
#ifndef BELAYER_FEEDBACK_H
#define BELAYER_FEEDBACK_H

#include <stdint.h>
#include "app_commands.h"

void belayer_feedback_init(void);
void belayer_feedback_trigger(enum app_command command);
/* Update the LED and return the maximum wait before its next transition. */
int32_t belayer_feedback_poll(int32_t wait_ms);

#endif
