#include "web_stream.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_http_server.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

static const char *TAG = "web_stream";

#define STREAM_PORT  81
#define KEEPALIVE_US 1000000   // reenvia o último quadro para detectar cliente desconectado

// Último quadro, compartilhado entre a task UDP e a task do servidor.
static SemaphoreHandle_t mutex;
static SemaphoreHandle_t frame_ready_sem;
static uint8_t *frame;
static size_t frame_len, frame_cap;
static uint32_t frame_seq;
static face_result_t frame_face;

// Aumenta o buffer se necessário (usa PSRAM se houver).
static bool reserve(uint8_t **buf, size_t *cap, size_t need)
{
    if (need <= *cap) return true;
    uint8_t *p = (uint8_t *)heap_caps_realloc_prefer(
        *buf, need, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_8BIT);
    if (p == NULL) return false;
    *buf = p;
    *cap = need;
    return true;
}

void web_stream_publish(const uint8_t *jpeg, size_t size, const face_result_t &face)
{
    if (mutex == NULL) return;
    bool updated = false;
    xSemaphoreTake(mutex, portMAX_DELAY);
    if (reserve(&frame, &frame_cap, size)) {
        memcpy(frame, jpeg, size);
        frame_len = size;
        frame_face = face;
        frame_seq++;
        updated = true;
    }
    xSemaphoreGive(mutex);

    if (updated && frame_ready_sem != NULL) {
        xSemaphoreGive(frame_ready_sem);
    }
}

static esp_err_t index_handler(httpd_req_t *req)
{
    static const char page[] = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 stream</title></head>
<body style="margin:0;background:#111;color:#eee;font-family:sans-serif;text-align:center">
<h3>Stream recebido via UDP</h3>
<canvas id="c" style="width:100%;max-width:640px"></canvas>
<p id="info">Aguardando quadros...</p>
<script>
const canvas = document.getElementById('c'), g = canvas.getContext('2d');
const info = document.getElementById('info');

function cross(x, y, color) {
  g.strokeStyle = color; g.beginPath();
  g.moveTo(x - 8, y); g.lineTo(x + 8, y);
  g.moveTo(x, y - 8); g.lineTo(x, y + 8);
  g.stroke();
}

async function show(jpeg, box) {
  const img = await createImageBitmap(new Blob([jpeg], {type: 'image/jpeg'}));
  canvas.width = img.width; canvas.height = img.height;
  g.drawImage(img, 0, 0);
  g.lineWidth = 2;
  const cx0 = canvas.width / 2, cy0 = canvas.height / 2, db = 15;
  cross(cx0, cy0, 'yellow');               // alvo: IMG_W/2, IMG_H/2
  g.strokeRect(cx0 - db, cy0 - db, db * 2, db * 2); // zona morta: DEADBAND = 15
  const [x1, y1, x2, y2] = box;
  if (x1 < 0) { info.textContent = 'Nenhum rosto'; return; }
  const cx = Math.trunc((x1 + x2) / 2), cy = Math.trunc((y1 + y2) / 2);
  g.strokeStyle = 'lime';
  g.strokeRect(x1, y1, x2 - x1, y2 - y1);
  cross(cx, cy, 'red');
  info.textContent = `Centro (${cx}, ${cy}) | erro x=${cx - cx0} y=${cy - cy0}`;
}

async function run() {
  const res = await fetch(`http://${location.hostname}:81/stream`);
  const reader = res.body.getReader(), text = new TextDecoder();
  let buf = new Uint8Array(0);
  for (;;) {
    const {value, done} = await reader.read();
    if (done) return;
    const joined = new Uint8Array(buf.length + value.length);
    joined.set(buf); joined.set(value, buf.length);
    buf = joined;
    for (;;) {
      // procura o fim do cabecalho da parte (\r\n\r\n)
      const end = buf.findIndex((b, i) =>
        b === 13 && buf[i + 1] === 10 && buf[i + 2] === 13 && buf[i + 3] === 10);
      if (end < 0) break;
      const head = text.decode(buf.subarray(0, end));
      const len = Number(head.match(/Content-Length: (\d+)/)[1]);
      const start = end + 4;
      if (buf.length < start + len + 2) break;
      const box = head.match(/X-Face: ([-\d,]+)/)[1].split(',').map(Number);
      await show(buf.slice(start, start + len), box).catch(console.warn);
      buf = buf.slice(start + len + 2);
    }
  }
}

(async () => {
  for (;;) {
    await run().catch(console.warn);
    info.textContent = 'Reconectando...';
    await new Promise(r => setTimeout(r, 1000));
  }
})();
</script></body></html>)HTML";

    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, page, HTTPD_RESP_USE_STRLEN);
}

