#define CUSTOM_SETTINGS
#define INCLUDE_GAMEPAD_MODULE
#include <DabbleESP32.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/timers.h"

// ==========================================
// 1. KONFIGURASI WIFI & MQTT (SESUAI REQUEST)
// ==========================================
const char* ssid = "IoT-finpro";         // <--- SUDAH DISESUAIKAN
const char* password = "12345678";       // <--- SUDAH DISESUAIKAN
const char* mqtt_server = "broker.hivemq.com"; 
const int mqtt_port = 1883;

// Topik MQTT (Sama dengan Dashboard Web)
const char* topic_volt = "ui/iotfinpro/telemetry/voltage";
const char* topic_speed = "ui/iotfinpro/telemetry/speed";     
const char* topic_angle = "ui/iotfinpro/telemetry/steering";  
const char* topic_cmd_speed = "ui/iotfinpro/control/speed";
const char* topic_cmd_steer = "ui/iotfinpro/control/steer";

// ==========================================
// 2. PIN HARDWARE
// ==========================================
#define IN1 25
#define IN2 26
#define SERVO_PIN 15
#define BATTERY_PIN 34  

// ==========================================
// 3. OBJEK & DATA
// ==========================================
WiFiClient espClient;
PubSubClient client(espClient);
Servo steeringServo;

struct CarState {
  int speedPWM;   
  int steerAngle; 
  bool isBluetooth; 
};

QueueHandle_t commandQueue;      
SemaphoreHandle_t dataMutex;     
TimerHandle_t batteryTimer;      
unsigned long lastActivityTime = 0; 

// Variabel Global
float sharedVoltage = 0.0;
int sharedSpeed = 0;
int sharedAngle = 90;

// ==========================================
// 4. FUNGSI MQTT (DENGAN LOG PENGUJIAN)
// ==========================================
void callback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (int i = 0; i < length; i++) message += (char)payload[i];

  // --- [LOG UNTUK TABEL NO. 4: MQTT REMOTE CONTROL] ---
  Serial.print("[PENGUJIAN 4 - MQTT RC] Perintah Masuk Topik: ");
  Serial.print(topic);
  Serial.print(" | Pesan: ");
  Serial.print(message);
  Serial.print(" | Waktu: ");
  Serial.print(millis());
  Serial.println(" ms");
  // ----------------------------------------------------

  CarState mqttData;
  mqttData.isBluetooth = false;
  
  // Ambil state terakhir agar tidak reset
  if (xSemaphoreTake(dataMutex, (TickType_t) 10) == pdTRUE) {
      mqttData.speedPWM = sharedSpeed;
      mqttData.steerAngle = sharedAngle;
      xSemaphoreGive(dataMutex);
  }

  if (String(topic) == topic_cmd_speed) mqttData.speedPWM = message.toInt();
  else if (String(topic) == topic_cmd_steer) mqttData.steerAngle = message.toInt();

  xQueueOverwrite(commandQueue, &mqttData);
  lastActivityTime = millis();
}

void reconnectMQTT() {
  if (!client.connected()) {
    String clientId = "IoTFinpro-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      client.subscribe(topic_cmd_speed);
      client.subscribe(topic_cmd_steer);
    } 
  }
}

// ==========================================
// 5. TASK DEFINITIONS
// ==========================================

// --- TASK 1: INPUT BLUETOOTH (STEERING HALUS + LOG) ---
void TaskInputBT(void *pvParameters) {
  CarState btData;
  btData.isBluetooth = true;
  
  // Variabel untuk Steering Halus
  static int currentAngle = 90; 
  int step = 3; // Kecepatan belok (semakin kecil = semakin halus)

  for (;;) {
    Dabble.processInput(); 
    
    // --- LOGIKA GAS ---
    int targetSpeed = 0;
    if (GamePad.isCrossPressed()) {
        targetSpeed = 255; 
        Serial.println("[PENGUJIAN 1 - MOTOR] Gas Full (X) -> PWM: 255");
    } 
    else if (GamePad.isSquarePressed()) {
        targetSpeed = 150; 
        Serial.println("[PENGUJIAN 1 - MOTOR] Gas Santai (Kotak) -> PWM: 150");
    } 
    else if (GamePad.isTrianglePressed()) {
        targetSpeed = -200; 
        Serial.println("[PENGUJIAN 1 - MOTOR] Mundur (Segitiga) -> PWM: -200");
    }
    else {
        targetSpeed = 0; 
    }

    // --- LOGIKA SETIR HALUS (SMOOTH STEERING) ---
    bool steeringActive = false;
    
    if (GamePad.isLeftPressed()) {
        currentAngle -= step; 
        if (currentAngle < 50) currentAngle = 50; 
        steeringActive = true;
    } 
    else if (GamePad.isRightPressed()) {
        currentAngle += step; 
        if (currentAngle > 130) currentAngle = 130; 
        steeringActive = true;
    } 
    else {
        // Auto Center (Kembali ke tengah pelan-pelan)
        if (currentAngle < 90) currentAngle += step;
        else if (currentAngle > 90) currentAngle -= step;
    }

    // LOG KHUSUS PENGUJIAN 2 
    static int lastReportedAngle = 90;
    if (abs(currentAngle - lastReportedAngle) > 5 && steeringActive) {
        Serial.print("[PENGUJIAN 2 - STEERING] Servo Bergerak Halus ke: ");
        Serial.println(currentAngle);
        lastReportedAngle = currentAngle;
    }

    // Kirim Data
    if (targetSpeed != 0 || steeringActive || GamePad.isStartPressed() || currentAngle != 90) { 
        btData.speedPWM = targetSpeed;
        btData.steerAngle = currentAngle;
        xQueueOverwrite(commandQueue, &btData);
        lastActivityTime = millis();
    }
    
    vTaskDelay(20 / portTICK_PERIOD_MS); 
  }
}

