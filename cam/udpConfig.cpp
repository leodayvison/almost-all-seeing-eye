#include <WiFi.h>
#include "udpConfig.h"
#include <sys/socket.h>  // socket(), bind(), recvfrom(), sendto()
#include <netinet/in.h>  // sockaddr_in, htons(), INADDR_ANY
#include <arpa/inet.h>   // inet_ntop(), inet_addr()
#include <unistd.h>     // close()

void udpPacketBuild(camera_fb_t *fb) {
  size_t payloadSize = fb->len;
  uint8_t packet[sizeof(packet_header_t) + payloadSize];
  
  


}

void vUdpSend(void *pvParameters) {
  

  for(;;) {
    
  }
}