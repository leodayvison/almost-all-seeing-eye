#ifndef UDPCONF_H
#define UDPCONF_H

#define MAX_DATAGRAM_SIZE_BYTES 1200

#include <esp_camera.h>

// CONFIGURACAO DO SOCKET UDP MIL GRAU FILÉ ESSE COMENTÁRIO É DO LEO E NAO DA IA
const char* ssid = "AASE - Access Point";
const char* pass = "123456789";
unsigned int localPort = 8889;

typedef struct {
  uint32_t frame_id;
  uint16_t fragment_id;
  uint16_t total_fragments;
  uint16_t payload_size;
} packet_header_t;

typedef struct {
  packet_header_t header;
  uint8_t *payload;
  size_t payload_size;
} img_packet_t;

// TO-DO: TERMINAR DE CONSTRUIR O STRUCT DOS PARAMETROS DE ENVIO. DEVE TER O SOCKET DESTINATARIO E O FRAME BUFFER DA CAMERA
typedef struct {
  int sock;

} sender_params_t;

void udpPacketBuild(camera_fb_t *fb);
void vUdpSend(void *pvParameters);

#endif