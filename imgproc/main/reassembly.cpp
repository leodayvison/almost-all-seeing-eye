#include "esp_timer.h"
#include "reassembly.h"
#include "frame_queue.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include <errno.h>

#include <lwip/sockets.h>
#include <lwip/inet.h>
#include <string.h>
#include <unistd.h>

static const char *TAG = "reassembly";

bool image_reassembly_init(image_reassembly_t *ctx, const packet_header_t *header) {

    if (ctx == NULL || header == NULL) {
        return false;
    }

    if (ctx->state != IDLE) {
        ESP_LOGE(TAG, "Image reassembly already in progress");
        return false;
    }
    
    if (header->total_size == 0 ||
        header->total_size > MAX_IMAGE_SIZE_BYTES ||
        header->total_fragments == 0) {
        return false;
    }

    uint32_t expected_fragments =
        (header->total_size + MAX_FRAGMENT_SIZE_BYTES - 1)
        / MAX_FRAGMENT_SIZE_BYTES;

    if (header->total_fragments != expected_fragments) {
        return false;
    }


    ctx->buffer = (uint8_t *)heap_caps_malloc_prefer(
        header->total_size, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_8BIT);

    if (ctx->buffer == NULL) {
        return false;
    }

    ctx->received = (bool *)calloc(
        header->total_fragments,
        sizeof(bool)
    );

    if (ctx->received == NULL) {
        free(ctx->buffer);
        ctx->buffer = NULL;
        return false;
    }

    ctx->frame_id = header->frame_id;
    ctx->total_size = header->total_size;
    ctx->total_fragments = header->total_fragments;
    ctx->received_count = 0;

    ctx->last_activity_us = esp_timer_get_time();

    ctx->state = RECEIVING;

    ESP_LOGI(
        TAG,
        "Iniciando frame %lu (%lu bytes, %u fragmentos)",
        (unsigned long)ctx->frame_id,
        (unsigned long)ctx->total_size,
        (unsigned)ctx->total_fragments
    );

    return true;
}

bool image_reassembly_add(image_reassembly_t *ctx, const packet_header_t *header, 
                          const uint8_t *payload, size_t payload_size) {
                            
    if (ctx == NULL || header == NULL || payload == NULL) {
        return false;
    }

    if (ctx->state == RECEIVING && header->frame_id != ctx->frame_id) {
        if ((int32_t)(header->frame_id - ctx->frame_id) > 0) {
            image_reassembly_reset(ctx);
        } else {
            return false;
        }
    }
    // Se não existe imagem em andamento, inicia uma.
    if (ctx->state == IDLE) {
        if (!image_reassembly_init(ctx, header)) {
            return false;
        }
    }

    // Descarta pacotes pertencentes a outras imagens.
    if (header->frame_id != ctx->frame_id) {
        return false;
    }

    // Valida os metadados.
    if (header->total_size != ctx->total_size ||
        header->total_fragments != ctx->total_fragments) {
        return false;
    }

    // Verifica se o índice do fragmento é válido.
    if (header->fragment_id >= ctx->total_fragments) {
        return false;
    }

    // Calcula a posição do fragmento no buffer.
    size_t offset = header->fragment_id * MAX_FRAGMENT_SIZE_BYTES;

    if (offset >= ctx->total_size) {
        return false;
    }

    // Calcula quantos bytes esse fragmento deveria conter.
    size_t expected_size = ctx->total_size - offset;

    if (expected_size > MAX_FRAGMENT_SIZE_BYTES) {
        expected_size = MAX_FRAGMENT_SIZE_BYTES;
    }

    if (payload_size != expected_size) {
        return false;
    }

    // Ignora fragmentos duplicados.
    if (ctx->received[header->fragment_id]) {
        return false;
    }

    // Copia os dados para a posição correta.
    memcpy(
        ctx->buffer + offset,
        payload,
        payload_size
    );

    ctx->received[header->fragment_id] = true;
    ctx->received_count++;
    ctx->last_activity_us = esp_timer_get_time();

    return true;
}


bool image_reassembly_complete(const image_reassembly_t *ctx) {
    return ctx != NULL &&
           ctx->state == RECEIVING &&
           ctx->received_count == ctx->total_fragments;
}


void image_reassembly_reset(image_reassembly_t *ctx) {
    if (ctx == NULL) {
        return;
    }

    free(ctx->buffer);
    free(ctx->received);

    ctx->buffer = NULL;
    ctx->received = NULL;

    ctx->frame_id = 0;
    ctx->total_size = 0;

    ctx->total_fragments = 0;
    ctx->received_count = 0;

    ctx->last_activity_us = 0;

    ctx->state = IDLE;
}

bool image_reassembly_timeout(const image_reassembly_t *ctx) {
    if (ctx == NULL || ctx->state != RECEIVING) {
        return false;
    }

    return (esp_timer_get_time() - ctx->last_activity_us)
            > REASSEMBLY_TIMEOUT_US;
}


