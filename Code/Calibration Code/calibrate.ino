/* 
 * DC Motor Calibration Sketch 
 * --------------------------- 
 * This sketch is an OPEN-LOOP controller designed to help gather data 
 * for a motor's calibration table (Voltage vs. RPM). 
 */ 
 
#include <Arduino.h> 
 
// Pin Definitions 
#define ENCODER_A 32
#define ENCODER_B 26 
#define PWM_PIN   12
#define IN1_PIN   18 
#define IN2_PIN   16 
#define STBY_PIN  33 
 
// Encoder Configuration 
const int PPR = 600; 
const int COUNTS_PER_REV = PPR * 4; 
 
volatile long encoderCount = 0; 
volatile uint8_t lastAB = 0; 
const int8_t qdelta[16] = {0,1,-1,0,-1,0,0,1,1,0,0,-1,0,-1,1,0}; 
 
void IRAM_ATTR encoderISR() { 
  uint8_t a = digitalRead(ENCODER_A); 
  uint8_t b = digitalRead(ENCODER_B); 
  uint8_t ab = (a << 1) | b; 
  uint8_t idx = (lastAB << 2) | ab; 
  encoderCount += qdelta[idx]; 
  lastAB = ab; 
} 
 
// System Parameters 
const float supplyVoltage = 12.0f; 
int targetPWM = 0; 
unsigned long lastMeasurementMs = 0; 
const unsigned long measurementIntervalMs = 200; 
float rpmFiltered = 0.0f; 
const float alpha = 0.4f; 
 
void setup() { 
  Serial.begin(115200); 
  delay(50); 
  Serial.println("Motor Calibration Sketch"); 
  Serial.println("Enter a PWM value (0-255) and press Send."); 
 
  pinMode(ENCODER_A, INPUT_PULLUP); 
  pinMode(ENCODER_B, INPUT_PULLUP); 
  lastAB = (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B); 
  attachInterrupt(digitalPinToInterrupt(ENCODER_A), encoderISR, CHANGE); 
  attachInterrupt(digitalPinToInterrupt(ENCODER_B), encoderISR, CHANGE); 
 
  pinMode(IN1_PIN, OUTPUT); 
  pinMode(IN2_PIN, OUTPUT); 
  pinMode(PWM_PIN, OUTPUT); 
  pinMode(STBY_PIN, OUTPUT); 
  digitalWrite(STBY_PIN, HIGH); 
 
  // NOTE: To calibrate for reverse, swap HIGH/LOW on IN1 & IN2 
  digitalWrite(IN1_PIN, LOW); 
  digitalWrite(IN2_PIN, HIGH); 

  lastMeasurementMs = millis(); 
} 
 
void loop() { 
  if (Serial.available()) { 
    int newPWM = Serial.parseInt(); 
    if (newPWM >= 0 && newPWM <= 255) {
      targetPWM = newPWM;
      Serial.print("Setting PWM to: ");
      Serial.println(targetPWM);
    }
    while (Serial.available()) { Serial.read(); } 
  } 
 
  analogWrite(PWM_PIN, targetPWM); 
 
  unsigned long now = millis(); 
  if (now - lastMeasurementMs >= measurementIntervalMs) { 
    unsigned long elapsed = now - lastMeasurementMs; 
    lastMeasurementMs = now; 
 
    noInterrupts(); 
    long cnt = encoderCount; 
    encoderCount = 0; 
    interrupts(); 
 
    float revolutions = (float)cnt / (float)COUNTS_PER_REV; 
    float rpm = (elapsed > 0) ? (revolutions * 60000.0f / (float)elapsed) : 0.0f; 
    rpmFiltered = (rpmFiltered == 0.0f) ? rpm : (alpha * rpm + (1.0f - alpha) * rpmFiltered); 
    float equivalentVoltage = (float)targetPWM / 255.0f * supplyVoltage; 
 
    Serial.print("PWM: "); Serial.print(targetPWM); 
    Serial.print(", V/S: "); Serial.print(equivalentVoltage, 2); 
    Serial.print(", RPM: "); Serial.println(rpmFiltered, 1); 
  } 
}