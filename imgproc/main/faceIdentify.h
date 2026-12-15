#pragma once

#include <array>
#include <cstdint>
#include <cstddef>

std::array<int, 2> faceIdentify(const uint8_t *jpeg_data, size_t jpeg_size);

