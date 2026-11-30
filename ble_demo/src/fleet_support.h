#ifndef CLIMBLINK_FLEET_SUPPORT_H
#define CLIMBLINK_FLEET_SUPPORT_H

#include <stdbool.h>

/* Event counters can be incremented from the main and sensor threads. */
enum fleet_event {
    FLEET_COMMAND_SENT,
    FLEET_COMMAND_RECEIVED,
    FLEET_COMMAND_ACKED,
    FLEET_COMMAND_ACK_TIMEOUT,
    FLEET_COMMAND_DELIVERY_UNKNOWN,
    FLEET_COMMAND_SEND_FAILED,
    FLEET_VOICE_RECOGNIZED,
    FLEET_VOICE_UNKNOWN,
    FLEET_VOICE_NOD_CONFIRMED,
    FLEET_VOICE_CONFIRM_TIMEOUT,
    FLEET_PREVIEW_NOD_CONFIRMED,
    FLEET_PREVIEW_CONFIRM_TIMEOUT,
    FLEET_EVENT_COUNT
};

#ifdef CONFIG_CLIMBLINK_FLEET
void fleet_init(void);
void fleet_poll(void);
bool fleet_command(const char *line);
void fleet_record(enum fleet_event event);
#else
static inline void fleet_init(void) {}
static inline void fleet_poll(void) {}
static inline bool fleet_command(const char *line) { (void)line; return false; }
static inline void fleet_record(enum fleet_event event) { (void)event; }
#endif
#endif
