#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <driver/i2s.h>
#include <math.h>
#include "esp_system.h"
#include <ESPmDNS.h>

String ssid;
String password;

bool staca = false;
bool kpav = false;
bool din_and_mik = false;
bool tracking_mode = false; // Режим слежения за объектом
volatile bool stopMusicRequested = false;
bool recordingBusy = false;

const char* PYTHON_SERVER = "http://friki.local:5000/audio";
const char* COMMANDS_SERVER = "http://friki.local:5000/commands";

WebServer server(80);

bool playWavFromHTTP(WiFiClient& client, int contentLength);

#define AIN1 5
#define AIN2 6
#define BIN1 7
#define BIN2 8   


#define PWMA 3   
#define pwmb 4  


#define PWM_FREQ 1000 
#define PWM_RESOLUTION 8

#define MIC_I2S_PORT I2S_NUM_0
#define OUT_I2S_PORT I2S_NUM_1

#define I2S_DOUT 42
#define I2S_BCLK 41
#define I2S_LRC  40


#define I2S_SCK 36
#define I2S_WS  37
#define I2S_SD  10

#define SAMPLE_RATE 16000

// Записываем по 2 секунды
#define PART_SECONDS 2

// Всего 4 части = 8 секунд
#define TOTAL_PARTS 4

#define SAMPLES_PER_PART (SAMPLE_RATE * PART_SECONDS)
#define BUFFER_SAMPLES 512


// =====================================================
// WAV HEADER
// =====================================================

void writeWavHeader(uint8_t* header, uint32_t dataSize)
{
    uint32_t fileSize = dataSize + 36;
    uint32_t fmtSize = 16;
    uint16_t audioFormat = 1;
    uint16_t channels = 1;
    uint32_t sampleRate = SAMPLE_RATE;
    uint32_t byteRate = SAMPLE_RATE * 2;
    uint16_t blockAlign = 2;
    uint16_t bitsPerSample = 16;

    memcpy(header + 0, "RIFF", 4);
    memcpy(header + 4, &fileSize, 4);
    memcpy(header + 8, "WAVE", 4);
    memcpy(header + 12, "fmt ", 4);
    memcpy(header + 16, &fmtSize, 4);
    memcpy(header + 20, &audioFormat, 2);
    memcpy(header + 22, &channels, 2);
    memcpy(header + 24, &sampleRate, 4);
    memcpy(header + 28, &byteRate, 4);
    memcpy(header + 32, &blockAlign, 2);
    memcpy(header + 34, &bitsPerSample, 2);
    memcpy(header + 36, "data", 4);
    memcpy(header + 40, &dataSize, 4);
}


// =====================================================
// I2S SETUP
// =====================================================

void setupI2S()
{
    i2s_config_t config = {};
    config.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
    config.sample_rate = SAMPLE_RATE;
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
    config.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
    config.communication_format = I2S_COMM_FORMAT_I2S;
    config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    config.dma_buf_count = 8;
    config.dma_buf_len = 256;
    config.use_apll = false;
    config.tx_desc_auto_clear = false;
    config.fixed_mclk = 0;

    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = I2S_SCK;
    pins.ws_io_num = I2S_WS;
    pins.data_out_num = I2S_PIN_NO_CHANGE;
    pins.data_in_num = I2S_SD;

    esp_err_t result = i2s_driver_install(MIC_I2S_PORT, &config, 0, NULL);
    if (result != ESP_OK) {
        Serial.println("I2S DRIVER ERROR");
        return;
    }

    result = i2s_set_pin(MIC_I2S_PORT, &pins);
    if (result != ESP_OK) {
        Serial.println("I2S PIN ERROR");
        return;
    }

    i2s_zero_dma_buffer(MIC_I2S_PORT);
    Serial.println("INMP441 READY");
}


// =====================================================
// RECORD ONE 2-SECOND PART
// =====================================================

