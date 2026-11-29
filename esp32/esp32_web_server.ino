#include <WiFi.h>
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

const char* SSID = "YOUR_SSID";
const char* PASS = "YPUR_PASSWORD";
const int BAUD = 115200;
const int LOG_MAX = 2000;

WebServer server(80);
String logBuf = "";
QueueHandle_t logQueue;
SemaphoreHandle_t logMutex;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(200);
  Serial.print("[WiFi] Try "); Serial.println(SSID);
  WiFi.begin(SSID, PASS);
  int t = 0;
  while (WiFi.status() != WL_CONNECTED && t < 15) { delay(500); Serial.print("."); t++; }
  if (WiFi.status() == WL_CONNECTED) { Serial.print(" OK IP:"); Serial.println(WiFi.localIP()); }
  else { Serial.println(" FAIL! Check 2.4G/WPA2"); }
}

void TaskUART(void *pv) {
  char c;
  while (1) {
    if (Serial2.available()) {
      c = Serial2.read();
      if (c == '\n') xQueueSend(logQueue, "<br>", 0);
      else if (c != '\r') xQueueSend(logQueue, &c, 0);
    } else { vTaskDelay(pdMS_TO_TICKS(5)); }
  }
}

void TaskLog(void *pv) {
  char c;
  while (1) {
    if (xQueueReceive(logQueue, &c, portMAX_DELAY) == pdPASS) {
      xSemaphoreTake(logMutex, portMAX_DELAY);
      logBuf += c;
      if (logBuf.length() > LOG_MAX) logBuf = logBuf.substring(logBuf.length() - LOG_MAX);
      xSemaphoreGive(logMutex);
    }
  }
}

void setup() {
  Serial.begin(BAUD);
  Serial2.begin(BAUD, SERIAL_8N1, 16, 17);
  Serial.println("Start RTOS");
  logQueue = xQueueCreate(512, sizeof(char));
  logMutex = xSemaphoreCreateMutex();
  connectWiFi();
  
  server.on("/", HTTP_GET, []() {
    String h = "<!DOCTYPE html><html><head><meta charset='utf-8'><meta http-equiv='refresh' content='2'><style>body{background:#1a1a2e;color:#eee;font-family:monospace;padding:12px}#log{background:#16213e;padding:8px;border-radius:8px;white-space:pre-wrap}</style></head><body><h2>STM32->ESP32</h2><div id='log'>";
    xSemaphoreTake(logMutex, portMAX_DELAY);
    h += logBuf;
    xSemaphoreGive(logMutex);
    h += "</div><br><a href=' '>Clear</a ></body></html>";
    server.send(200, "text/html", h);
  });
  
  server.on("/clr", HTTP_GET, []() {
    xSemaphoreTake(logMutex, portMAX_DELAY); logBuf = ""; xSemaphoreGive(logMutex);
    server.sendHeader("Location", "/"); server.send(302, "text/plain", "");
  });
  
  server.begin();
  xTaskCreatePinnedToCore(TaskUART, "UART", 4096, NULL, 2, NULL, 0);
  xTaskCreatePinnedToCore(TaskLog, "Log", 4096, NULL, 1, NULL, 1);
}

void loop() {
  server.handleClient();
  vTaskDelay(pdMS_TO_TICKS(10));
  static uint32_t last = 0;
  if (millis() - last > 10000) {
    last = millis();
    if (WiFi.status() != WL_CONNECTED) { Serial.println("[WiFi] Reconn"); connectWiFi(); }
  }
}
