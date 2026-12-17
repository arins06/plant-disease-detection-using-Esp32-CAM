/*
  Plant disease camera - ESP32-CAM (AI-Thinker pinout; works with OV3660 and OV2640 sensors)

  What it does
    1. Streams live video:  http://<esp-ip>:81/stream   (the dashboard shows this directly)
    2. Every ~1.5 s asks the backend GET /command "should I capture?"
    3. When the answer is yes: takes a photo and POSTs the JPEG to /predict

  Arduino IDE setup
    - Board: "AI Thinker ESP32-CAM"   (Arduino-ESP32 core 3.x)
    - Tools > PSRAM: Enabled
    - Fill in the SETTINGS below, upload, open Serial Monitor at 115200 baud
    - If the compiler complains about pin_sccb_sda, rename it to pin_sscb_sda (older cores)
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "esp_camera.h"
#include "esp_http_server.h"
#include "esp_system.h"

// =========================== SETTINGS (edit these) ===========================
const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* BACKEND_URL   = "";  // no trailing slash
const char* API_KEY       = "";                                // same value as API_KEY on Render ("" = none)

const unsigned long POLL_INTERVAL_MS = 3000;
const framesize_t   FRAME_SIZE       = FRAMESIZE_VGA;  // 640x480 is plenty: the model uses 224x224
const int           JPEG_QUALITY     = 12;             // 10 = best quality ... 63 = worst
const bool          FLIP_VERTICAL    = true;           // OV3660 modules are usually upside-down; set false if yours is not
const bool          FLASH_ON_CAPTURE = false;          // use the white LED (GPIO 4) as a flash for the photo
// ============================================================================

// AI-Thinker ESP32-CAM pins
#define PWDN_GPIO_NUM   32
#define RESET_GPIO_NUM  -1
#define XCLK_GPIO_NUM    0
#define SIOD_GPIO_NUM   26
#define SIOC_GPIO_NUM   27
#define Y9_GPIO_NUM     35
#define Y8_GPIO_NUM     34
#define Y7_GPIO_NUM     39
#define Y6_GPIO_NUM     36
#define Y5_GPIO_NUM     21
#define Y4_GPIO_NUM     19
#define Y3_GPIO_NUM     18
#define Y2_GPIO_NUM      5
#define VSYNC_GPIO_NUM  25
#define HREF_GPIO_NUM   23
#define PCLK_GPIO_NUM   22
#define FLASH_GPIO_NUM   4

httpd_handle_t   streamHttpd = NULL;
unsigned long    lastPoll = 0;

// ------------------------------------------------------------------ camera
bool initCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk  = XCLK_GPIO_NUM;
  config.pin_pclk  = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href  = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn  = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size   = FRAME_SIZE;
  config.jpeg_quality = JPEG_QUALITY;

  if (psramFound()) {
    config.fb_count    = 2;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.grab_mode   = CAMERA_GRAB_LATEST;      // always give the newest frame
  } else {
    Serial.println("WARNING: no PSRAM found - using small frames. Enable PSRAM in Tools menu.");
    config.frame_size  = FRAMESIZE_QVGA;
    config.fb_count    = 1;
    config.fb_location = CAMERA_FB_IN_DRAM;
    config.grab_mode   = CAMERA_GRAB_WHEN_EMPTY;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    return false;
  }

  sensor_t* s = esp_camera_sensor_get();
  Serial.printf("Camera sensor PID: 0x%x %s\n", s->id.PID, s->id.PID == OV3660_PID ? "(OV3660)" : "");
  if (s->id.PID == OV3660_PID && FLIP_VERTICAL) {
    s->set_vflip(s, 1);
  }
  return true;
}

// ------------------------------------------------------------- live stream
#define PART_BOUNDARY "123456789000000000000987654321"
static const char* STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char* STREAM_BOUNDARY     = "\r\n--" PART_BOUNDARY "\r\n";
static const char* STREAM_PART         = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

static esp_err_t streamHandler(httpd_req_t* req) {
  esp_err_t res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) return res;
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  Serial.println("Stream viewer connected (only ONE viewer can watch at a time)");

  char partHeader[64];
  while (true) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) { res = ESP_FAIL; break; }

    size_t headerLen = snprintf(partHeader, sizeof(partHeader), STREAM_PART, (unsigned)fb->len);
    res = httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY));
    if (res == ESP_OK) res = httpd_resp_send_chunk(req, partHeader, headerLen);
    if (res == ESP_OK) res = httpd_resp_send_chunk(req, (const char*)fb->buf, fb->len);
    esp_camera_fb_return(fb);
    if (res != ESP_OK) break;          // the browser closed the stream
  }
  Serial.println("Stream viewer disconnected");
  return res;
}

void startStreamServer() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 81;
  httpd_uri_t streamUri = { "/stream", HTTP_GET, streamHandler, NULL };
  if (httpd_start(&streamHttpd, &cfg) == ESP_OK) {
    httpd_register_uri_handler(streamHttpd, &streamUri);
    Serial.printf("Live stream:  http://%s:81/stream\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("Could not start the stream server");
  }
}

// -------------------------------------------------------------------- wifi
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                // keeps the stream smooth
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("Connecting to %s", WIFI_SSID);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (millis() - start > 30000) {
      Serial.println("\nWi-Fi failed, restarting");
      ESP.restart();
    }
  }
  Serial.printf("\nConnected. IP address: %s\n", WiFi.localIP().toString().c_str());
}

// ----------------------------------------------------------------- backend
static void logNetworkState(const char* why) {
  Serial.printf("[net] %s | Wi-Fi %d dBm (better than -70 is good) | free heap %u | largest block %u\n",
                why, WiFi.RSSI(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
}

static void testBackendDns() {
  String host = String(BACKEND_URL);
  host.replace("https://", "");
  host.replace("http://", "");
  int slash = host.indexOf('/');
  if (slash >= 0) host = host.substring(0, slash);
  IPAddress ip;
  if (WiFi.hostByName(host.c_str(), ip)) {
    Serial.printf("[net] DNS ok: %s -> %s\n", host.c_str(), ip.toString().c_str());
  } else {
    Serial.printf("[net] DNS FAILED for %s (the Wi-Fi network cannot resolve names)\n", host.c_str());
  }
}

static void reportFailure(const char* what, int code, HTTPClient& http, WiFiClientSecure& secure) {
  char tlsError[100] = "";
  secure.lastError(tlsError, sizeof(tlsError));
  Serial.printf("%s failed: %s (code %d) | TLS: %s\n", what, http.errorToString(code).c_str(), code,
                strlen(tlsError) ? tlsError : "none");
  logNetworkState("after failure");
  testBackendDns();
}

// Every request uses a brand-new connection (slower, but avoids stale-connection problems).
static bool beginRequest(HTTPClient& http, WiFiClientSecure& secure, WiFiClient& plain, const char* path) {
  String url = String(BACKEND_URL) + path;
  bool ok = url.startsWith("https://") ? http.begin(secure, url) : http.begin(plain, url);
  http.setReuse(false);
  http.setConnectTimeout(15000);
  http.setTimeout(30000);              // Render free tier can need a while to wake up
  if (strlen(API_KEY) > 0) http.addHeader("X-API-Key", API_KEY);
  return ok;
}

// Returns true when the dashboard has asked for a capture.
bool checkCommand() {
  WiFiClientSecure secure;
  secure.setInsecure();                // demo only: skips certificate checking
  secure.setHandshakeTimeout(30);
  WiFiClient plain;
  HTTPClient http;
  if (!beginRequest(http, secure, plain, "/command")) {
    Serial.println("BACKEND_URL looks wrong");
    return false;
  }
  int code = http.GET();
  bool capture = false;
  if (code == 200) {
    String body = http.getString();
    body.replace(" ", "");
    capture = body.indexOf("\"capture\":true") >= 0;
  } else if (code == 401) {
    Serial.println("Backend says 401: API_KEY does not match the one set on Render");
  } else {
    reportFailure("GET /command", code, http, secure);
  }
  http.end();
  return capture;
}

void captureAndUpload() {
  Serial.println("Capture requested");
  if (FLASH_ON_CAPTURE) { digitalWrite(FLASH_GPIO_NUM, HIGH); delay(300); }

  camera_fb_t* fb = esp_camera_fb_get();       // discard one frame, it may be stale
  if (fb) esp_camera_fb_return(fb);
  fb = esp_camera_fb_get();

  if (FLASH_ON_CAPTURE) digitalWrite(FLASH_GPIO_NUM, LOW);
  if (!fb) { Serial.println("Camera capture failed"); return; }
  Serial.printf("Photo: %ux%u, %u bytes\n", fb->width, fb->height, (unsigned)fb->len);

  WiFiClientSecure secure;
  secure.setInsecure();
  secure.setHandshakeTimeout(30);
  WiFiClient plain;
  HTTPClient http;
  if (beginRequest(http, secure, plain, "/predict")) {
    http.addHeader("Content-Type", "image/jpeg");
    int code = http.POST(fb->buf, fb->len);
    if (code > 0) {
      Serial.printf("Upload HTTP %d: %s\n", code, http.getString().c_str());
    } else {
      reportFailure("POST /predict", code, http, secure);
    }
    http.end();
  }
  esp_camera_fb_return(fb);                    // only after the upload has finished
}

// ------------------------------------------------------------------- main
void setup() {
  Serial.begin(115200);
  Serial.println();
  esp_reset_reason_t why = esp_reset_reason();
  Serial.printf("Reset reason: %d%s\n", (int)why,
                why == ESP_RST_BROWNOUT ? "  <-- BROWNOUT: power supply too weak, use a good 5V 1A+ supply" : "");
  pinMode(FLASH_GPIO_NUM, OUTPUT);
  digitalWrite(FLASH_GPIO_NUM, LOW);

  if (!initCamera()) {
    Serial.println("Stopping: camera did not start. Check the ribbon cable and power (5V, 1A).");
    while (true) delay(1000);
  }
  connectWiFi();
  startStreamServer();
  Serial.printf("Backend: %s\n", BACKEND_URL);
  logNetworkState("startup");
  testBackendDns();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi lost, reconnecting");
    connectWiFi();
    return;
  }
  if (millis() - lastPoll >= POLL_INTERVAL_MS) {
    lastPoll = millis();
    if (checkCommand()) captureAndUpload();
  }
  delay(10);
}
