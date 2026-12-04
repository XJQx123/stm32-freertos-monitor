#ifndef MONITOR_APP_H
#define MONITOR_APP_H
#include "stm32f4xx_hal.h"
#include <stdbool.h>

typedef struct {
    int16_t accel[3];
    int16_t temperature;
    int16_t gyro[3];
    bool valid;
} MotionSample;

typedef struct {
    I2C_HandleTypeDef *i2c;
    uint8_t address;
    uint32_t period_ms;
    void (*on_sample)(const MotionSample *, void *);
    void *context;
} MonitorConfig;

/* One initialization attempt per boot, before vTaskStartScheduler(). */
bool monitor_start(const MonitorConfig *config);
#endif
