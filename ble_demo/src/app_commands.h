/* SPDX-License-Identifier: Apache-2.0 */
#ifndef APP_COMMANDS_H
#define APP_COMMANDS_H
#include <stddef.h>
#include <stdint.h>
enum app_command {
    APP_COMMAND_TAKE = 1, APP_COMMAND_SLACK, APP_COMMAND_STOP,
    APP_COMMAND_LOWER, APP_COMMAND_SAFE, APP_COMMAND_BEGIN
};
const char *app_command_name(enum app_command command);
int app_command_from_input(unsigned int input, enum app_command *command);
int app_command_decode(const uint8_t *data, size_t len, enum app_command *command);
int app_send_command(enum app_command command);
int app_send_input(unsigned int input);
#endif
