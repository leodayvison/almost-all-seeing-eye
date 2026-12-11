#include <Arduino.h>
#include <esp_camera.h>
#include "queue.h"


QueueHandle_t frame_queue;

void init_queues(void)
{
    frame_queue = xQueueCreate(3, sizeof(camera_fb_t *));
}