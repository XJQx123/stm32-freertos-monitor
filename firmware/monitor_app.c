#include "monitor_app.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

static MonitorConfig config;
static QueueHandle_t latest;
static TaskHandle_t sensor_task;
static bool initialized;

static int16_t decode_i16(const uint8_t *data)
{
    uint16_t value = (uint16_t)((data[0] << 8) | data[1]);
    return value <= INT16_MAX ? (int16_t)value : (int16_t)((int32_t)value - 65536);
}

static bool init_sensor(uint16_t address)
{
    uint8_t identity = 0;
    uint8_t power = 0x01;
    return HAL_I2C_Mem_Read(config.i2c, address, 0x75, I2C_MEMADD_SIZE_8BIT,
                           &identity, 1, 50) == HAL_OK &&
           identity == 0x68 &&
           HAL_I2C_Mem_Write(config.i2c, address, 0x6b, I2C_MEMADD_SIZE_8BIT,
                            &power, 1, 50) == HAL_OK;
}

static void collect(void *unused)
{
    (void)unused;
    uint16_t address = (uint16_t)(config.address << 1);
    bool sensor_ready = false;
    TickType_t period = pdMS_TO_TICKS(config.period_ms);
    if (!period) {
        period = 1;
    }
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        MotionSample sample = {0};
        uint8_t bytes[14];
        if (!sensor_ready) {
            sensor_ready = init_sensor(address);
            if (sensor_ready) {
                vTaskDelay(pdMS_TO_TICKS(100) + 1);
                last = xTaskGetTickCount();
            }
        }
        if (sensor_ready &&
            HAL_I2C_Mem_Read(config.i2c, address, 0x3b, I2C_MEMADD_SIZE_8BIT,
                             bytes, sizeof bytes, 50) == HAL_OK) {
            for (unsigned axis = 0; axis < 3; ++axis) {
                sample.accel[axis] = decode_i16(bytes + 2 * axis);
                sample.gyro[axis] = decode_i16(bytes + 8 + 2 * axis);
            }
            sample.temperature = decode_i16(bytes + 6);
            sample.valid = true;
        } else {
            sensor_ready = false;
        }
        xQueueOverwrite(latest, &sample);
        vTaskDelayUntil(&last, period);
    }
}

static void present(void *unused)
{
    (void)unused;
    MotionSample sample;
    for (;;) {
        if (xQueueReceive(latest, &sample, portMAX_DELAY) == pdPASS) {
            config.on_sample(&sample, config.context);
        }
    }
}

bool monitor_start(const MonitorConfig *settings)
{
    if (initialized || !settings || !settings->i2c || !settings->on_sample ||
        (settings->address != 0x68 && settings->address != 0x69) ||
        settings->period_ms < 20 || settings->period_ms > 60000) {
        return false;
    }
    initialized = true;
    config = *settings;
    latest = xQueueCreate(1, sizeof(MotionSample));
    if (!latest) {
        return false;
    }
    if (xTaskCreate(collect, "imu", 384, NULL, tskIDLE_PRIORITY + 2, &sensor_task) != pdPASS) {
        vQueueDelete(latest);
        return false;
    }
    if (xTaskCreate(present, "display", 512, NULL, tskIDLE_PRIORITY + 1, NULL) != pdPASS) {
        vTaskDelete(sensor_task);
        vQueueDelete(latest);
        return false;
    }
    return true;
}
