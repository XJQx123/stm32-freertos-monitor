#ifndef W25Q64_OTA_H
#define W25Q64_OTA_H
#include "ota.h"
#include "stm32f4xx_hal.h"

typedef struct {
    SPI_HandleTypeDef *spi;
    GPIO_TypeDef *cs_port;
    uint16_t cs_pin;
    uint32_t base;
    size_t capacity;
} W25q64Partition;

/* The partition object must outlive the OTA session. Use from a serialized task. */
bool w25q64_ota_storage(W25q64Partition *partition, OtaStorage *storage);
#endif
