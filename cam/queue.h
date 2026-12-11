#ifndef QUEUE_CAM_H
#define QUEUE_CAM_H

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

extern QueueHandle_t frame_queue;

void init_queues(void);

#endif