bool recordPart(uint8_t* output)
{
    int32_t samples[BUFFER_SAMPLES];
    size_t bytesRead;
    int recorded = 0;
    size_t position = 44;

    i2s_zero_dma_buffer(MIC_I2S_PORT);

    while (recorded < SAMPLES_PER_PART)
    {
        esp_err_t result = i2s_read(
            MIC_I2S_PORT,
            samples,
            sizeof(samples),
            &bytesRead,
            portMAX_DELAY
        );

        if (result != ESP_OK)
        {
            Serial.println("I2S READ ERROR");
            return false;
        }

        int count = bytesRead / sizeof(int32_t);

        if (recorded + count > SAMPLES_PER_PART)
        {
            count = SAMPLES_PER_PART - recorded;
        }

        for (int i = 0; i < count; i++)
        {
            int16_t sample = (int16_t)(samples[i] >> 16);
            memcpy(output + position, &sample, 2);
            position += 2;
        }

        recorded += count;
        Serial.printf("\r%d%%", recorded * 100 / SAMPLES_PER_PART);
    }

    Serial.println();
    return true;
}


void stop() {
    // Выключаем ШИМ (скорость 0)
    Serial.println("stoppp");
    ledcWrite(PWMA, 0);
    ledcWrite(pwmb, 0);
    
    // Торможение моторов (coast / free run)
    digitalWrite(AIN1, LOW);
    digitalWrite(AIN2, LOW);
    digitalWrite(BIN1, LOW);
    digitalWrite(BIN2, LOW);
}

void left() {
    Serial.println("lef");
    digitalWrite(AIN1, HIGH);
    digitalWrite(AIN2, LOW);
    
    digitalWrite(BIN1, LOW);
    digitalWrite(BIN2, HIGH);

    // Установка скорости через пины PWM
    ledcWrite(PWMA, 128);
    ledcWrite(pwmb, 200);
}

void right() {
    // Направление в другую сторону
    Serial.println("rig");
    digitalWrite(AIN1, LOW);
    digitalWrite(AIN2, HIGH);
    
    digitalWrite(BIN1, HIGH);
    digitalWrite(BIN2, LOW);

    // Установка скорости через пины PWM
    ledcWrite(PWMA, 200);
    ledcWrite(pwmb, 128);
}

void st() {
    // Движение прямо (оба мотора вперёд)
    Serial.println("stttt");
    digitalWrite(AIN1, HIGH);
    digitalWrite(AIN2, LOW);
    
    digitalWrite(BIN1, HIGH);
    digitalWrite(BIN2, LOW);

    // Одинаковая скорость для движения прямо
    ledcWrite(PWMA, 200);
    ledcWrite(pwmb, 200);
}

// =====================================================
// SEND ONE PART TO PYTHON
// =====================================================

bool sendPart(uint8_t* wav, size_t wavSize, int partNumber)
{
    if (WiFi.status() != WL_CONNECTED)
    {
        Serial.println("WIFI NOT CONNECTED");
        return false;
    }
    
    HTTPClient http;
    String url = String(PYTHON_SERVER) + "?part=" + String(partNumber);
    
    
    const char* headerKeys[] = {"Content-Type"};
    http.collectHeaders(headerKeys, 1);
    
    http.begin(url);
    
    Serial.print("Sending part ");
    Serial.println(partNumber);

    
    http.addHeader("Content-Type", "audio/wav");
    http.setTimeout(120000);

    int response = http.POST(wav, wavSize);
    Serial.print("HTTP: ");
    Serial.println(response);

    if (response >= 200 && response < 300)
    {
        if (partNumber != 4)
        {
            Serial.print("Part ");
            Serial.print(partNumber);
            Serial.println(" sent successfully");
            http.end();
            return true;
        }

        Serial.println();
        Serial.println("==========================");
        Serial.println("PART 4 RECEIVED");

        String contentType = http.header("Content-Type");

        // Если сервер прислал текстовую команду ("go" или "stop")
        if (contentType.indexOf("text/") != -1)
        {
            String textResponse = http.getString();
            textResponse.trim();
            Serial.print("Text response: ");
            Serial.println(textResponse);

            if (textResponse == "go")
            {
                Serial.println("🤖 TRACKING STARTED (GO)");
                tracking_mode = true;
            }
            else if (textResponse == "stop")
            {
                Serial.println("🛑 TRACKING STOPPED");
                tracking_mode = false;
                stop();
            }
        }
        else // Если пришел аудиофайл (WAV)
        {
            WiFiClient* stream = http.getStreamPtr();
            int contentLength = http.getSize();

            Serial.print("HTTP response size: ");
            Serial.println(contentLength);

            bool played = playWavFromHTTP(*stream, contentLength);
            if (played) {
                Serial.println("✅ PLAYBACK OK");
            } else {
                Serial.println("❌ PLAYBACK FAILED");
            }
        }

        http.end();
        Serial.println("RESPONSE FINISHED");
        return true;
    }

    Serial.print("HTTP ERROR: ");
    Serial.println(response);
    http.end();
    return false;
}


