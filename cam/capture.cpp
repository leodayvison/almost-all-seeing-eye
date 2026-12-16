#include <Arduino.h>
#include <esp_camera.h>
#include <freertos/FreeRTOS.h>
#include "freertos/queue.h"
#include "camConfig.h"
#include "queue.h"
#include "ota.h"


void vCapture(void *pvParameters) {
  uint32_t frameID = 0;

  camera_config_t config = {
    .pin_pwdn = PWDN_GPIO_NUM,
    .pin_reset = RESET_GPIO_NUM,
    .pin_xclk = XCLK_GPIO_NUM,
    .pin_sccb_sda = SIOD_GPIO_NUM,
    .pin_sccb_scl = SIOC_GPIO_NUM,

    .pin_d7 = Y9_GPIO_NUM,
    .pin_d6 = Y8_GPIO_NUM,
    .pin_d5 = Y7_GPIO_NUM,
    .pin_d4 = Y6_GPIO_NUM,
    .pin_d3 = Y5_GPIO_NUM,
    .pin_d2 = Y4_GPIO_NUM,
    .pin_d1 = Y3_GPIO_NUM,
    .pin_d0 = Y2_GPIO_NUM,
    .pin_vsync = VSYNC_GPIO_NUM,
    .pin_href = HREF_GPIO_NUM,
    .pin_pclk = PCLK_GPIO_NUM,

    .xclk_freq_hz = 20000000,
    .ledc_timer = LEDC_TIMER_0,
    .ledc_channel = LEDC_CHANNEL_0,

    .pixel_format = PIXFORMAT_JPEG,
    .frame_size = FRAMESIZE_VGA,

    .jpeg_quality = 12,
    .fb_count = 1,
    .fb_location = CAMERA_FB_IN_PSRAM,
    .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
  };

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Falha ao iniciar a camera! erro: 0x%x\n", err);
    vTaskDelete(NULL);
    return;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s != NULL) {
    s->set_gain_ctrl(s, 1);                 // mantém AGC automático
    s->set_gainceiling(s, GAINCEILING_4X);  // eleva levemente o teto de ganho (padrão 2x -> 4x)
    s->set_exposure_ctrl(s, 1);             // mantém AEC automático
    s->set_aec2(s, 1);                      // ativa AEC DSP para melhorar exposição interna
    s->set_ae_level(s, 1);                  // compensação leve de exposição (+1, faixa -2..+2)
  }

  for(;;) {
    if (ota_in_progress) {
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }

    camera_fb_t *fb = esp_camera_fb_get();

    if (fb != NULL) {
      xQueueSend(frame_queue, &fb, portMAX_DELAY);
    } else {
      Serial.println("Falha na captura!");
      vTaskDelay(pdMS_TO_TICKS(100));
    }
  }
}