// --- TASK 2: MOTOR & ACTUATOR ---
void TaskActuator(void *pvParameters) {
  CarState currentCmd;
  pinMode(IN1, OUTPUT); 
  pinMode(IN2, OUTPUT);
  steeringServo.attach(SERVO_PIN);
  
  for (;;) {
    if (xQueuePeek(commandQueue, &currentCmd, 0) == pdTRUE) {
      int pwmVal = abs(currentCmd.speedPWM);
      
      if (currentCmd.speedPWM > 0) { 
        analogWrite(IN1, pwmVal); analogWrite(IN2, 0);
      } 
      else if (currentCmd.speedPWM < 0) { 
        analogWrite(IN1, 0); analogWrite(IN2, pwmVal);
      } 
      else { 
        analogWrite(IN1, 0); analogWrite(IN2, 0);
      }
      steeringServo.write(currentCmd.steerAngle);

      if (xSemaphoreTake(dataMutex, (TickType_t) 10) == pdTRUE) {
         sharedSpeed = currentCmd.speedPWM;
         sharedAngle = currentCmd.steerAngle;
         xSemaphoreGive(dataMutex);
      }
    }
    vTaskDelay(20 / portTICK_PERIOD_MS); 
  }
}

// --- TASK 3: TELEMETRY (WiFi + LOG) ---
void TaskTelemetry(void *pvParameters) {
  WiFi.begin(ssid, password);
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
        if (!client.connected()) reconnectMQTT();
        client.loop(); 

        static unsigned long lastPub = 0;
        if (millis() - lastPub > 2000) { 
            lastPub = millis();
            float voltLog; 
            if (xSemaphoreTake(dataMutex, (TickType_t) 50) == pdTRUE) {
                voltLog = sharedVoltage; 
                xSemaphoreGive(dataMutex);
            }
            client.publish(topic_volt, String(voltLog).c_str());
            
            // LOG UNTUK TABEL NO. 3
            Serial.print("[PENGUJIAN 3 - MQTT TELEMETRY] Kirim Data Voltage: ");
            Serial.print(voltLog);
            Serial.print(" | Time: ");
            Serial.println(millis());
        }
    }
    vTaskDelay(50 / portTICK_PERIOD_MS); 
  }
}

// --- TASK POWER ---
void batteryCheckCallback(TimerHandle_t xTimer) {
  int adc = analogRead(BATTERY_PIN); 
  float voltage = (adc / 4095.0) * 3.3 * 2; 
  if (xSemaphoreTake(dataMutex, (TickType_t) 10) == pdTRUE) {
    sharedVoltage = voltage; xSemaphoreGive(dataMutex);
  }
  
  static int count = 0;
  if(++count > 5) {
    // LOG UNTUK TABEL NO. 5
    Serial.print("[PENGUJIAN 5 - POWER] Voltase Baterai: ");
    Serial.print(voltage);
    Serial.println(" V");
    count = 0;
  }
}

void TaskPower(void *pvParameters) {
  for (;;) {
    if (millis() - lastActivityTime > 60000) esp_deep_sleep_start();
    vTaskDelay(1000 / portTICK_PERIOD_MS); 
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("=== SISTEM SIAP UJI COBA ===");
  Dabble.begin("ESP32_IoTFinpro"); 
  
  dataMutex = xSemaphoreCreateMutex();
  commandQueue = xQueueCreate(1, sizeof(CarState));
  batteryTimer = xTimerCreate("BatCheck", pdMS_TO_TICKS(1000), pdTRUE, 0, batteryCheckCallback);
  xTimerStart(batteryTimer, 0);

  xTaskCreatePinnedToCore(TaskInputBT, "Input", 4096, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(TaskActuator, "Motor", 4096, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(TaskTelemetry, "IoT", 4096, NULL, 1, NULL, 0);
  xTaskCreate(TaskPower, "Power", 2048, NULL, 0, NULL);
}

void loop() { vTaskDelete(NULL); }
