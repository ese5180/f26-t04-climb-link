#ifndef CLIMBLINK_IMU_INPUT_H
#define CLIMBLINK_IMU_INPUT_H
#include <stdbool.h>
#ifdef CONFIG_CLIMBLINK_IMU
void imu_input_init(void);
void imu_input_poll(void);
int imu_input_set_enabled(bool enabled);
bool imu_input_command(const char *line);
#else
static inline void imu_input_init(void) {}
static inline void imu_input_poll(void) {}
static inline int imu_input_set_enabled(bool enabled) { (void)enabled; return 0; }
static inline bool imu_input_command(const char *line) { (void)line; return false; }
#endif
#endif
