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


void vUdpSend(void *pvParameters) {
  uint16_t frame_id = 0;
  const char* ssid = "AASE - Access Point";
  const char* pass = "123456789";
  const char* destIp = "192.168.0.165";
  unsigned int localPort = 8889;

  while (!WiFi.softAP(ssid, pass)) {
    Serial.println("Ocorreu um erro ao iniciar o Access Point! Tentando novamente em 5 segundos");
    vTaskDelay(pdMS_TO_TICKS(5000));
  }
  Serial.print("Access Point iniciado com sucesso! IP: ");
  Serial.println(WiFi.softAPIP());

  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  
  struct sockaddr_in destAddr = {};
  destAddr.sin_family = AF_INET;
  destAddr.sin_port = htons(localPort);
  inet_pton(AF_INET, destIp, &destAddr.sin_addr);
  
  for(;;) {
    camera_fb_t *fb;

    if (xQueueReceive(frame_queue, &fb, portMAX_DELAY) != pdPASS) {
      continue;

    }else{
      uint16_t totalFragments = (fb->len + MAX_FRAGMENT_SIZE_BYTES - 1) / MAX_FRAGMENT_SIZE_BYTES; // CÁLCULO DO TETO DA DIVISÃO (o C++ arredonda p baixo)

      for (int i=0; i<totalFragments; i++){

        size_t offset = i * MAX_FRAGMENT_SIZE_BYTES;
        size_t remaining = fb->len - offset;
        uint8_t *payload = fb->buf + offset;
        size_t payloadSize = std::min(remaining, (size_t)MAX_FRAGMENT_SIZE_BYTES);

        packet_header_t head = {
          .frame_id = frame_id,
          .fragment_id = (uint16_t)i,
          .total_fragments = totalFragments,
          .payload_size = (uint16_t)payloadSize,
        };

        
        uint8_t imgpkg[sizeof(packet_header_t) + MAX_FRAGMENT_SIZE_BYTES];

        memcpy(imgpkg, &head, sizeof(head));
        memcpy(imgpkg+sizeof(head), payload, payloadSize);

        ssize_t sent = sendto(fd, imgpkg, sizeof(imgpkg), 0, (struct sockaddr *)&destAddr, sizeof(destAddr));

        if (sent != sizeof(head) + payloadSize) {
          perror("Ocorreu um erro ao enviar o fragmento!");
        }
      }
      frame_id++;
      esp_camera_fb_return(fb);
    } 
  }
}