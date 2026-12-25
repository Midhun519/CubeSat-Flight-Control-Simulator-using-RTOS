#ifndef VIRTUAL_BUS_H
#define VIRTUAL_BUS_H

#include <stddef.h>
#include <stdint.h>
#include "protocol.h"

#define BUS_MAX_FRAMES 16

enum bus_status {
    BUS_OK = 0,
    BUS_EMPTY = 1,
    BUS_ERR_NULL = -1,
    BUS_ERR_TOO_LARGE = -2,
    BUS_ERR_FULL = -3,
    BUS_DROPPED_BY_FAULT = -4,
};

struct bus_fault_config {
    uint32_t drop_every_n;    /* 0 = disabled */
    uint32_t corrupt_every_n; /* 0 = disabled */
    uint32_t dup_every_n;     /* 0 = disabled */
    uint32_t delay_ms;        /* 0 = immediate delivery */
};

struct bus_stats {
    uint32_t tx_attempts;
    uint32_t rx_delivered;
    uint32_t dropped_by_fault;
    uint32_t dropped_queue_full;
    uint32_t corrupted_frames;
    uint32_t duplicated_frames;
};

struct bus_slot {
    uint8_t data[PROTO_MAX_FRAME_SIZE];
    size_t len;
    int64_t ready_ms;
    uint8_t valid;
};

struct virtual_bus {
    struct bus_slot slots[BUS_MAX_FRAMES];
    size_t head;
    size_t tail;
    size_t count;
    struct bus_fault_config faults;
    struct bus_stats stats;
};

void vbus_init(struct virtual_bus *bus);
void vbus_set_faults(struct virtual_bus *bus, const struct bus_fault_config *cfg);
int vbus_send(struct virtual_bus *bus, const uint8_t *frame, size_t len, int64_t now_ms);
int vbus_recv(struct virtual_bus *bus, uint8_t *out_frame, size_t out_cap,
              size_t *out_len, int64_t now_ms);

#endif /* VIRTUAL_BUS_H */
