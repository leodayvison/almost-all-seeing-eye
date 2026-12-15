#pragma once
#include <stdint.h>
#include <stddef.h>

void servos_init(void);
void face_tracker_update(const uint8_t *jpeg, size_t size);