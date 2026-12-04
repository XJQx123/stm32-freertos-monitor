#include "ota.h"
#include <string.h>

static uint32_t crc_update(uint32_t crc, const uint8_t *data, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ (UINT32_C(0xedb88320) & (0u - (crc & 1u)));
        }
    }
    return crc;
}

bool ota_begin(OtaSession *session, OtaStorage storage, uint32_t installed,
               uint32_t candidate, size_t size, uint32_t crc)
{
    if (session->active || !storage.erase || !storage.read || !storage.write ||
        !size || size > storage.capacity || candidate <= installed) {
        return false;
    }
    *session = (OtaSession){.storage = storage, .expected = size,
        .expected_crc = crc, .version = candidate};
    session->active = storage.erase(storage.context, size);
    return session->active;
}

bool ota_stage(OtaSession *session, size_t offset, const uint8_t *data, size_t length)
{
    if (!session->active || !data || !length || offset > session->written ||
        length > session->expected - offset) {
        return false;
    }
    OtaStorage storage = session->storage;
    if (offset < session->written) {
        uint8_t existing[64];
        if (length > session->written - offset) {
            return false;
        }
        while (length) {
            size_t count = length < sizeof existing ? length : sizeof existing;
            if (!storage.read(storage.context, offset, existing, count) ||
                memcmp(existing, data, count) != 0) {
                return false;
            }
            offset += count;
            data += count;
            length -= count;
        }
        return true;
    }
    if (!storage.write(storage.context, offset, data, length)) {
        session->active = false;
        return false;
    }
    session->written += length;
    return true;
}

bool ota_finish(OtaSession *session)
{
    if (!session->active || session->written != session->expected) {
        return false;
    }
    session->active = false;
    uint8_t buffer[128];
    uint32_t crc = UINT32_MAX;
    for (size_t offset = 0; offset < session->expected;) {
        size_t remaining = session->expected - offset;
        size_t count = remaining < sizeof buffer ? remaining : sizeof buffer;
        if (!session->storage.read(session->storage.context, offset, buffer, count)) {
            return false;
        }
        crc = crc_update(crc, buffer, count);
        offset += count;
    }
    session->ready = (crc ^ UINT32_MAX) == session->expected_crc;
    return session->ready;
}
