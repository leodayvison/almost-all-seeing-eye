#include <cstdio>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "face_tracker.h"
#include "human_face_detect.hpp"
#include "dl_image_jpeg.hpp"
#include "web_stream.h"

#include <lwip/sockets.h>
#include <lwip/netdb.h> //esse serve para resolver nomes de host em endereços IP
#include <string.h>
#include <unistd.h>
#include <errno.h>

#include "wifi.h"
#include "reassembly.h"
#include "frame_queue.h"

/*
extern const uint8_t andredepre_jpg_start[] asm("_binary_andredepre_jpg_start");
extern const uint8_t andredepre_jpg_end[] asm("_binary_andredepre_jpg_end");
const char *TAG = "face_detect";


static void udp_server_task(void *pvParameters) {
    char rx_buffer[128];
    char addr_str[128];
    int addr_family = AF_INET;
    int ip_protocol = 0;
    
    struct sockaddr_in local_addr = {};
    local_addr.sin_family = AF_INET;
    local_addr.sin_port = htons(UDP_PORT);
    local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    socklen_t socklen = sizeof(local_addr);


    int sock = socket(addr_family, SOCK_DGRAM, ip_protocol);
    while (sock < 0) {
        ESP_LOGE(TAG, "Unable to create socket: errno %d. trying again...", errno);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
    ESP_LOGI(TAG, "Socket created");

    int err = bind(sock, (struct sockaddr *)&local_addr, sizeof(local_addr));
    while (err < 0) {
        ESP_LOGE(TAG, "Socket unable to bind: errno %d. trying again...", errno);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
    ESP_LOGI(TAG, "Socket bound, port %d", UDP_PORT);

    
    while (1) {
        uint8_t *buffer = (uint8_t *)malloc(1024 * 1024); // POR FAVOR LEMBRAR DE DAR FREE NESSE BUFFER DEPOIS
        struct sockaddr_in source_addr;
        
        int len = recvfrom(sock, buffer, 1024 * 1024, 0, (struct sockaddr *)&local_addr, &socklen);

        if (len < 0) {
            ESP_LOGE(TAG, "recvfrom failed: errno %d", errno);
            continue;
        } else {
            ESP_LOGI(TAG, "Received %d bytes from %s", len, inet_ntoa(local_addr.sin_addr));
            dl::image::jpeg_img_t img = {
                .data = buffer,
                .data_len = (size_t)len,
            };
            
            auto img_decoded = dl::image::sw_decode_jpeg(img, dl::image::DL_IMAGE_PIX_TYPE_RGB888);

            HumanFaceDetect *detect = new HumanFaceDetect();

            auto &results = detect->run(img_decoded);
        }
        free(buffer);
    }
}
*/


extern "C" void app_main(void)
{
    /*
    dl::image::jpeg_img_t img = {
        .data = (void *)andredepre_jpg_start,
        .data_len = (size_t)(andredepre_jpg_end - andredepre_jpg_start),
    };
    
    auto img_decoded = dl::image::sw_decode_jpeg(img, dl::image::DL_IMAGE_PIX_TYPE_RGB888);

    HumanFaceDetect *detect = new HumanFaceDetect();

    auto &results = detect->run(img_decoded);


    for(const auto &res : results) {
        if (res.keypoint.size() > 0) {
            ESP_LOGI(TAG,
            "left_eye: [%d, %d], left_mouth: [%d, %d], nose: [%d, %d], right_eye: [%d, %d], right_mouth: [%d, %d]]",
            res.keypoint[0], res.keypoint[1],
            res.keypoint[2], res.keypoint[3],
            res.keypoint[4], res.keypoint[5],
            res.keypoint[6], res.keypoint[7],
            res.keypoint[8], res.keypoint[9]);
        }
    }
    delete detect;
    heap_caps_free(img_decoded.data);
    */
    frame_queue_init();
    servos_init();
    wifi_init_sta();

    // Task 1 (Core 0, prio 4): Servidor HTTP + stream MJPEG (esp_http_server)
    web_stream_init();

    // Task 2 (Core 0, prio 6): Recepção e remontagem de fragmentos UDP
    xTaskCreatePinnedToCore(vUdpReceiveTask, "vUdpReceiveTask", 6144, NULL, 6, NULL, 0);

    // Task 3 (Core 1, prio 5): Detecção facial + controle dos servos
    xTaskCreatePinnedToCore(vFaceProcessTask, "vFaceProcessTask", 16384, NULL, 5, NULL, 1);

}
