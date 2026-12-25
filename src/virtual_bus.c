#include "virtual_bus.h"

#include <string.h>

static int enqueue_raw(struct virtual_bus *bus, const uint8_t *frame, size_t len, int64_t ready_ms)
{
    if (bus->count >= BUS_MAX_FRAMES) {
        bus->stats.dropped_queue_full++;
        return BUS_ERR_FULL;
    }

    struct bus_slot *slot = &bus->slots[bus->tail];
    memcpy(slot->data, frame, len);
    slot->len = len;
    slot->ready_ms = ready_ms;
    slot->valid = 1;

    bus->tail = (bus->tail + 1U) % BUS_MAX_FRAMES;
    bus->count++;
    return BUS_OK;
}

void vbus_init(struct virtual_bus *bus)
{
    if (bus == NULL) {
        return;
    }
    memset(bus, 0, sizeof(*bus));
}

void vbus_set_faults(struct virtual_bus *bus, const struct bus_fault_config *cfg)
{
    if (bus == NULL || cfg == NULL) {
        return;
    }
    bus->faults = *cfg;
}

int vbus_send(struct virtual_bus *bus, const uint8_t *frame, size_t len, int64_t now_ms)
{
    if (bus == NULL || frame == NULL) {
        return BUS_ERR_NULL;
    }
    if (len == 0 || len > PROTO_MAX_FRAME_SIZE) {
        return BUS_ERR_TOO_LARGE;
    }

    bus->stats.tx_attempts++;
    uint32_t n = bus->stats.tx_attempts;

    /* Controlled packet loss */
    if (bus->faults.drop_every_n > 0 && (n % bus->faults.drop_every_n) == 0U) {
        bus->stats.dropped_by_fault++;
        return BUS_DROPPED_BY_FAULT;
    }

    /* Copy to local buffer so corruption never mutates caller's frame */
    uint8_t tx_buf[PROTO_MAX_FRAME_SIZE];
    memcpy(tx_buf, frame, len);

    /* Controlled single-bit corruption inside header/payload/CRC area */
    if (bus->faults.corrupt_every_n > 0 && (n % bus->faults.corrupt_every_n) == 0U) {
        size_t idx = (len > 2U) ? (len - 3U) : 0U;
        tx_buf[idx] ^= 0x01U;
        bus->stats.corrupted_frames++;
    }

    int64_t ready_ms = now_ms + (int64_t)bus->faults.delay_ms;
    int ret = enqueue_raw(bus, tx_buf, len, ready_ms);
    if (ret != BUS_OK) {
        return ret;
    }

    /* Controlled duplicate delivery */
    if (bus->faults.dup_every_n > 0 && (n % bus->faults.dup_every_n) == 0U) {
        if (enqueue_raw(bus, tx_buf, len, ready_ms) == BUS_OK) {
            bus->stats.duplicated_frames++;
        }
    }

    return BUS_OK;
}

int vbus_recv(struct virtual_bus *bus, uint8_t *out_frame, size_t out_cap,
              size_t *out_len, int64_t now_ms)
{
    if (bus == NULL || out_frame == NULL || out_len == NULL) {
        return BUS_ERR_NULL;
    }
    if (bus->count == 0U) {
        return BUS_EMPTY;
    }

    struct bus_slot *slot = &bus->slots[bus->head];
    if (!slot->valid || now_ms < slot->ready_ms) {
        return BUS_EMPTY;
    }
    if (out_cap < slot->len) {
        return BUS_ERR_TOO_LARGE;
    }

    memcpy(out_frame, slot->data, slot->len);
    *out_len = slot->len;
    slot->valid = 0;

    bus->head = (bus->head + 1U) % BUS_MAX_FRAMES;
    bus->count--;
    bus->stats.rx_delivered++;
    return BUS_OK;
}
