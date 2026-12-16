#pragma once
#include <stdint.h>
#include <stddef.h>
#include "faceIdentify.h"

// Chamar depois do Wi-Fi conectado.
void web_stream_init(void);

// Guarda uma cópia do último JPEG recebido para o navegador.
void web_stream_publish(const uint8_t *jpeg, size_t size, const face_result_t &face);