// =====================================================
// RECORD ALL 4 PARTS
// =====================================================

void recordAndSend()
{
    Serial.println();
    Serial.println("==========================");
    Serial.println("START RECORDING");
    Serial.println("4 parts x 2 seconds");

    const size_t partAudioSize = SAMPLES_PER_PART * 2;
    const size_t partWavSize = 44 + partAudioSize;

    uint8_t* wav = (uint8_t*)malloc(partWavSize);

    if (!wav)
    {
        Serial.println("NOT ENOUGH RAM");
        return;
    }

    for (int part = 1; part <= TOTAL_PARTS; part++)
    {
        Serial.println();
        Serial.print("PART ");
        Serial.print(part);
        Serial.println("/4");

        writeWavHeader(wav, partAudioSize);

        if (!recordPart(wav))
        {
            free(wav);
            return;
        }

        Serial.println("Part recorded");

        if (!sendPart(wav, partWavSize, part))
        {
            Serial.println("SEND ERROR");
            free(wav);
            return;
        }

        Serial.println("Part sent");
    }

    free(wav);
    Serial.println();
    Serial.println("==========================");
    Serial.println("ALL 4 PARTS SENT");
    Serial.println("==========================");
}


// =====================================================
// WEB PAGES
// =====================================================

void home1() {
    String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>WiFi Setup</title>
<style>
body { background: #181818; color: white; font-family: Arial; text-align: center; padding-top: 50px; }
input { padding: 12px; width: 80%; max-width: 300px; border-radius: 8px; border: none; }
button { padding: 12px 30px; background: #2196F3; color: white; border: none; border-radius: 8px; }
</style>
</head>
<body>
<h2>ESP32-CAM</h2>
<h3>WiFi Configuration</h3>
<form action="/save" method="POST">
<input type="text" name="ssid" placeholder="WiFi SSID" required><br><br>
<input type="password" name="password" placeholder="WiFi Password" required><br><br>
<button type="submit">Connect</button>
</form>
</body>
</html>
)rawliteral";
    server.send(200, "text/html", html);
}

void save() {
    if (server.hasArg("ssid") && server.hasArg("password")) {
        ssid = server.arg("ssid");
        password = server.arg("password");
        staca = true;
        server.send(200, "text/html", "<h1>Wi-Fi сохранён. ESP32 подключается...</h1>");
        return;
    }
    server.send(400, "text/html", "Ошибка");
}

void home()
{
    String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>BMO</title>
<style>
body { font-family: Arial; text-align: center; background: #8ed8ff; padding: 40px; }
h1 { font-size: 42px; }
button { width: 90%; max-width: 350px; padding: 25px; font-size: 25px; font-weight: bold; border: 4px solid black; border-radius: 20px; background: orange; }
button:active { transform: scale(0.95); }
#status { margin-top: 30px; font-size: 20px; font-weight: bold; }
</style>
</head>
<body>
<h1>🤖 BMO</h1>
<button onclick="record()">🎤 ЗАПИСАТЬ</button>
<div id="status">Готов</div>
<script>
function record() {
    document.getElementById("status").innerText = "🎤 Запись 8 секунд...";
    fetch("/record")
        .then(response => response.text())
        .then(data => { document.getElementById("status").innerText = data; })
        .catch(error => { document.getElementById("status").innerText = "❌ Ошибка"; });
}
</script>
<br><br>

<button onclick="stopMusic()"
style="background:red;color:white;">
⏹ ОСТАНОВИТЬ МУЗЫКУ
</button>

<script>
function stopMusic() {
    fetch("/stopmusic")
        .then(response => response.text())
        .then(data => {
            document.getElementById("status").innerText =
                "⏹ Музыка остановлена";
        });
}
</script>
</body>
</html>
)rawliteral";
    server.send(200, "text/html", html);
}
void recordTask(void* parameter)
{
    recordAndSend();

    recordingBusy = false;
    vTaskDelete(NULL);
}

void handleRecord()
{
    if (recordingBusy) {
        server.send(409, "text/plain", "Уже записываю");
        return;
    }

    recordingBusy = true;
    stopMusicRequested = false;

    BaseType_t result = xTaskCreatePinnedToCore(
        recordTask,
        "recordTask",
        12288,
        NULL,
        1,
        NULL,
        1
    );

    if (result != pdPASS) {
        recordingBusy = false;
        server.send(500, "text/plain", "Ошибка запуска");
        return;
    }

    server.send(200, "text/plain", "Запись запущена!");
}

// =====================================================
// PLAY WAV FROM HTTP STREAM
// =====================================================

bool playWavFromHTTP(WiFiClient& client, int contentLength)
{
    Serial.println();
    Serial.println("==============================");
    Serial.println("🔊 PLAY WAV — I2S ENABLED");
    Serial.println("==============================");

   uint8_t header[44];
int received = 0;
unsigned long startTime = millis();

Serial.println("Reading WAV header...");

while (received < 44 && millis() - startTime < 5000)
{
    if (client.available())
    {
        int n = client.read(
            header + received,
            44 - received
        );

        if (n > 0)
        {
            received += n;
        }
    }
    else if (!client.connected())
    {
        break;
    }

    delay(1);
}

Serial.print("WAV header bytes: ");
Serial.println(received);

if (received != 44)
{
    Serial.println("❌ WAV HEADER ERROR");

    for (int i = 0; i < received; i++)
    {
        Serial.printf("%02X ", header[i]);
    }

    Serial.println();
    return false;
}

Serial.println("✅ WAV HEADER RECEIVED");

    if (memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0) {
        Serial.println("❌ INVALID WAV");
        return false;
    }

    uint16_t channels = (uint16_t)header[22] | ((uint16_t)header[23] << 8);
    uint32_t sampleRate = (uint32_t)header[24] | ((uint32_t)header[25] << 8) | ((uint32_t)header[26] << 16) | ((uint32_t)header[27] << 24);
    uint16_t bits = (uint16_t)header[34] | ((uint16_t)header[35] << 8);
    uint32_t dataSize = (uint32_t)header[40] | ((uint32_t)header[41] << 8) | ((uint32_t)header[42] << 16) | ((uint32_t)header[43] << 24);

    if (channels != 1 || bits != 16 || sampleRate != 16000) {
        Serial.println("❌ UNSUPPORTED WAV");
        return false;
    }

    int16_t monoBuffer[256];
    uint32_t totalRead = 0;

    while (totalRead < dataSize)
    {
        if (stopMusicRequested) {
        Serial.println("🛑 MUSIC STOPPED BY USER");
        i2s_zero_dma_buffer(OUT_I2S_PORT);
        return false;
    }

     
        uint32_t remaining = dataSize - totalRead;
        uint32_t bytesToRead = min(remaining, (uint32_t)sizeof(monoBuffer));
        int got = 0;
        unsigned long timeout = millis();

        
while (got < bytesToRead)
{
    if (stopMusicRequested) {
        Serial.println("🛑 MUSIC STOPPED BY USER");
        i2s_zero_dma_buffer(OUT_I2S_PORT);
        return false;
    }

    if (client.available()) {
        int n = client.read(
            ((uint8_t*)monoBuffer) + got,
            bytesToRead - got
        );

        if (n > 0) {
            got += n;
            timeout = millis();
        }
    }

    if (millis() - timeout > 10000) {
        Serial.println("❌ AUDIO READ TIMEOUT");
        return false;
    }

    delay(1);
    yield();
}


        size_t written = 0;
        esp_err_t result = i2s_write(OUT_I2S_PORT, monoBuffer, got, &written, pdMS_TO_TICKS(100));
        if (result != ESP_OK) return false;

        totalRead += got;
        yield();
    }

    delay(300);
    i2s_zero_dma_buffer(OUT_I2S_PORT);
    Serial.println("🔊 PLAYBACK FINISHED");
    return true;
}


// =====================================================
// DINAMIK SETUP (MAX98357A)
// =====================================================

void dinamik()
{
    Serial.println("=== INIT MAX98357A ===");

    i2s_config_t config = {};
    config.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    config.sample_rate = 16000;
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    config.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
    config.communication_format = I2S_COMM_FORMAT_I2S;
    config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    config.dma_buf_count = 16;
    config.dma_buf_len = 512;
    config.use_apll = false;
    config.tx_desc_auto_clear = true;
    config.fixed_mclk = -1;

    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = I2S_BCLK;
    pins.ws_io_num = I2S_LRC;
    pins.data_out_num = I2S_DOUT;
    pins.data_in_num = I2S_PIN_NO_CHANGE;

    i2s_driver_install(OUT_I2S_PORT, &config, 0, NULL);
    i2s_set_pin(OUT_I2S_PORT, &pins);
    i2s_set_clk(OUT_I2S_PORT, 16000, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_MONO);
    i2s_zero_dma_buffer(OUT_I2S_PORT);

    Serial.println("✅ MAX98357A READY");
}


// =====================================================
// SETUP & LOOP
// =====================================================

void setup()
{
    Serial.begin(115200);
    delay(3000);
    Serial.println("BOOT");

  ledcAttach(PWMA, PWM_FREQ, PWM_RESOLUTION);
    ledcAttach(pwmb, PWM_FREQ, PWM_RESOLUTION);

    pinMode(AIN1, OUTPUT);
    pinMode(AIN2, OUTPUT);
    pinMode(BIN1, OUTPUT);
    pinMode(BIN2, OUTPUT);

   

    WiFi.mode(WIFI_AP);
    WiFi.softAP("motors", "12345678");
    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());

    server.on("/", HTTP_GET, []() {
        if (WiFi.status() == WL_CONNECTED) {
            home();
        } else {
            home1();
        }
    });

    server.on("/save", save);
    server.on("/record", HTTP_GET, handleRecord);
    server.on("/stopmusic", HTTP_GET, []() {
    stopMusicRequested = true;
    server.send(200, "text/plain", "STOP MUSIC");
    
});
    server.begin();
}

