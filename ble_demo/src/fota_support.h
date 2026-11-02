#ifndef CLIMBLINK_FOTA_SUPPORT_H
#define CLIMBLINK_FOTA_SUPPORT_H
#include <stdbool.h>
void fota_status(void);
bool fota_command(const char *line);
void fota_poll(void);
#endif
