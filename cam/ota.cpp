#include <Arduino.h>
#include <WebServer.h>
#include <Update.h>
#include "ota.h"

volatile bool ota_in_progress = false;
static WebServer otaServer(80);

static const char OTA_PAGE_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>ESP-CAM OTA Update</title>
  <style>
    body{font-family:sans-serif;max-width:420px;margin:40px auto;padding:0 16px;background:#111;color:#eee}
    h2{margin-bottom:16px}
    input,button{width:100%;margin:10px 0;padding:10px;box-sizing:border-box;font-size:15px}
    button{background:#2a7ae2;color:#fff;border:0;border-radius:4px;cursor:pointer}
    button:disabled{background:#555;cursor:not-allowed}
    progress{width:100%;height:20px;margin-top:8px}
    #status{margin-top:12px;font-size:14px}
  </style>
</head>
<body>
  <h2>ESP-CAM Firmware OTA</h2>
  <form id="otaForm">
    <input type="file" id="firmware" name="firmware" accept=".bin" required>
    <button type="submit" id="btn">Enviar Firmware</button>
  </form>
  <progress id="bar" value="0" max="100"></progress>
  <div id="status">Selecione o arquivo .bin compilado.</div>
  <script>
    const form = document.getElementById('otaForm');
    const bar = document.getElementById('bar');
    const status = document.getElementById('status');
    const btn = document.getElementById('btn');
    form.addEventListener('submit', function(e) {
      e.preventDefault();
      const file = document.getElementById('firmware').files[0];
      if (!file) return;
      btn.disabled = true;
      const fd = new FormData();
      fd.append('firmware', file);
      const xhr = new XMLHttpRequest();
      xhr.open('POST', '/update', true);
      xhr.upload.onprogress = function(ev) {
        if (ev.lengthComputable) {
          const pct = Math.round((ev.loaded / ev.total) * 100);
          bar.value = pct;
          status.textContent = 'Enviando: ' + pct + '%';
        }
      };
      xhr.onload = function() {
        btn.disabled = false;
        status.textContent = xhr.responseText || ('Status: ' + xhr.status);
      };
      xhr.onerror = function() {
        btn.disabled = false;
        status.textContent = 'Erro na conexao durante o upload.';
      };
      xhr.send(fd);
    });
  </script>
</body>
</html>
)rawliteral";

void initOtaServer(void) {
  auto sendPage = []() {
    otaServer.send(200, "text/html", OTA_PAGE_HTML);
  };

  otaServer.on("/", HTTP_GET, sendPage);
  otaServer.on("/update", HTTP_GET, sendPage);

  otaServer.on(
    "/update",
    HTTP_POST,
    []() {
      otaServer.sendHeader("Connection", "close");
      if (!Update.hasError()) {
        otaServer.send(200, "text/plain", "Atualizacao concluida! Reiniciando ESP-CAM...");
        vTaskDelay(pdMS_TO_TICKS(500));
        ESP.restart();
      } else {
        ota_in_progress = false;
        otaServer.send(500, "text/plain", Update.errorString());
      }
    },
    []() {
      HTTPUpload &upload = otaServer.upload();
      if (upload.status == UPLOAD_FILE_START) {
        ota_in_progress = true;
        vTaskDelay(pdMS_TO_TICKS(50));
        Serial.printf("Iniciando OTA: %s\n", upload.filename.c_str());
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
          Update.printError(Serial);
          ota_in_progress = false;
        }
      } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
          Update.printError(Serial);
        }
      } else if (upload.status == UPLOAD_FILE_END) {
        if (Update.end(true)) {
          Serial.printf("OTA concluido (%u bytes)\n", (unsigned)upload.totalSize);
        } else {
          Update.printError(Serial);
          ota_in_progress = false;
        }
      } else if (upload.status == UPLOAD_FILE_ABORTED) {
        Update.abort();
        ota_in_progress = false;
        Serial.println("OTA abortado!");
      }
    }
  );

  otaServer.begin();
  Serial.println("Servidor OTA HTTP iniciado em http://192.168.4.1/update");
}

void handleOtaClient(void) {
  otaServer.handleClient();
}
