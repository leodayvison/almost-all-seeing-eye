#include "frame_queue.h"
#include <stdlib.h>
#include "freertos/semphr.h"

static SemaphoreHandle_t fq_mutex;
static SemaphoreHandle_t fq_ready_sem;
static frame_item_t pending_frame = {};
static bool has_pending = false;

void frame_queue_init(void)
{
    fq_mutex = xSemaphoreCreateMutex();
    fq_ready_sem = xSemaphoreCreateBinary();
    configASSERT(fq_mutex);
    configASSERT(fq_ready_sem);
}

void frame_queue_push(uint8_t *data, size_t size, uint32_t frame_id)
{
    if (fq_mutex == NULL || data == NULL) {
        free(data);
        return;
    }

    xSemaphoreTake(fq_mutex, portMAX_DELAY);
    if (has_pending) {
        free(pending_frame.data);
    }
    pending_frame.data = data;
    pending_frame.size = size;
    pending_frame.frame_id = frame_id;
    has_pending = true;
    xSemaphoreGive(fq_mutex);

    xSemaphoreGive(fq_ready_sem);
}

bool frame_queue_pop(frame_item_t *out, TickType_t timeout)
{
    if (fq_ready_sem == NULL || out == NULL) {
        return false;
    }

    if (xSemaphoreTake(fq_ready_sem, timeout) != pdTRUE) {
        return false;
    }

    xSemaphoreTake(fq_mutex, portMAX_DELAY);
    if (!has_pending) {
        xSemaphoreGive(fq_mutex);
        return false;
    }
    *out = pending_frame;
    pending_frame = {};
    has_pending = false;
    xSemaphoreGive(fq_mutex);

    return true;
}
