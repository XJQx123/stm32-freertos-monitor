#ifndef MONITOR_OTA_H
#define MONITOR_OTA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    void *context;
    size_t capacity;
    bool (*erase)(void *, size_t);
    bool (*write)(void *, size_t, const uint8_t *, size_t);
    bool (*read)(void *, size_t, uint8_t *, size_t);
} OtaStorage;

typedef struct {
    OtaStorage storage;
    size_t expected, written;
    uint32_t expected_crc, version;
    bool active, ready;
} OtaSession;

bool ota_begin(OtaSession *, OtaStorage, uint32_t installed, uint32_t candidate,
               size_t size, uint32_t crc);
bool ota_stage(OtaSession *, size_t offset, const uint8_t *, size_t);
bool ota_finish(OtaSession *);
#endif
