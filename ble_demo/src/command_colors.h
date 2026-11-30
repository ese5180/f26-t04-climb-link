/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include "app_commands.h"

enum command_color {
    RGB_RED = 1,
    RGB_GREEN = 2,
    RGB_BLUE = 4,
};

static inline unsigned int command_color(enum app_command command)
{
    switch (command) {
    case APP_COMMAND_TAKE: return RGB_BLUE;
    case APP_COMMAND_SLACK: return RGB_GREEN | RGB_BLUE;
    case APP_COMMAND_STOP: return RGB_RED;
    case APP_COMMAND_LOWER: return RGB_RED | RGB_BLUE;
    case APP_COMMAND_SAFE: return RGB_GREEN;
    case APP_COMMAND_BEGIN: return RGB_RED | RGB_GREEN;
    default: return 0;
    }
}
