#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <esp_camera.h>
#include "camConfig.h"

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
  /*TESTE COM WEB SERVER
  server.handleClient();
  */


}
