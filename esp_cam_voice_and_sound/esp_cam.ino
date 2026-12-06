
#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <ESPmDNS.h>


String ssid;
String password;

bool staca = false;
bool kpav = false;

WebServer server(80);

const char* PYTHON_SERVER = "http://esp_cam.local:5000";

// AI Thinker ESP32-CAM pins
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22


// ================= CAMERA CAPTURE =================

void handleCapture() {

    camera_fb_t *fb = esp_camera_fb_get();

    if (!fb) {
        server.send(500, "text/plain", "Camera error");
        return;
    }

    WiFiClient client = server.client();

    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.setContentLength(fb->len);
    server.send(200, "image/jpeg", "");

    client.write(fb->buf, fb->len);

    esp_camera_fb_return(fb);
}




void handleRoot() {

    server.send(200, "text/html",
        "<html><body>"
        "<h2>ESP32-CAM</h2>"
        "<img id='cam' src='/capture' width='640'>"
        "<script>"
        "setInterval(()=>{"
        "document.getElementById('cam').src='/capture?t='+Date.now();"
        "},200);"
        "</script>"
        "</body></html>"
    );
}



void home1() {

    String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>WiFi Setup</title>

<style>
body {
    background: #181818;
    color: white;
    font-family: Arial;
    text-align: center;
    padding-top: 50px;
}

input {
    padding: 12px;
    width: 80%;
    max-width: 300px;
    border-radius: 8px;
    border: none;
}

button {
    padding: 12px 30px;
    background: #2196F3;
    color: white;
    border: none;
    border-radius: 8px;
}
</style>
</head>

<body>

<h2>ESP32-CAM</h2>
<h3>WiFi Configuration</h3>

<form action="/save" method="POST">

<input type="text"
name="ssid"
placeholder="WiFi SSID"
required>

<br><br>

<input type="password"
name="password"
placeholder="WiFi Password"
required>

<br><br>

<button type="submit">Connect</button>

</form>

</body>
</html>
)rawliteral";

    server.send(200, "text/html", html);
}



void save() {

    if (server.hasArg("ssid") &&
        server.hasArg("password")) {

        ssid = server.arg("ssid");
        password = server.arg("password");

        staca = true;

        server.send(200, "text/html",
            "<h2>WiFi credentials received!</h2>"
            "<p>ESP32 is connecting...</p>"
        );

        return;
    }

    server.send(400, "text/plain", "Error");
}



void connectWiFi() {

    Serial.println();
    Serial.println("Connecting to WiFi...");

    WiFi.softAPdisconnect(true);

    WiFi.mode(WIFI_STA);

    WiFi.begin(ssid.c_str(), password.c_str());

    int attempts = 0;

    while (WiFi.status() != WL_CONNECTED &&
           attempts < 30) {

        delay(500);
        Serial.print(".");
        attempts++;
    }

    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {

        Serial.println("WiFi CONNECTED!");

        Serial.print("Camera IP: ");
        Serial.println(WiFi.localIP());
        if (MDNS.begin("esp_cam")) {
    Serial.println("mDNS started: http://esp_cam.local");
} else {
    Serial.println("mDNS failed");
}

        kpav = true;
        staca = false;
    }

    else {

        Serial.println("WiFi connection FAILED");

        WiFi.disconnect(true);
        WiFi.mode(WIFI_AP);

        WiFi.softAP("esp_cam", "12345678");

        Serial.print("AP IP: ");
        Serial.println(WiFi.softAPIP());

        kpav = false;
        staca = false;
    }
}




void setup() {

    Serial.begin(115200);

    // Camera configuration

    camera_config_t config;

    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;

    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;

    config.pin_xclk = XCLK_GPIO_NUM;
    config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM;

    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;

    config.pin_pwdn = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;

    config.xclk_freq_hz = 20000000;
    config.pixel_format = PIXFORMAT_JPEG;

    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 10;
    config.fb_count = 2;
    config.grab_mode = CAMERA_GRAB_LATEST;
    config.fb_location = CAMERA_FB_IN_PSRAM;

    if (esp_camera_init(&config) != ESP_OK) {

        Serial.println("Camera init failed");
        return;
    }

    // Camera settings

    sensor_t *s = esp_camera_sensor_get();

    s->set_framesize(s, FRAMESIZE_VGA);
    s->set_quality(s, 10);
    s->set_brightness(s, 0);
    s->set_contrast(s, 0);
    s->set_saturation(s, 0);
    s->set_whitebal(s, 1);
    s->set_exposure_ctrl(s, 1);
    s->set_gain_ctrl(s, 1);


    // Start Access Point

    WiFi.mode(WIFI_AP);

    bool ok = WiFi.softAP("BMO", "12345678");

    Serial.println(ok ? "AP STARTED" : "AP FAILED");

    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());


    // HTTP routes

    server.on("/", HTTP_GET, []() {

        if (WiFi.status() == WL_CONNECTED) {
            handleRoot();
        } else {
            home1();
        }

    });

    server.on("/save", HTTP_POST, save);

    server.on("/capture", HTTP_GET, handleCapture);

    server.begin();

    Serial.println("HTTP server started");
}




void loop() {

    server.handleClient();

    if (staca && !kpav) {

        kpav = true;

        connectWiFi();
    }

}
