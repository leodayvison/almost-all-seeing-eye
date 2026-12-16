#pragma once
#include <stdint.h>
#include <stddef.h>
#include "driver/ledc.h"
#include "faceIdentify.h"

void servos_init(void);
void servo_write(ledc_channel_t ch, float angle);
face_result_t face_tracker_update(const uint8_t *jpeg, size_t size);
void vFaceProcessTask(void *pvParameters);