// MJPEG: uma resposta que nunca termina, com um JPEG por parte.
static esp_err_t stream_handler(httpd_req_t *req)
{
    uint8_t *copy = NULL;
    size_t cap = 0, len = 0;
    uint32_t last_seq = 0;
    int64_t last_send = 0;
    face_result_t face;
    esp_err_t res = httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=frame");
    // A página vem da porta 80 e lê o stream na 81 (outra origem).
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    while (res == ESP_OK) {
        bool is_new = false;

        // Só copia dentro do mutex; o envio (lento) fica fora.
        xSemaphoreTake(mutex, portMAX_DELAY);
        if (frame_seq != last_seq && reserve(&copy, &cap, frame_len)) {
            memcpy(copy, frame, frame_len);
            len = frame_len;
            face = frame_face;
            last_seq = frame_seq;
            is_new = true;
        }
        xSemaphoreGive(mutex);

        if (len == 0 || (!is_new && esp_timer_get_time() - last_send < KEEPALIVE_US)) {
            if (frame_ready_sem != NULL) {
                xSemaphoreTake(frame_ready_sem, pdMS_TO_TICKS(200));
            } else {
                vTaskDelay(pdMS_TO_TICKS(20));
            }
            continue;
        }

        char header[160];
        int n = snprintf(header, sizeof(header),
                         "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n"
                         "X-Face: %d,%d,%d,%d\r\n\r\n",
                         (unsigned)len, face.x1, face.y1, face.x2, face.y2);

        res = httpd_resp_send_chunk(req, header, n);
        if (res == ESP_OK) res = httpd_resp_send_chunk(req, (const char *)copy, len);
        if (res == ESP_OK) res = httpd_resp_send_chunk(req, "\r\n", 2);
        last_send = esp_timer_get_time();
    }

    free(copy);
    ESP_LOGI(TAG, "Cliente do stream desconectado");
    return res;
}

static void start_server(uint16_t port, uint16_t ctrl_port, int sockets, size_t stack_size,
                         const char *uri, esp_err_t (*handler)(httpd_req_t *))
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = port;
    config.ctrl_port = ctrl_port;
    config.max_open_sockets = sockets;
    config.lru_purge_enable = true;
    config.core_id = 0;
    config.task_priority = 4;
    config.stack_size = stack_size;

    httpd_handle_t server = NULL;
    ESP_ERROR_CHECK(httpd_start(&server, &config));

    httpd_uri_t route = {};
    route.uri = uri;
    route.method = HTTP_GET;
    route.handler = handler;
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &route));
}

void web_stream_init(void)
{
    mutex = xSemaphoreCreateMutex();
    frame_ready_sem = xSemaphoreCreateBinary();
    configASSERT(mutex);
    configASSERT(frame_ready_sem);

    // Dois servidores no Core 0: o stream prende a task do seu servidor enquanto durar.
    start_server(80, 32768, 2, 4096, "/", index_handler);
    start_server(STREAM_PORT, 32769, 1, 6144, "/stream", stream_handler);

    ESP_LOGI(TAG, "Web stream iniciado no Core 0 (abra http://192.168.4.2 no navegador)");
}
