#include "ota.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool clear(void *buffer, size_t size)
{
    memset(buffer, 0xff, size);
    return true;
}

static bool write_bytes(void *buffer, size_t offset, const uint8_t *data, size_t size)
{
    memcpy((uint8_t *)buffer + offset, data, size);
    return true;
}

static bool read_bytes(void *buffer, size_t offset, uint8_t *data, size_t size)
{
    memcpy(data, (uint8_t *)buffer + offset, size);
    return true;
}

static void check(bool ok, const char *label)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) {
        exit(EXIT_FAILURE);
    }
}

int main(void)
{
    uint8_t flash[256];
    OtaStorage storage = {flash, sizeof flash, clear, write_bytes, read_bytes};
    OtaSession ota = {0};
    const uint8_t image[] = "123456789";
    size_t size = sizeof image - 1;
    uint32_t crc = UINT32_C(0xcbf43926);
    check(!ota_begin(&ota, storage, 2, 1, size, crc), "reject old version");
    check(ota_begin(&ota, storage, 2, 3, size, crc), "start staging");
    check(!ota_begin(&ota, storage, 2, 4, size, crc), "reject overlapping session");
    check(!ota_stage(&ota, 1, image, 3), "reject out-of-order data");
    check(!ota_stage(&ota, 0, image, size + 1), "reject oversized data");
    check(ota_stage(&ota, 0, image, 3), "stage first chunk");
    check(!ota_finish(&ota), "reject incomplete image");
    check(ota_stage(&ota, 0, image, 3), "accept matching retransmission");
    check(!ota_stage(&ota, 0, image + 1, 3), "reject conflicting retransmission");
    check(ota_stage(&ota, 3, image + 3, size - 3), "stage remaining bytes");
    flash[0] ^= 1u;
    check(!ota_finish(&ota) && !ota.ready, "detect corruption from storage readback");
    check(ota_begin(&ota, storage, 2, 3, size, crc), "restart after failure");
    check(ota_stage(&ota, 0, image, size), "stage full image");
    check(ota_finish(&ota) && ota.ready, "verify standard CRC vector");
    return EXIT_SUCCESS;
}
