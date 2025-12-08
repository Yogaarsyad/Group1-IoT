# Smart RC Racer: Bluetooth-Controlled Racing Car

A real-time IoT-based racing car controlled via Bluetooth and monitored through MQTT, built as a final project for Real-Time System and Internet of Things course at Universitas Indonesia.

---

## 📖 Overview

**Smart RC Racer** is an ESP32-based mini racing car that combines local Bluetooth control with remote MQTT-based telemetry and control. The system uses FreeRTOS multitasking architecture to ensure responsive, real-time operation for both motor control and IoT communication.

### Key Features

- **Dual Control Mode**:
  - Local control via Bluetooth using Dabble app
  - Remote control via MQTT web dashboard
- **Real-Time Telemetry**: Monitors speed, steering angle, and battery voltage
- **Smooth Steering**: Gradual angle transitions for natural steering behavior
- **FreeRTOS Architecture**: Parallel task execution for stable performance
- **Power Management**: Automatic battery monitoring and deep sleep mode
- **PWM Motor Control**: Precise speed control for forward and reverse motion

---

## 🎯 Project Objectives

This project addresses the limitation of single-mode wireless control systems by implementing:

1. **Hybrid Control System**: Bluetooth for local + MQTT for remote operations
2. **Real-Time Response**: Multitasking architecture eliminates control delays
3. **IoT Monitoring**: Cloud-based telemetry tracking and remote diagnostics
4. **Stable Actuation**: Consistent PWM signals using ESP32 LEDC channels

---

## 🛠️ Hardware Components

| Component                 | Specification          | Purpose                                  |
| ------------------------- | ---------------------- | ---------------------------------------- |
| **Microcontroller** | ESP32 DevKit V1        | Main controller with dual-core processor |
| **Motor Driver**    | L298N                  | Controls DC motor direction and speed    |
| **DC Motor**        | Generic 3-6V           | Main propulsion system                   |
| **Servo Motor**     | SG90 9g                | Steering mechanism                       |
| **Battery**         | 14500 Li-Ion (2x 3.7V) | Power supply                             |
| **Chassis**         | 3D Printed             | Custom frame for component mounting      |

### Pin Configuration

```cpp
#define IN1 25          // Motor driver input 1
#define IN2 26          // Motor driver input 2
#define SERVO_PIN 15    // Servo control pin
#define BATTERY_PIN 34  // Battery voltage monitoring (ADC)
```

---

## 💻 Software Architecture

### FreeRTOS Task Structure

The system runs **4 parallel tasks** on ESP32's dual-core processor:

| Task              | Priority | Core   | Function                              |
| ----------------- | -------- | ------ | ------------------------------------- |
| `TaskInputBT`   | 2        | Core 1 | Processes Bluetooth gamepad input     |
| `TaskActuator`  | 2        | Core 1 | Controls motor and servo actuators    |
| `TaskTelemetry` | 1        | Core 0 | Handles WiFi/MQTT communication       |
| `TaskPower`     | 0        | Any    | Monitors battery and power management |

### Key Technologies

- **Dabble Library**: Smartphone gamepad interface
- **ESP32Servo**: Precise servo control
- **PubSubClient**: MQTT protocol implementation
- **FreeRTOS**: Real-time multitasking kernel

---

## 🎮 Control Scheme

### Bluetooth Control (Dabble Gamepad)

| Button                  | Action             | Speed (PWM) |
| ----------------------- | ------------------ | ----------- |
| **✕ (Cross)**    | Full Speed Forward | 255         |
| **□ (Square)**   | Gentle Forward     | 150         |
| **△ (Triangle)** | Reverse            | -200        |
| **← (Left)**     | Steer Left         | 50°        |
| **→ (Right)**    | Steer Right        | 130°       |

### MQTT Topics

**Telemetry (Publish)**:

- `ui/iotfinpro/telemetry/voltage` - Battery voltage
- `ui/iotfinpro/telemetry/speed` - Current speed (PWM value)
- `ui/iotfinpro/telemetry/steering` - Steering angle (0-180°)

**Control (Subscribe)**:

- `ui/iotfinpro/control/speed` - Remote speed command
- `ui/iotfinpro/control/steer` - Remote steering command

---

## 🚀 Getting Started

### Prerequisites

1. **Arduino IDE** with ESP32 board support
2. Required libraries:
   ```
   - DabbleESP32
   - ESP32Servo
   - PubSubClient
   ```
3. **Dabble App** ([Android](https://play.google.com/store/apps/details?id=io.dabbleapp) | [iOS](https://apps.apple.com/app/dabble-bluetooth-controller/id1472734455))
4. MQTT Broker (e.g., HiveMQ, Mosquitto)

### Installation

1. **Clone Repository**

   ```bash
   git clone https://github.com/Yogaarsyad/Group1-IoT.git
   cd Group1-IoT
   ```
2. **Configure WiFi & MQTT**

   Edit `code/code.ino`:

   ```cpp
   const char* ssid = "YourWiFiSSID";
   const char* password = "YourPassword";
   const char* mqtt_server = "broker.hivemq.com";
   ```
3. **Upload Code**

   - Open `code/code.ino` in Arduino IDE
   - Select board: **ESP32 Dev Module**
   - Upload to ESP32
4. **Connect Dabble App**

   - Open Dabble app
   - Connect to Bluetooth device: `ESP32_IoTFinpro`
   - Use Gamepad module for control

---

## 📊 System Features

### Smooth Steering Control

The system implements **gradual steering transitions** to prevent jerky movements:

```cpp
// Changes angle by 5° per cycle for smooth steering
if (currentAngle < targetAngle) {
    currentAngle += 5;
} else if (currentAngle > targetAngle) {
    currentAngle -= 5;
}
```

### Proper ESP32 PWM Implementation

Uses ESP32's **LEDC (LED Control)** channels for reliable motor control:

```cpp
ledcSetup(0, 5000, 8);  // 5kHz PWM, 8-bit resolution
ledcAttachPin(IN1, 0);
ledcWrite(0, pwmValue); // Smooth speed control
```

### Power Management

- **Battery Monitoring**: Real-time voltage tracking via ADC
- **Auto Sleep**: Activates deep sleep after 60 seconds of inactivity
- **Low Power Mode**: Optimized task scheduling

---

---

## 👥 Team Members - Group 01

| Name                            | Student ID | Role                               |
| ------------------------------- | ---------- | ---------------------------------- |
| **Tri Yoga Arsyad**       | 2306161920 | IoT System & Hardware Engineer     |
| **Muhammad Pavel**        | 2306242363 | IoT System & Hardware Engineer     |
| **Maharaka Fadhilah**     | 2306225520 | Software Developer (MQTT/Frontend) |
| **Aisya Rivelia Azzahra** | 2306161864 | Documentation & Testing            |

**Department**: Electrical Engineering
**Institution**: Universitas Indonesia
**Course**: Real-Time System and Internet of Things
