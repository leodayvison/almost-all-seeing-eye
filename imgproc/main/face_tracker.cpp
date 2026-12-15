#include <array>
#include <stdlib.h>
#include "driver/ledc.h"
#include "faceIdentify.h"
#include "esp_log.h"

#define PAN_GPIO   4
#define TILT_GPIO  5
#define IMG_W      320
#define IMG_H      240
#define KP         0.05f
#define DEADBAND   5
#define SIGN_PAN   (-1)
#define SIGN_TILT  (-1)

static float pan = 90, tilt = 90;
static const char *TAG = "tracking";

static void servo_write(ledc_channel_t ch, float angle)
{
    if (angle < 0) angle = 0;
    if (angle > 180) angle = 180;
    uint32_t us = 500 + (uint32_t)(angle * 2000 / 180);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, us * 16384 / 20000);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, ch);
}

void servos_init(void)
{
    ledc_timer_config_t t = {};
    t.speed_mode      = LEDC_LOW_SPEED_MODE;
    t.duty_resolution = LEDC_TIMER_14_BIT;
    t.timer_num       = LEDC_TIMER_0;
    t.freq_hz         = 50;
    t.clk_cfg         = LEDC_AUTO_CLK;
    ledc_timer_config(&t);

    ledc_channel_config_t c = {};
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.timer_sel  = LEDC_TIMER_0;
    c.intr_type  = LEDC_INTR_DISABLE;
    c.duty       = 0;
    c.hpoint     = 0;

    c.channel = LEDC_CHANNEL_0; c.gpio_num = PAN_GPIO;  ledc_channel_config(&c);
    c.channel = LEDC_CHANNEL_1; c.gpio_num = TILT_GPIO; ledc_channel_config(&c);

    servo_write(LEDC_CHANNEL_0, pan);
    servo_write(LEDC_CHANNEL_1, tilt);
}

static float clamp180(float a) { return a < 0 ? 0 : (a > 180 ? 180 : a); }

void track(const int pos[2])
{
    ESP_LOGI(TAG, "Realizando tracking");

    int ex = pos[0] - IMG_W / 2;
    int ey = pos[1] - IMG_H / 2;

    if (abs(ex) > DEADBAND) pan  = clamp180(pan  + SIGN_PAN  * KP * ex);
    if (abs(ey) > DEADBAND) tilt = clamp180(tilt + SIGN_TILT * KP * ey);

    servo_write(LEDC_CHANNEL_0, pan);
    servo_write(LEDC_CHANNEL_1, tilt);
}

void face_tracker_update(const uint8_t *jpeg, size_t size)
{
    std::array<int, 2> c = faceIdentify(jpeg, size);
    if (c[0] < 0) return;          // se nao tiver rosto
    track(c.data());
}