#include <array>
#include <stdlib.h>
#include "face_tracker.h"
#include "driver/ledc.h"
#include "faceIdentify.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "frame_queue.h"
#include "web_stream.h"

#define PAN_GPIO   4
#define TILT_GPIO  5
#define IMG_W      640
#define IMG_H      480
#define KP         0.05f
#define DEADBAND   15
#define SIGN_PAN   (-1)
#define SIGN_TILT  (1)
#define PAN_MIN    0.0f
#define PAN_MAX    180.0f
#define TILT_MIN   0.0f
#define TILT_MAX   120.0f
#define PAN_INIT   90.0f
#define TILT_INIT  0.0f

static float pan = PAN_INIT, tilt = TILT_INIT;
static const char *TAG = "tracking";

static uint32_t angle_to_duty(float angle)
{
    if (angle < 0) angle = 0;
    if (angle > 180) angle = 180;
    uint32_t us = 500 + (uint32_t)(angle * 2000 / 180);
    return us * 16384 / 20000;
}

void servo_write(ledc_channel_t ch, float angle)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, angle_to_duty(angle));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
}

void servos_init(void)
{
    pan = PAN_INIT;
    tilt = TILT_INIT;

    ledc_timer_config_t t = {};
    t.speed_mode      = LEDC_LOW_SPEED_MODE;
    t.duty_resolution = LEDC_TIMER_14_BIT;
    t.timer_num       = LEDC_TIMER_0;
    t.freq_hz         = 50;
    t.clk_cfg         = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&t));

    ledc_channel_config_t c = {};
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.timer_sel  = LEDC_TIMER_0;
    c.hpoint     = 0;

    c.channel = LEDC_CHANNEL_0; c.gpio_num = PAN_GPIO;  c.duty = angle_to_duty(pan);  ESP_ERROR_CHECK(ledc_channel_config(&c));
    c.channel = LEDC_CHANNEL_1; c.gpio_num = TILT_GPIO; c.duty = angle_to_duty(tilt); ESP_ERROR_CHECK(ledc_channel_config(&c));

    servo_write(LEDC_CHANNEL_0, pan);
    servo_write(LEDC_CHANNEL_1, tilt);
}

static float clamp_angle(float a, float min_v, float max_v) {
    return a < min_v ? min_v : (a > max_v ? max_v : a);
}

void track(const int pos[2])
{
    int ex = pos[0] - IMG_W / 2;
    int ey = pos[1] - IMG_H / 2;

    if (abs(ex) > DEADBAND) pan  = clamp_angle(pan  + SIGN_PAN  * KP * ex, PAN_MIN, PAN_MAX);
    if (abs(ey) > DEADBAND) tilt = clamp_angle(tilt + SIGN_TILT * KP * ey, TILT_MIN, TILT_MAX);

    ESP_LOGI(TAG, "Tracking: ex=%d, ey=%d -> pan=%.1f, tilt=%.1f", ex, ey, pan, tilt);

    servo_write(LEDC_CHANNEL_0, pan);
    servo_write(LEDC_CHANNEL_1, tilt);
}

face_result_t face_tracker_update(const uint8_t *jpeg, size_t size)
{
    face_result_t face = faceIdentify(jpeg, size);
    if (face.x1 >= 0) {            // só move se tiver rosto
        const int center[2] = {(face.x1 + face.x2) / 2, (face.y1 + face.y2) / 2};
        track(center);
    }
    return face;
}

void vFaceProcessTask(void *pvParameters)
{
    ESP_LOGI(TAG, "Task de processamento facial iniciada no Core %d", xPortGetCoreID());
    frame_item_t frame = {};

    while (true) {
        if (!frame_queue_pop(&frame, portMAX_DELAY)) {
            continue;
        }

        face_result_t face = face_tracker_update(frame.data, frame.size);
        web_stream_publish(frame.data, frame.size, face);
        free(frame.data);

        // Cede 1 tick para o IDLE1 alimentar o Task Watchdog quando há stream contínuo
        vTaskDelay(1);
    }
}