void loop()
{
    server.handleClient();

    // =====================================
    // WIFI CONNECTION
    // =====================================

    if (!kpav && staca)
    {
        kpav = true;

        Serial.println("Connecting to WiFi...");

        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid.c_str(), password.c_str());

        int attempts = 0;

        while (WiFi.status() != WL_CONNECTED && attempts < 30)
        {
            delay(500);
            Serial.print(".");
            attempts++;
        }

        Serial.println();

        if (WiFi.status() == WL_CONNECTED)
        {
            Serial.println("WIFI CONNECTED!");

            Serial.print("IP: ");
            Serial.println(WiFi.localIP());

            if (!din_and_mik)
            {
                setupI2S();
                dinamik();

                if (MDNS.begin("myesp"))
                    Serial.println("mDNS STARTED");

                din_and_mik = true;
            }
        }
        else
        {
            Serial.println("WIFI FAILED");

            kpav = false;
            staca = false;

            WiFi.mode(WIFI_AP);
            WiFi.softAP("motors", "12345678");
        }
    }

    // =====================================
    // DEBUG
    // =====================================

    static unsigned long debugTimer = 0;

    if (millis() - debugTimer >= 2000)
    {
        debugTimer = millis();

        Serial.print("WIFI: ");
        Serial.print(WiFi.status());

        Serial.print(" | TRACKING: ");
        Serial.println(tracking_mode ? "ON" : "OFF");
    }

    // =====================================
    // MOTOR TRACKING
    // =====================================

    if (tracking_mode && WiFi.status() == WL_CONNECTED)
    {
        HTTPClient http;

        http.begin(COMMANDS_SERVER);
        http.setConnectTimeout(1500);
        http.setTimeout(1500);

        int httpCode = http.GET();

        if (httpCode == HTTP_CODE_OK)
        {
            String cmd = http.getString();
            cmd.trim();

            Serial.print("COMMAND: ");
            Serial.println(cmd);

            if (cmd == "l")
            {
                left();
            }
            else if (cmd == "r")
            {
                right();
            }
            else if (cmd == "s")
            {
                st();
            }
            else if (cmd == "stop")
            {
                stop();
            }
        }
        else
        {
            Serial.print("HTTP ERROR: ");
            Serial.println(httpCode);
        }

        http.end();

        delay(100);
    }
}