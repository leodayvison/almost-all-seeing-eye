#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FRAGMENT_SIZE_BYTES 1200
#define REASSEMBLY_TIMEOUT_US 2000000
#define MAX_IMAGE_SIZE_BYTES (1024 * 1024) // 1 MB
#define SOCKET_TIMEOUT_MS 200
#define UDP_PORT 8889

typedef struct {
    uint32_t frame_id;
    uint16_t fragment_id;
    uint16_t total_fragments;
    uint32_t total_size;
} packet_header_t;

typedef enum {
    IDLE,
    RECEIVING
} reassembly_state_t;

typedef struct {
    uint8_t *buffer;
    bool *received;

    uint32_t frame_id;
    uint32_t total_size;

    uint16_t total_fragments;
    uint16_t received_count;

    int64_t last_activity_us;

    reassembly_state_t state;
} image_reassembly_t;

bool image_reassembly_init(image_reassembly_t *ctx, const packet_header_t *header);

bool image_reassembly_add(
    image_reassembly_t *ctx,
    const packet_header_t *header,
    const uint8_t *payload,
    size_t payload_size
);

bool image_reassembly_complete(const image_reassembly_t *ctx);

void image_reassembly_reset(image_reassembly_t *ctx);

bool image_reassembly_timeout(const image_reassembly_t *ctx);

void vUdpReceiveTask(void *pvParameters);