#include "faceIdentify.h"
#include "human_face_detect.hpp"
#include "dl_image_jpeg.hpp"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "faceIdentify";

std::array<int, 2> faceIdentify(const uint8_t *jpeg_data, size_t jpeg_size) {

    static HumanFaceDetect detect;   // cria uma vez só

    std::array<int, 2> face_center = {-1, -1};

    dl::image::jpeg_img_t img = {
        .data = (void *)jpeg_data,
        .data_len = jpeg_size,
    };

    int64_t t_decode_start = esp_timer_get_time();
    auto img_decoded = dl::image::sw_decode_jpeg(img, dl::image::DL_IMAGE_PIX_TYPE_RGB888);
    int64_t decode_ms = (esp_timer_get_time() - t_decode_start) / 1000;

    if (img_decoded.data == NULL) {
        ESP_LOGE(
            TAG,
            "Falha ao decodificar JPEG (%u bytes, inicio=%02X %02X)",
            (unsigned)jpeg_size,
            jpeg_size >= 2 ? jpeg_data[0] : 0,
            jpeg_size >= 2 ? jpeg_data[1] : 0
        );
        return face_center;          // JPEG inválido/corrompido
    }

    const uint8_t *rgb = (const uint8_t *)img_decoded.data;
    size_t total_pixels = (size_t)img_decoded.width * (size_t)img_decoded.height;
    uint64_t brightness_sum = 0;
    size_t sample_count = 0;
    for (size_t i = 0; i < total_pixels; i += 64) {
        size_t idx = i * 3;
        brightness_sum += ((uint32_t)rgb[idx] + (uint32_t)rgb[idx + 1] + (uint32_t)rgb[idx + 2]) / 3;
        sample_count++;
    }
    uint32_t avg_brightness = sample_count > 0 ? (uint32_t)(brightness_sum / sample_count) : 0;

    int64_t t_infer_start = esp_timer_get_time();
    auto &results = detect.run(img_decoded);
    int64_t infer_ms = (esp_timer_get_time() - t_infer_start) / 1000;

    ESP_LOGI(
        TAG,
        "Img %ux%u | brilho=%u | decode=%lldms | infer=%lldms | rostos=%u",
        (unsigned)img_decoded.width,
        (unsigned)img_decoded.height,
        (unsigned)avg_brightness,
        (long long)decode_ms,
        (long long)infer_ms,
        (unsigned)results.size()
    );

    if (!results.empty()) {
        const auto &res = results.front();
        if (res.box.size() == 4) {
            face_center[0] = (res.box[0] + res.box[2]) / 2;
            face_center[1] = (res.box[1] + res.box[3]) / 2;
            ESP_LOGI(
                TAG,
                "Melhor deteccao: score=%.2f, box=[%d, %d, %d, %d], centro=[%d, %d]",
                res.score,
                res.box[0],
                res.box[1],
                res.box[2],
                res.box[3],
                face_center[0],
                face_center[1]
            );
        }
    }

    heap_caps_free(img_decoded.data);
    return face_center;
}