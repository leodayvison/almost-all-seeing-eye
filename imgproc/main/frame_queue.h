#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"

typedef struct {
    uint8_t *data;
    size_t size;
    uint32_t frame_id;
} frame_item_t;

void frame_queue_init(void);
void frame_queue_push(uint8_t *data, size_t size, uint32_t frame_id);
bool frame_queue_pop(frame_item_t *out, TickType_t timeout);
