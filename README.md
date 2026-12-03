# ESP32 Medical IoT Prototype (MAX30102 + n8n AI Workflow)

Proof-of-Concept embedded IoT device acquiring real-time **Heart Rate (BPM)** and **Blood Oxygen Saturation (SpO2)** using an **ESP32** and a **MAX30102** optical sensor, then streaming JSON telemetry to an **n8n** workflow connected to an AI diagnostic assistant.

## Architecture Overview
1. **Sensor Acquisition (I2C Fast Mode – 400 kHz):** Reads Red & Infrared LED photoplethysmography (PPG) signals at 100 Hz (4-sample hardware averaging → 25 Hz effective rate).
2. **Edge DSP Processing:** Maintains a 100-sample sliding window (25-sample overlap) and computes BPM / SpO2 locally using the Maxim AC/DC ratio algorithm, with finger-presence filtering (`IR > 50000`).
3. **Cloud Telemetry & Automation:** Sends validated readings as `HTTP POST (application/json)` payloads to an n8n webhook every 5 seconds, with automatic Wi-Fi reconnection and FIFO clearing to prevent buffer overflow.

## Hardware & Pinout

| MAX30102 Pin | ESP32 Pin | Function |
| :--- | :--- | :--- |
| `VIN` | `3V3` | Power supply (3.3V) |
| `GND` | `GND` | Common ground |
| `SDA` | `GPIO 21` | I2C Data |
| `SCL` | `GPIO 22` | I2C Clock |

## Telemetry Payload Format
```json
{
  "heart_rate": 74,
  "spo2": 98
}

```

## Build & Setup
1. Install **Arduino IDE** (or PlatformIO) with the **ESP32 board package**.
2. Install the **SparkFun MAX3010x Pulse and Proximity Sensor Library** (includes `MAX30105.h` and `spo2_algorithm.h`).
3. Duplicate `src/esp32_medical_iot/secrets.example.h`, rename it to `src/esp32_medical_iot/secrets.h`, and enter your Wi-Fi credentials and n8n webhook URL.
4. Flash `src/esp32_medical_iot/esp32_medical_iot.ino` to the ESP32 and open the Serial Monitor at **115200 baud**.

## System Architecture & Demo

### Architecture Overview
![System Architecture](docs/architecture.png)

### Hardware Prototype (ESP32 + MAX30102)
![Hardware Setup](docs/hardware_setup.png)

### Raw PPG Signal Acquisition (Arduino Serial Plotter)
![PPG Signal](docs/ppg_signal.png)

### n8n AI & Telemetry Workflow
![n8n Workflow](docs/n8n_workflow.png)

## Technical Report
For full system design, experimental validation against a reference oximeter, and AI workflow details, see the [Technical Report (French, PDF)](docs/technical_report_fr.pdf).