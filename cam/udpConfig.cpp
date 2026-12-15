#include <WiFi.h>
#include <stdio.h>
#include <errno.h>
#include <algorithm>
#include <sys/socket.h>  // socket(), bind(), recvfrom(), sendto()
#include <netinet/in.h>  // sockaddr_in, htons(), INADDR_ANY
#include <arpa/inet.h>   // inet_ntop(), inet_addr()
#include <unistd.h>     // close()
#include "udpConfig.h"
#include "queue.h"


static volatile uint32_t client_ip_addr = 0;

static void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
      Serial.println("Estação conectada ao Access Point!");
      break;

    case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:
      client_ip_addr = info.wifi_ap_staipassigned.ip.addr;
      Serial.print("IP atribuído à estação: ");
      Serial.println(IPAddress(client_ip_addr));
      break;

    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
      Serial.println("Estação desconectada do Access Point!");
      if (WiFi.softAPgetStationNum() == 0) {
        client_ip_addr = 0;
      }
      break;

    default:
      break;
  }
}

void initSoftAP(void) {
  const char* ssid = "AASE - Access Point";
  const char* pass = "123456789";

  WiFi.persistent(false);
  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_AP);
  WiFi.onEvent(onWiFiEvent);

  while (!WiFi.softAP(ssid, pass, 6, 0, 4)) {
    Serial.println("Ocorreu um erro ao iniciar o Access Point! Tentando novamente em 5 segundos");
    vTaskDelay(pdMS_TO_TICKS(5000));
  }
  WiFi.setTxPower(WIFI_POWER_15dBm);
  Serial.print("Access Point iniciado com sucesso! IP: ");
  Serial.println(WiFi.softAPIP());
}

void vUdpSend(void *pvParameters) {
  uint32_t frame_id = 0;
  const char* defaultDestIp = "192.168.4.2";
  unsigned int localPort = 8889;

  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd < 0) {
    Serial.printf("Erro ao criar socket UDP! errno=%d\n", errno);
    vTaskDelete(NULL);
    return;
  }

  struct sockaddr_in destAddr = {};
  destAddr.sin_family = AF_INET;
  destAddr.sin_port = htons(localPort);
  inet_pton(AF_INET, defaultDestIp, &destAddr.sin_addr);

  uint8_t imgpkg[sizeof(packet_header_t) + MAX_FRAGMENT_SIZE_BYTES];

  for(;;) {
    camera_fb_t *fb = NULL;

    if (xQueueReceive(frame_queue, &fb, portMAX_DELAY) != pdPASS || fb == NULL) {
      continue;
    }

    // Só transmite quando houver uma estação conectada e com IP atribuído
    uint32_t targetIp = client_ip_addr;
    if (WiFi.softAPgetStationNum() == 0 || targetIp == 0) {
      esp_camera_fb_return(fb);
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    destAddr.sin_addr.s_addr = targetIp;

    uint16_t totalFragments = (fb->len + MAX_FRAGMENT_SIZE_BYTES - 1) / MAX_FRAGMENT_SIZE_BYTES; // CÁLCULO DO TETO DA DIVISÃO

    for (uint16_t i = 0; i < totalFragments; i++) {
      size_t offset = (size_t)i * MAX_FRAGMENT_SIZE_BYTES;
      size_t remaining = fb->len - offset;
      uint8_t *payload = fb->buf + offset;
      size_t payloadSize = std::min(remaining, (size_t)MAX_FRAGMENT_SIZE_BYTES);

      packet_header_t head = {
        .frame_id = frame_id,
        .fragment_id = i,
        .total_fragments = totalFragments,
        .total_size = (uint32_t)fb->len,
      };

      size_t packetSize = sizeof(head) + payloadSize;
      memcpy(imgpkg, &head, sizeof(head));
      memcpy(imgpkg + sizeof(head), payload, payloadSize);

      ssize_t sent = sendto(fd, imgpkg, packetSize, 0, (struct sockaddr *)&destAddr, sizeof(destAddr));

      if (sent != (ssize_t)packetSize) {
        int err = errno;
        Serial.printf("Erro ao enviar fragmento %u/%u (errno=%d)\n", i, totalFragments, err);
        vTaskDelay(pdMS_TO_TICKS(10));
      } else {
        vTaskDelay(pdMS_TO_TICKS(2));
      }
    }

    frame_id++;
    esp_camera_fb_return(fb);
  }
}