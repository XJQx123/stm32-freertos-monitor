#include "w25q64_ota.h"
#include <string.h>

enum {
    CAPACITY = 8 * 1024 * 1024, SECTOR = 4096, PAGE = 256,
    READ_ID = 0x9f, READ_STATUS = 0x05, WRITE_ENABLE = 0x06,
    READ_DATA = 0x03, PROGRAM_PAGE = 0x02, ERASE_SECTOR = 0x20,
    BUSY = 1u << 0, WEL = 1u << 1
};

static bool transfer(W25q64Partition *flash, uint8_t *header, uint16_t header_len,
                     uint8_t *write, uint8_t *read, uint16_t size)
{
    HAL_GPIO_WritePin(flash->cs_port, flash->cs_pin, GPIO_PIN_RESET);
    HAL_StatusTypeDef status = HAL_SPI_Transmit(flash->spi, header, header_len, 50);
    if (status == HAL_OK && write) {
        status = HAL_SPI_Transmit(flash->spi, write, size, 50);
    }
    if (status == HAL_OK && read) {
        status = HAL_SPI_Receive(flash->spi, read, size, 50);
    }
    HAL_GPIO_WritePin(flash->cs_port, flash->cs_pin, GPIO_PIN_SET);
    return status == HAL_OK;
}

static bool status_register(W25q64Partition *flash, uint8_t *status)
{
    uint8_t command = READ_STATUS;
    return transfer(flash, &command, 1, NULL, status, 1);
}

static bool wait_ready(W25q64Partition *flash, uint32_t timeout)
{
    uint32_t started = HAL_GetTick();
    do {
        uint8_t status;
        if (!status_register(flash, &status)) {
            return false;
        }
        if (!(status & BUSY)) {
            return true;
        }
        HAL_Delay(1);
    } while (HAL_GetTick() - started < timeout);
    return false;
}

static bool enable_write(W25q64Partition *flash)
{
    uint8_t command = WRITE_ENABLE;
    uint8_t status;
    return wait_ready(flash, 1000) && transfer(flash, &command, 1, NULL, NULL, 0) &&
           status_register(flash, &status) && (status & WEL);
}

static void address_header(uint8_t header[4], uint8_t command, uint32_t address)
{
    header[0] = command;
    header[1] = (uint8_t)(address >> 16);
    header[2] = (uint8_t)(address >> 8);
    header[3] = (uint8_t)address;
}

static bool erase(void *context, size_t size)
{
    W25q64Partition *flash = context;
    if (!size || size > flash->capacity) {
        return false;
    }
    for (size_t offset = 0; offset < size; offset += SECTOR) {
        uint8_t header[4];
        address_header(header, ERASE_SECTOR, flash->base + offset);
        if (!enable_write(flash) || !transfer(flash, header, sizeof header, NULL, NULL, 0) ||
            !wait_ready(flash, 1000)) {
            return false;
        }
    }
    return true;
}

static bool write_data(void *context, size_t offset, const uint8_t *data, size_t size)
{
    W25q64Partition *flash = context;
    if (offset > flash->capacity || size > flash->capacity - offset) {
        return false;
    }
    while (size) {
        uint32_t address = flash->base + offset;
        size_t page_left = PAGE - address % PAGE;
        uint16_t count = (uint16_t)(size < page_left ? size : page_left);
        uint8_t header[4], page[PAGE];
        memcpy(page, data, count);
        address_header(header, PROGRAM_PAGE, address);
        if (!enable_write(flash) || !transfer(flash, header, sizeof header, page, NULL, count) ||
            !wait_ready(flash, 50)) {
            return false;
        }
        offset += count;
        data += count;
        size -= count;
    }
    return true;
}

static bool read_data(void *context, size_t offset, uint8_t *data, size_t size)
{
    W25q64Partition *flash = context;
    if (offset > flash->capacity || size > flash->capacity - offset ||
        !wait_ready(flash, 1000)) {
        return false;
    }
    while (size) {
        uint16_t count = (uint16_t)(size < PAGE ? size : PAGE);
        uint8_t header[4];
        address_header(header, READ_DATA, flash->base + offset);
        if (!transfer(flash, header, sizeof header, NULL, data, count)) {
            return false;
        }
        offset += count;
        data += count;
        size -= count;
    }
    return true;
}

bool w25q64_ota_storage(W25q64Partition *flash, OtaStorage *storage)
{
    if (!flash || !storage || !flash->spi || !flash->cs_port || !flash->cs_pin ||
        !flash->capacity || flash->base % SECTOR || flash->capacity % SECTOR ||
        flash->base >= CAPACITY || flash->capacity > CAPACITY - flash->base) {
        return false;
    }
    HAL_GPIO_WritePin(flash->cs_port, flash->cs_pin, GPIO_PIN_SET);
    uint8_t command = READ_ID, id[3];
    if (!wait_ready(flash, 1000) || !transfer(flash, &command, 1, NULL, id, sizeof id) ||
        id[0] != 0xef || id[2] != 0x17) {
        return false;
    }
    *storage = (OtaStorage){flash, flash->capacity, erase, write_data, read_data};
    return true;
}
