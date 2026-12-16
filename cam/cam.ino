#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <esp_camera.h>
#include "camConfig.h"
#include "udpConfig.h"
#include "capture.h"
#include "queue.h"
#include "ota.h"

/*TESTE COM WEB SERVER

#include <WiFi.h>
#include <WebServer.h>

WebServer server(80);


void handleCapture() {
    camera_fb_t *fb = esp_camera_fb_get();

    if (!fb) {
        server.send(500, "text/plain", "Falha na captura");
        return;
    }

    server.setContentLength(fb->len);
    server.send(200, "image/jpeg", "");

    WiFiClient client = server.client();

    client.write(fb->buf, fb->len);

    esp_camera_fb_return(fb);
}
*/

void setup() {
  Serial.begin(115200);
  delay(500);

  // Inicia o SoftAP antes da câmera para evitar disputa durante o boot do Wi-Fi
  initSoftAP();
  initOtaServer();

  frame_queue = xQueueCreate(5, sizeof(camera_fb_t *));

  // Fixadas no Core 1 para deixar o Core 0 livre para a pilha Wi-Fi/SoftAP
  xTaskCreatePinnedToCore(vCapture, "camera", 4096, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(vUdpSend, "transmission", 8192, NULL, 1, NULL, 1);


  
  /*TESTE COM WEB SERVER
  WiFi.begin("GCNET - Leonardo", "13037815");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Falha ao iniciar a camera! erro: 0x%x", err);
    return;
  }
  
  server.on("/capture", HTTP_GET, handleCapture);
  server.begin();
  Serial.println(WiFi.localIP());
  */

}

void loop() {
  handleOtaClient();
  vTaskDelay(pdMS_TO_TICKS(10));
}
