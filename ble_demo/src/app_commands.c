/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include "app_commands.h"
#include "ble_transport.h"
const char *app_command_name(enum app_command command)
{
    /* Wire values are the enum numbers 1-6, not these printable names. */
    switch (command) {
    case APP_COMMAND_TAKE: return "TAKE";
    case APP_COMMAND_SLACK: return "SLACK";
    case APP_COMMAND_STOP: return "STOP";
    case APP_COMMAND_LOWER: return "LOWER";
    case APP_COMMAND_BEGIN: return "BEGIN";
    case APP_COMMAND_SAFE: return "SAFE";
    default: return NULL;
    }
}
int app_command_from_input(unsigned int input, enum app_command *command)
{
    if (!command || input < 1 || input > APP_COMMAND_BEGIN) { return -EINVAL; }
    *command = (enum app_command)input;
    return 0;
}
int app_command_decode(const uint8_t *data, size_t len, enum app_command *command)
{
    if (!data || len != 1) { return -EINVAL; }
    return app_command_from_input(data[0], command);
}
int app_send_command(enum app_command command)
{
    /* Keep command validation here; transport owns framing and delivery. */
    if (!app_command_name(command)) { return -EINVAL; }
    uint8_t value = command;
    return ble_transport_send(BLE_MESSAGE_COMMAND, &value, sizeof(value));
}
int app_send_input(unsigned int input)
{
    enum app_command command;
    int err = app_command_from_input(input, &command);
    return err ? err : app_send_command(command);
}