void vUdpReceiveTask(void *pvParameters)
{
    // Contexto único para reconstrução de imagens.
    image_reassembly_t ctx = {};

    // Cria o socket UDP.
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);

    if (sock < 0) {
        ESP_LOGE(TAG, "Erro ao criar socket: errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    // Configura timeout para recvfrom não bloquear indefinidamente.
    struct timeval timeout = {
        .tv_sec = 0,
        .tv_usec = SOCKET_TIMEOUT_MS * 1000
    };

    setsockopt(
        sock,
        SOL_SOCKET,
        SO_RCVTIMEO,
        &timeout,
        sizeof(timeout)
    );

    // Configura endereço local.
    struct sockaddr_in server_addr = {};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(UDP_PORT);
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(
        sock,
        (struct sockaddr *)&server_addr,
        sizeof(server_addr)
    ) < 0) {
        ESP_LOGE(TAG, "Erro no bind: errno %d", errno);
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Listener UDP iniciado na porta %d", UDP_PORT);

    // Buffer para receber cabeçalho + payload.
    uint8_t rx_packet[
        sizeof(packet_header_t) + MAX_FRAGMENT_SIZE_BYTES
    ];

    while (true) {

        struct sockaddr_in source_addr = {};
        socklen_t source_addr_len = sizeof(source_addr);

        int len = recvfrom(
            sock,
            rx_packet,
            sizeof(rx_packet),
            0,
            (struct sockaddr *)&source_addr,
            &source_addr_len
        );

        // Timeout ou erro no recebimento (ler errno antes de qualquer ESP_LOG).
        if (len < 0) {
            int err = errno;
            if (err == EAGAIN || err == EWOULDBLOCK) {
                // Não chegou pacote dentro do intervalo.
                if (image_reassembly_timeout(&ctx)) {
                    ESP_LOGW(
                        TAG,
                        "Frame %lu descartado por timeout (%u/%u fragmentos recebidos)",
                        (unsigned long)ctx.frame_id,
                        (unsigned)ctx.received_count,
                        (unsigned)ctx.total_fragments
                    );
                    image_reassembly_reset(&ctx);
                }

                continue;
            }

            ESP_LOGE(TAG, "Erro no recvfrom: errno %d", err);
            continue;
        }

        // O pacote precisa conter pelo menos o cabeçalho.
        if ((size_t)len < sizeof(packet_header_t)) {
            ESP_LOGW(TAG, "Datagrama muito curto descartado: %d bytes", len);
            continue;
        }

        // Extrai o cabeçalho sem depender do alinhamento do buffer.
        packet_header_t header;
        memcpy(&header, rx_packet, sizeof(header));

        const uint8_t *payload =
            rx_packet + sizeof(packet_header_t);

        size_t payload_size =
            len - sizeof(packet_header_t);

        // Se o frame atual expirou, libera o contexto antes
        // de tentar aceitar o pacote recém-chegado.
        if (image_reassembly_timeout(&ctx)) {
            ESP_LOGW(
                TAG,
                "Frame %lu descartado por timeout (%u/%u fragmentos recebidos)",
                (unsigned long)ctx.frame_id,
                (unsigned)ctx.received_count,
                (unsigned)ctx.total_fragments
            );
            image_reassembly_reset(&ctx);
        }

        // Validações básicas antes de chamar a reconstrução.
        if (payload_size > MAX_FRAGMENT_SIZE_BYTES ||
            header.total_size == 0 ||
            header.total_size > MAX_IMAGE_SIZE_BYTES ||
            header.total_fragments == 0 ||
            header.fragment_id >= header.total_fragments) {
            ESP_LOGW(
                TAG,
                "Cabeçalho inválido descartado (frame=%lu, total=%lu, frag=%u/%u, payload=%u)",
                (unsigned long)header.frame_id,
                (unsigned long)header.total_size,
                (unsigned)header.fragment_id,
                (unsigned)header.total_fragments,
                (unsigned)payload_size
            );
            continue;
        }

        // Tamanho esperado do payload para esse fragmento.
        size_t offset =
            (size_t)header.fragment_id * MAX_FRAGMENT_SIZE_BYTES;

        if (offset >= header.total_size) {
            ESP_LOGW(TAG, "Offset inválido descartado (frag=%u, offset=%u, total=%lu)",
                     (unsigned)header.fragment_id,
                     (unsigned)offset,
                     (unsigned long)header.total_size);
            continue;
        }

        size_t expected_size = header.total_size - offset;

        if (expected_size > MAX_FRAGMENT_SIZE_BYTES) {
            expected_size = MAX_FRAGMENT_SIZE_BYTES;
        }

        if (payload_size != expected_size) {
            ESP_LOGW(TAG, "Payload com tamanho inesperado (frag=%u, recebido=%u, esperado=%u)",
                     (unsigned)header.fragment_id,
                     (unsigned)payload_size,
                     (unsigned)expected_size);
            continue;
        }

        // Tenta armazenar o fragmento.
        if (!image_reassembly_add(
            &ctx,
            &header,
            payload,
            payload_size
        )) {
            continue;
        }

        // Verifica se todos os fragmentos chegaram.
        if (image_reassembly_complete(&ctx)) {

            ESP_LOGI(
                TAG,
                "Frame %lu reconstruído (%lu bytes)",
                (unsigned long)ctx.frame_id,
                (unsigned long)ctx.total_size
            );

            // Transfere o JPEG reconstruído para a task de processamento facial.
            frame_queue_push(ctx.buffer, ctx.total_size, ctx.frame_id);
            ctx.buffer = NULL;

            // Libera o contexto (apenas o bitmap received, pois buffer foi transferido).
            image_reassembly_reset(&ctx);
        }
    }
}