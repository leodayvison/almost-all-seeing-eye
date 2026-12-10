#include <cstdio>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "human_face_detect.hpp"
#include "dl_image_jpeg.hpp"

extern const uint8_t andre_jpg_start[] asm("_binary_andre_jpg_start");
extern const uint8_t andre_jpg_end[] asm("_binary_andre_jpg_end");
const char *TAG = "face_detect";

extern "C" void app_main(void)
{
    dl::image::jpeg_img_t img = {
        .data = (void *)andre_jpg_start,
        .data_len = (size_t)(andre_jpg_end - andre_jpg_start),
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

}
