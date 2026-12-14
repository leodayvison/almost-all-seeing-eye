#ifndef UDPCONF_H
#define UDPCONF_H

#define MAX_FRAGMENT_SIZE_BYTES 1200

#include <esp_camera.h>

// CONFIGURACAO DO SOCKET UDP MIL GRAU FILÉ ESSE COMENTÁRIO É DO LEO E NAO DA IA
extern const char* ssid;
extern const char* pass;
extern const char* destIp;
extern unsigned int localPort;

typedef struct {
  uint32_t frame_id;
  uint16_t fragment_id;
  uint16_t total_fragments;
  uint16_t payload_size;
} packet_header_t;


void vUdpSend(void *pvParameters);

#endif