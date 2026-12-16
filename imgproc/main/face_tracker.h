#pragma once
#include <stdint.h>
#include <stddef.h>
#include "driver/ledc.h"

void servos_init(void);
void servo_write(ledc_channel_t ch, float angle);
void face_tracker_update(const uint8_t *jpeg, size_t size);