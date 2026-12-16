#pragma once

#include <array>
#include <cstdint>
#include <cstddef>

struct face_result_t {
    int x1 = -1, y1 = -1, x2 = -1, y2 = -1;
};

face_result_t faceIdentify(const uint8_t *jpeg_data, size_t jpeg_size);