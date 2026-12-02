#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include "MAX30105.h"
#include "spo2_algorithm.h"
#include "secrets.h" // Contains WIFI_SSID, WIFI_PASSWORD, WEBHOOK_URL

// --- CONFIGURATION PARAMETERS ---
constexpr int32_t  BUFFER_LENGTH      = 100;    // 4s sliding window at 25 Hz effective rate
constexpr int32_t  SLIDING_SHIFT      = 25;     // 1s step overlap
constexpr uint32_t FINGER_THRESHOLD   = 50000;  // Minimum IR value for finger detection
constexpr uint32_t SEND_INTERVAL_MS   = 5000;   // Telemetry interval

MAX30105 particleSensor;

uint32_t irBuffer[BUFFER_LENGTH];
uint32_t redBuffer[BUFFER_LENGTH];

int32_t spo2 = 0;
int8_t  validSPO2 = 0;
int32_t heartRate = 0;
int8_t  validHeartRate = 0;
unsigned long lastSendTime = 0;

// --- HELPER FUNCTIONS ---
void ensureWiFiConnected() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("Wi-Fi disconnected. Reconnecting");
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  uint8_t retries = 0;
  while (WiFi.status() != WL_CONNECTED && retries < 20) {
    delay(500);
    Serial.print(".");
    retries++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi connected!");
  } else {
    Serial.println("\nWi-Fi reconnection failed. Will retry later.");
  }
}

void initSensor() {
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) { // I2C 400 kHz
    Serial.println("ERROR: MAX30102 sensor not found. Check I2C wiring.");
    while (true) { delay(1000); }
  }

  const byte ledBrightness = 60;  // 0-255
  const byte sampleAverage = 4;   // 4-sample averaging -> 25 Hz effective output
  const byte ledMode       = 2;   // Red + IR LEDs (SpO2 mode)
  const byte sampleRate    = 100; // 100 samples/sec
  const int  pulseWidth    = 411;
  const int  adcRange      = 4096;

  particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);

  Serial.println("Collecting initial 100 samples (~4s)...");
  for (byte i = 0; i < BUFFER_LENGTH; i++) {
    while (!particleSensor.available()) particleSensor.check();
    redBuffer[i] = particleSensor.getRed();
    irBuffer[i]  = particleSensor.getIR();
    particleSensor.nextSample();
  }
}

void sendTelemetry(int32_t bpm, int32_t spo2Val) {
  ensureWiFiConnected();
  if (WiFi.status() != WL_CONNECTED) return;

  String jsonPayload = "{\"heart_rate\":" + String(bpm) + ", \"spo2\":" + String(spo2Val) + "}";

  HTTPClient http;
  http.begin(WEBHOOK_URL);
  http.addHeader("Content-Type", "application/json");

  int httpResponseCode = http.POST(jsonPayload);
  if (httpResponseCode > 0) {
    Serial.printf("-> Sent to n8n (HTTP %d)\n", httpResponseCode);
  } else {
    Serial.printf("-> HTTP POST error: %d\n", httpResponseCode);
  }
  http.end();
}

// --- MAIN ---
void setup() {
  Serial.begin(115200);
  delay(1000);

  WiFi.mode(WIFI_STA);
  ensureWiFiConnected();
  initSensor();
}

void loop() {
  // Shift sliding window: drop oldest 25 samples, keep latest 75
  for (byte i = SLIDING_SHIFT; i < BUFFER_LENGTH; i++) {
    redBuffer[i - SLIDING_SHIFT] = redBuffer[i];
    irBuffer[i - SLIDING_SHIFT]  = irBuffer[i];
  }

  // Acquire 25 new samples
  for (byte i = BUFFER_LENGTH - SLIDING_SHIFT; i < BUFFER_LENGTH; i++) {
    while (!particleSensor.available()) particleSensor.check();
    redBuffer[i] = particleSensor.getRed();
    irBuffer[i]  = particleSensor.getIR();
    particleSensor.nextSample();
  }

  // Compute HR and SpO2 using Maxim DSP algorithm
  maxim_heart_rate_and_oxygen_saturation(
    irBuffer, BUFFER_LENGTH, redBuffer,
    &spo2, &validSPO2, &heartRate, &validHeartRate
  );

  if (irBuffer[BUFFER_LENGTH / 2] > FINGER_THRESHOLD) {
    bool isDataValid = (validHeartRate == 1) && (validSPO2 == 1) && (spo2 > 50) && (spo2 <= 100);

    if (isDataValid) {
      Serial.printf("HR: %d BPM | SpO2: %d%%\n", heartRate, spo2);

      if (millis() - lastSendTime >= SEND_INTERVAL_MS) {
        sendTelemetry(heartRate, spo2);
        lastSendTime = millis();
        particleSensor.clearFIFO(); // Prevent FIFO overflow after HTTP latency
      }
    } else {
      Serial.println("Signal stabilizing... Please keep finger still.");
    }
  } else {
    Serial.println("No finger detected.");
    delay(500);
  }
}