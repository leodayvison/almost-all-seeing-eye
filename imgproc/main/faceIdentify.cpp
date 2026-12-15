#include "faceIdentify.h"
#include <array>
#include "human_face_detect.hpp"
#include "dl_image_jpeg.hpp"


std::array<int, 2> faceIdentify(const uint8_t *jpeg_data, size_t jpeg_size) {

    std::array<int, 2> face_center = {-1, -1};

    dl::image::jpeg_img_t img = {
        .data = (void *)jpeg_data,
        .data_len = jpeg_size,
    };

    auto img_decoded = dl::image::sw_decode_jpeg(img, dl::image::DL_IMAGE_PIX_TYPE_RGB888);

    HumanFaceDetect *detect = new HumanFaceDetect();
    auto &results = detect->run(img_decoded);

    if (!results.empty()) {
        const auto &res = results.front(); 
        if (res.box.size() == 4) {
            int left = res.box[0];
            int top = res.box[1];
            int right = res.box[2];
            int bottom = res.box[3];

            face_center[0] = (left + right) / 2; // Coordenada X
            face_center[1] = (top + bottom) / 2; // Coordenada Y
        }
    }
    return face_center;
}