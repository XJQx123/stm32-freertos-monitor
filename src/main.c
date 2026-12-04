#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STAGING_CAPACITY = 256 };

typedef struct {
    uint8_t storage[STAGING_CAPACITY];
    size_t expected;
    size_t written;
    uint32_t expected_crc;
    bool active;
    bool ready;
} OtaSession;

static uint32_t crc32(const uint8_t *bytes, size_t size)
{
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            uint32_t mask = 0u - (crc & 1u);
            crc = (crc >> 1) ^ (UINT32_C(0xedb88320) & mask);
        }
    }
    return crc ^ UINT32_MAX;
}

static bool begin(OtaSession *session, uint32_t installed, uint32_t candidate,
                  size_t expected, uint32_t expected_crc)
{
    if (session->active || candidate <= installed || expected == 0 ||
        expected > sizeof session->storage) {
        return false;
    }
    *session = (OtaSession){.expected = expected, .expected_crc = expected_crc,
                            .active = true};
    return true;
}

static bool stage(OtaSession *session, size_t offset, const uint8_t *bytes, size_t size)
{
    if (!session->active || size == 0 || offset > session->written ||
        size > session->expected - offset) {
        return false;
    }
    if (offset < session->written) {
        return size <= session->written - offset &&
               memcmp(session->storage + offset, bytes, size) == 0;
    }
    memcpy(session->storage + offset, bytes, size);
    session->written += size;
    return true;
}

static bool finish(OtaSession *session)
{
    if (!session->active || session->written != session->expected) {
        return false;
    }
    session->active = false;
    session->ready = crc32(session->storage, session->written) == session->expected_crc;
    return session->ready;
}

static void check(bool condition, const char *scenario)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", scenario);
        exit(EXIT_FAILURE);
    }
    printf("PASS: %s\n", scenario);
}

int main(void)
{
    OtaSession session = {0};
    const uint8_t image[] = "123456789";
    size_t size = sizeof image - 1;
    uint32_t expected = UINT32_C(0xcbf43926);
    check(crc32(image, size) == expected, "CRC32 reference vector");
    check(!begin(&session, 2, 1, size, expected), "older version rejected");
    check(begin(&session, 2, 3, size, 0), "valid manifest accepted");
    check(!stage(&session, 2, image, 3), "out of order chunk rejected");
    check(!stage(&session, 0, image, size + 1), "oversized chunk rejected");
    check(stage(&session, 0, image, size), "firmware staged");
    check(!finish(&session) && !session.ready, "CRC mismatch blocked");

    check(begin(&session, 2, 3, size, expected), "retry after failed verification");
    check(stage(&session, 0, image, 4), "first chunk written");
    check(!finish(&session), "incomplete image cannot be finalized");
    check(stage(&session, 0, image, 4), "identical retransmission accepted");
    check(!stage(&session, 0, image + 1, 4), "conflicting retransmission rejected");
    check(stage(&session, 4, image + 4, size - 4), "remaining bytes written");
    check(finish(&session) && session.ready, "verified image ready for bootloader");
    return EXIT_SUCCESS;
}
