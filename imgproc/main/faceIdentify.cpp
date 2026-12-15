#include "faceIdentify.h"
#include "human_face_detect.hpp"
#include "dl_image_jpeg.hpp"
#include "esp_heap_caps.h"

std::array<int, 2> faceIdentify(const uint8_t *jpeg_data, size_t jpeg_size) {

    static HumanFaceDetect detect;   // cria uma vez só

    std::array<int, 2> face_center = {-1, -1};

    dl::image::jpeg_img_t img = {
        .data = (void *)jpeg_data,
        .data_len = jpeg_size,
    };

    auto img_decoded = dl::image::sw_decode_jpeg(img, dl::image::DL_IMAGE_PIX_TYPE_RGB888);
    if (img_decoded.data == NULL) {
        return face_center;          // JPEG inválido/corrompido
    }

    auto &results = detect.run(img_decoded);

    if (!results.empty()) {
        const auto &res = results.front();
        if (res.box.size() == 4) {
            face_center[0] = (res.box[0] + res.box[2]) / 2;
            face_center[1] = (res.box[1] + res.box[3]) / 2;
        }
    }

    heap_caps_free(img_decoded.data);
    return face_center;
}