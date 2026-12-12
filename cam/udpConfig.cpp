#include <WiFi.h>
#include <sys/socket.h>  // socket(), bind(), recvfrom(), sendto()
#include <netinet/in.h>  // sockaddr_in, htons(), INADDR_ANY
#include <arpa/inet.h>   // inet_ntop(), inet_addr()
#include <unistd.h>     // close()
#include "udpConfig.h"
#include "queue.h"

void udpPacketBuild(camera_fb_t *fb, uint16_t frame_id) {
  uint16_t totalFragments = (fb->len + MAX_FRAGMENT_SIZE_BYTES - 1) / MAX_FRAGMENT_SIZE_BYTES; // CÁLCULO DO TETO DA DIVISÃO (o C++ arredonda p baixo)
  
  for(int i=0; i<(totalFragments-1);i++){
    // o pacote tem o tamanho maximo
    packet_header_t head = {
      .frame_id = frame_id,
      .fragment_id = i,
      .total_fragments = totalFragments,
      .payload_size = MAX_FRAGMENT_SIZE_BYTES,
    };
  }
  // o ultimo pacote pode nao ter o tamanho maximo
  
}

void vUdpSend(void *pvParameters) {
  

  for(;;) {
    
  }
}