/*
 * ESP32 Advanced PID Speed Control
 * -----------------------------------------------------------------------------
 * CORRECTED MERGE: V4.0 Logic + V7.0 MQTT Integration
 * - Combines the direct PWM feedforward and the complete, advanced autotuning
 * logic from V4.0 (including feedforward option and detailed logging).
 * - Integrates the state-aware MQTT functionality from V7.0 for remote
 * command, control, and status reporting.
 * - Controller is managed by a state machine (IDLE, RUNNING, AUTOTUNING).
 * - Publishes context-aware JSON status to motor/status.
 * - Publishes detailed autotune results to motor/autotune/result.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Wi-Fi and MQTT credentials. If this file is missing, copy secrets.example.h
// to secrets.h and fill it in.
#include "secrets.h"

// LCD config (JHD162A + PCF8574 backpack)
#ifndef LCD_ADDR
#define LCD_ADDR 0x27  // common: 0x27 or 0x3F
#endif
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);

#define I2C_SDA_PIN 21
#define I2C_SCL_PIN 22  

// --- System State Machine ---
enum SystemMode {
  IDLE,
  RUNNING,
  AUTOTUNING
};
SystemMode currentMode = IDLE;
int lastPwmValue = 0; // Global variable to accurately track the last PWM value written

// --- MQTT & WiFi Configuration ---
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;
const char* mqtt_server = MQTT_SERVER;
const int mqtt_port = 8883;
const char* mqtt_user = MQTT_USER;
const char* mqtt_pass = MQTT_PASSWORD;

const char* emqx_ca_cert = \
"-----BEGIN CERTIFICATE-----\n" \
"MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh\n" \
"MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3\n" \
"d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH\n" \
"MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT\n" \
"MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j\n" \
"b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG\n" \
"9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI\n" \
"2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx\n" \
"1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ\n" \
"q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz\n" \
"tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ\n" \
"vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP\n" \
"BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV\n" \
"5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY\n" \
"1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4\n" \
"NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG\n" \
"Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91\n" \
"8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe\n" \
"pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl\n" \
"MrY=\n" \
"-----END CERTIFICATE-----\n";


// --- MQTT Topics ---
const char* topic_status = "motor/status";
const char* topic_command_setpoint = "motor/command/setpoint";
const char* topic_autotune_result = "motor/autotune/result";
const char* topic_ack_setpoint = "motor/ack/setpoint";  // NEW: acknowledge applied setpoint

// --- Global Objects ---
WiFiClientSecure espClient;
PubSubClient client(espClient);
unsigned long lastMsg = 0;
char msg[256];

// --- FORWARD DECLARATIONS ---
void reconnect();
void callback(char* topic, byte* payload, unsigned int length);

// ------------ Pins for your setup ------------
#define ENCODER_A 32
#define ENCODER_B 26
#define PWM_PIN   12
#define IN1_PIN   18
#define IN2_PIN   16

// ------------ Encoder / counts ------------
const int PPR = 600;
const int COUNTS_PER_REV = PPR * 4;
volatile long encoderCount = 0;
volatile uint8_t lastAB = 0;
const int8_t qdelta[16] = {0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0};

void IRAM_ATTR encoderISR() {
  uint8_t a = digitalRead(ENCODER_A);
  uint8_t b = digitalRead(ENCODER_B);
  uint8_t ab = (a << 1) | b;
  uint8_t idx = (lastAB << 2) | ab;
  encoderCount += qdelta[idx];
  lastAB = ab;
}

// ------------ Motor Calibration Data (Feedforward - Direct RPM to PWM) ------------
const int fwd_tableSize = 120;
float fwd_calibPWM[fwd_tableSize] = {0,
    2,
    4,
    6,
    9,
    11,
    13,
    15,
    17,
    19,
    21,
    24,
    26,
    28,
    30,
    32,
    34,
    36,
    39,
    41,
    43,
    45,
    47,
    49,
    51,
    54,
    56,
    58,
    60,
    62,
    64,
    66,
    69,
    71,
    73,
    75,
    77,
    79,
    81,
    84,
    86,
    88,
    90,
    92,
    94,
    96,
    99,
    101,
    103,
    105,
    107,
    109,
    111,
    114,
    116,
    118,
    120,
    122,
    124,
    126,
    129,
    131,
    133,
    135,
    137,
    139,
    141,
    144,
    146,
    148,
    150,
    152,
    154,
    156,
    159,
    161,
    163,
    165,
    167,
    169,
    171,
    174,
    176,
    178,
    180,
    182,
    184,
    186,
    189,
    191,
    193,
    195,
    197,
    199,
    201,
    204,
    206,
    208,
    210,
    212,
    214,
    216,
    219,
    221,
    223,
    225,
    227,
    229,
    231,
    234,
    236,
    238,
    240,
    242,
    244,
    246,
    249,
    251,
    253,
    255};
float fwd_calibRPM[fwd_tableSize] = {0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    15.023,
    25.269,
    32.485,
    40.031,
    48.338,
    60.346,
    68.638,
    77.192,
    86.115,
    95.377,
    103.946,
    111.831,
    123.677,
    130.569,
    137.969,
    145.754,
    151.262,
    156.531,
    163.015,
    170.915,
    176.346,
    180.762,
    184.931,
    189.346,
    193.723,
    197.154,
    202.669,
    206.346,
    209.177,
    212.292,
    215.238,
    218.408,
    220.6,
    224.3,
    227.45,
    229.485,
    231.646,
    234.369,
    236.169,
    238.038,
    241.669,
    243.969,
    246.223,
    248.285,
    250.538,
    252.762,
    254.262,
    256.031,
    257.408,
    259.015,
    260.746,
    261.269,
    262.731,
    264.277,
    266.9,
    268.062,
    269.169,
    270.792,
    271.415,
    272.031,
    272.992,
    274.523,
    275.631,
    276.738,
    277.685,
    278.823,
    278.969,
    279.385,
    280.508,
    281.446,
    281.746,
    282.331,
    282.869,
    283.377,
    284.085,
    284.792,
    285.585,
    286.146,
    286.477,
    286.854,
    287.438,
    287.969,
    288.8,
    289.6,
    290.4,
    290.962,
    291.431,
    291.431,
    291.538,
    292.208,
    293.031,
    293.469,
    293.962,
    294.285,
    294.969,
    295.192,
    295.838,
    296.408,
    296.662,
    297.292,
    297.331,
    297.554,
    297.923,
    298.715,
    299.815,
    299.946,
    303.392};

const int rev_tableSize = 120;
float rev_calibPWM[rev_tableSize] = {0,
    2,
    4,
    6,
    9,
    11,
    13,
    15,
    17,
    19,
    21,
    24,
    26,
    28,
    30,
    32,
    34,
    36,
    39,
    41,
    43,
    45,
    47,
    49,
    51,
    54,
    56,
    58,
    60,
    62,
    64,
    66,
    69,
    71,
    73,
    75,
    77,
    79,
    81,
    84,
    86,
    88,
    90,
    92,
    94,
    96,
    99,
    101,
    103,
    105,
    107,
    109,
    111,
    114,
    116,
    118,
    120,
    122,
    124,
    126,
    129,
    131,
    133,
    135,
    137,
    139,
    141,
    144,
    146,
    148,
    150,
    152,
    154,
    156,
    159,
    161,
    163,
    165,
    167,
    169,
    171,
    174,
    176,
    178,
    180,
    182,
    184,
    186,
    189,
    191,
    193,
    195,
    197,
    199,
    201,
    204,
    206,
    208,
    210,
    212,
    214,
    216,
    219,
    221,
    223,
    225,
    227,
    229,
    231,
    234,
    236,
    238,
    240,
    242,
    244,
    246,
    249,
    251,
    253,
    255
  };
float rev_calibRPM[rev_tableSize] = {0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    0.0,
    22.254,
    65.354,
    74.931,
    83.546,
    92.023,
    99.975,
    110.108,
    122.477,
    130.708,
    137.838,
    145.485,
    152.146,
    157.392,
    163.369,
    171.508,
    176.308,
    180.346,
    186.062,
    191.138,
    195.631,
    199.462,
    199.992,
    200.008,
    209.423,
    215.492,
    218.231,
    221.215,
    224.354,
    227.669,
    229.292,
    230.031,
    232.031,
    234.092,
    236.477,
    238.277,
    240.192,
    242.362,
    244.254,
    245.815,
    247.885,
    249.5,
    250.338,
    252.762,
    254.785,
    255.623,
    257.262,
    257.708,
    258.815,
    260.123,
    260.869,
    261.808,
    263.646,
    265.577,
    266.6,
    268.192,
    268.969,
    269.523,
    270.269,
    271.046,
    271.731,
    272.8,
    273.715,
    274.115,
    275.438,
    275.731,
    276.138,
    276.792,
    277.246,
    277.9,
    279.146,
    280.015,
    280.192,
    280.462,
    280.585,
    280.715,
    280.6,
    280.923,
    281.569,
    281.8,
    282.215,
    282.838,
    283.369,
    283.877,
    284.054,
    284.777,
    285.223,
    285.023,
    286.031,
    287.762,
    289.015,
    288.892,
    289.723,
    290.277,
    290.7,
    291.431,
    292.1,
    292.685,
    292.869,
    293.123,
    293.785,
    294.215,
    297.069};

float interpolate(float input, const float outputTable[], const float inputTable[], int tableSize) {
    if (input <= inputTable[0]) return outputTable[0];
    if (input >= inputTable[tableSize - 1]) return outputTable[tableSize - 1];
    for (int i = 0; i < tableSize - 1; ++i) {
        if (input >= inputTable[i] && input <= inputTable[i + 1]) {
            float t = (input - inputTable[i]) / (inputTable[i + 1] - inputTable[i]);
            return outputTable[i] + t * (outputTable[i + 1] - outputTable[i]);
        }
    }
    return outputTable[0]; // Should not be reached
}

float pwmFromRPM(float rpm) {
  float absRpm = fabs(rpm);
  if (rpm > 0) return interpolate(absRpm, fwd_calibPWM, fwd_calibRPM, fwd_tableSize);
  else if (rpm < 0) return interpolate(absRpm, rev_calibPWM, rev_calibRPM, rev_tableSize);
  else return 0.0f;
}

// ------------ Power Model (Watts from PWM) ------------
// NOTE: These are EXAMPLE values. Measure your motor's actual current draw
// at different PWM levels for accurate energy tracking.
// Power (Watts) = Voltage (12V) * Current (Amps)
const int power_tableSize = 13;
// PWM values used for calibration
float power_calibPWM[power_tableSize] = {0, 20, 40, 60, 80, 100, 120, 140, 160, 180, 200, 225, 255};
// Measured power consumption in Watts at each PWM step
// Base consumption (~0.5W) is ESP32 + LCD, motor adds more as PWM increases
float power_calibWatts[power_tableSize] = {0.5, 0.8, 1.5, 2.4, 3.5, 4.5, 5.6, 6.8, 7.9, 9.0, 9.8, 10.6, 11.5};

float wattsFromPWM(int pwm) {
  int absPwm = abs(pwm);
  if (absPwm == 0) return power_calibWatts[0]; // Base power (ESP32 + LCD)
  return interpolate((float)absPwm, power_calibWatts, power_calibPWM, power_tableSize);
}

// ------------ System & Timing Parameters ------------
const int maxPWM = 255;
unsigned long lastMeasurementMs = 0;
const unsigned long measurementIntervalMs = 20;
unsigned long lastControlMs = 0;
const unsigned long controlIntervalMs = 100;
float rpmFiltered = 0.0f;
const float alpha = 0.4f;
volatile float targetRPM = 0.0f;

// --- LCD update timing ---
unsigned long lastLcdMs = 0;
const unsigned long lcdIntervalMs = 500;

// ------------ PID Gains (Initialized to 0 - Autotune REQUIRED) ------------
double Kp = 0.0, Ki_fwd = 0.0, Ki_rev = 0.0, Kd = 0.0;
double integral = 0.0, prevError = 0.0;
const double integralLimit = maxPWM;
double prevMeasurement = 0.0, dFiltered = 0.0;
const double dFilterAlpha = 0.2;
bool lastOutputSaturated = false;

// ------------ Autotuning Parameters (Full configuration from Code2) ------------
bool autotuneRunning = false;
double outputAmplitude = 40.0;
double autotuneSetpoint = 100.0;
const int TUNE_CYCLES = 20;
int tuneCyclesTarget = TUNE_CYCLES;
static unsigned long autotuneStartTime = 0;
static int amplitudeBoostSteps = 0;
bool autotuneJustStarted = false;
bool feedforwardDuringAutotune = true; // <<< ADVANCED CONFIG RETAINED
const float crossingHysteresis = 3.0f;
const float minPeakToPeakForValid = 6.0f;
const int EXTRA_DISCARD_CYCLES = 1;
double Ku, Tu;

// -------- Multi-Run Autotune (Full configuration from Code2) --------
bool multiRunAutotune = false;
int  multiRoundsTotal = 5;
int  multiCyclesPerRound = 10;
int  multiCurrentRound = 0;
double accumKp = 0.0, accumKi = 0.0, accumKd = 0.0;

// ------------ Helper Functions ------------
void stopMotor() {
  digitalWrite(IN1_PIN, HIGH);
  digitalWrite(IN2_PIN, HIGH);
  analogWrite(PWM_PIN, 0);
  lastPwmValue = 0; // Update global PWM tracker
}

void setMotor(int pwm, bool forward) {
  if (pwm < 0) pwm = 0;
  if (pwm > maxPWM) pwm = maxPWM;
  lastPwmValue = forward ? pwm : -pwm; // Update global PWM tracker

  if (forward) {
    digitalWrite(IN1_PIN, HIGH);
    digitalWrite(IN2_PIN, LOW);
  } else {
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, HIGH);
  }
  analogWrite(PWM_PIN, pwm);
}

// LCD Helper Functions
void lcdPrintRow(uint8_t row, const String& s) {
  lcd.setCursor(0, row);
  String out = s;
  if (out.length() < 16) {
    // Pad with spaces
    while (out.length() < 16) out += ' ';
  } else if (out.length() > 16) {
    out = out.substring(0, 16);
  }
  lcd.print(out);
}

void updateLCD() {
  // Row 0: MODE | setpoint
  String modeStr = (currentMode == RUNNING) ? "RUN" : (currentMode == AUTOTUNING ? "ATN" : "IDLE");
  int sp = (currentMode == AUTOTUNING) ? (int)autotuneSetpoint : (int)targetRPM;
  String row0 = modeStr + " SP:" + String(sp);
  lcdPrintRow(0, row0);

  // Row 1: RPM and PWM
  String row1 = "RPM:" + String((int)rpmFiltered) + " PWM:" + String(abs(lastPwmValue));
  lcdPrintRow(1, row1);
}


// ------------ Core Logic Functions ------------
void updateRPM() {
  noInterrupts();
  long cnt = encoderCount;
  encoderCount = 0;
  interrupts();
  unsigned long now = millis();
  unsigned long elapsed = now - lastMeasurementMs;
  lastMeasurementMs = now;
  float revolutions = (float)cnt / (float)COUNTS_PER_REV;
  float rpm = (elapsed > 0) ? (revolutions * 60000.0f / (float)elapsed) : 0.0f;
  rpmFiltered = (rpmFiltered == 0.0f) ? rpm : (alpha * rpm + (1.0f - alpha) * rpmFiltered);
}

void runAutotune() {
  // Relay-based autotune logic adapted to our multi-round framework
  static unsigned long lastCrossingTime = 0;
  static float lastRpm = 0.0f;
  static float peakRpm = 0.0f;
  static float troughRpm = 0.0f;
  static int crossings = 0;
  static int validCycles = 0;      // number of cycles accumulated for averaging
  static double sum_Tu_ms = 0.0;   // sum of oscillation periods (ms)
  static double sum_a = 0.0;       // sum of oscillation amplitudes (RPM)

  if (autotuneJustStarted) {
    autotuneJustStarted = false;
    lastCrossingTime = 0;
    lastRpm = rpmFiltered;
    peakRpm = rpmFiltered;
    troughRpm = rpmFiltered;
    crossings = 0;
    validCycles = 0;
    sum_Tu_ms = 0.0;
    sum_a = 0.0;
    Serial.println("[Autotune] Reset (relay method)");
  }

  // Apply relay: oscillate PWM around feedforward for the autotune setpoint
  int pwmFF = (int)(feedforwardDuringAutotune ? pwmFromRPM(autotuneSetpoint) : 0);
  int amp = (int)outputAmplitude; // relay amplitude in PWM counts
  int pwmVal = (rpmFiltered < autotuneSetpoint) ? (pwmFF + amp) : (pwmFF - amp);
  if (pwmVal < 0) pwmVal = 0;
  if (pwmVal > maxPWM) pwmVal = maxPWM;
  setMotor(pwmVal, true); // autotune forward-only

  // Track peak and trough
  if (rpmFiltered > peakRpm) peakRpm = rpmFiltered;
  if (rpmFiltered < troughRpm) troughRpm = rpmFiltered;

  // Detect setpoint crossing (rising through setpoint)
  if (lastRpm < autotuneSetpoint && rpmFiltered >= autotuneSetpoint) {
    unsigned long now = millis();
    if (lastCrossingTime > 0) {
      long period_Tu = (long)(now - lastCrossingTime); // ms between successive upward crossings
      crossings++;
      if (crossings > 2) { // discard first two to stabilize
        sum_Tu_ms += period_Tu;
        sum_a += (peakRpm - troughRpm) / 2.0; // amplitude (RPM)
        validCycles++;
      }
    }
    lastCrossingTime = now;
    // reset bounds for next half-cycle
    troughRpm = peakRpm;
  }
  lastRpm = rpmFiltered;

  // Optional concise tuning trace
  Serial.print("[AT] sp="); Serial.print(autotuneSetpoint,1);
  Serial.print(" rpm="); Serial.print(rpmFiltered,1);
  Serial.print(" pwm="); Serial.print(pwmVal);
  Serial.print(" cyc="); Serial.println(validCycles);

  // Finish this round when we have enough valid cycles
  if (validCycles >= tuneCyclesTarget) {
    stopMotor();

    // Compute Ku and Tu using averaged values
    double avg_Tu_ms = (validCycles > 0) ? (sum_Tu_ms / (double)validCycles) : 0.0;
    double avg_a = (validCycles > 0) ? (sum_a / (double)validCycles) : 0.0;
    if (avg_Tu_ms <= 0.0 || avg_a <= 1e-6) {
      Serial.println("[Autotune] Failed: invalid oscillation metrics.");
      autotuneRunning = false; currentMode = IDLE; return;
    }
    double Tu_sec = avg_Tu_ms / 1000.0;
    double Ku_local = (4.0 * (double)amp) / (PI * avg_a);

    // Tyreus–Luyben style gains (as in our code)
    double tlKp = (Ku_local / 2.2) * 0.85;
    double tlKi = tlKp / (2.2 * Tu_sec);
    double tlKd = tlKp * (Tu_sec / 6.3);

    // Report round complete
    snprintf(msg, 256, "{\"event\":\"autotune_round_complete\", \"round\":%d, \"totalRounds\":%d, \"validCycles\":%d, \"Kp\":%.4f, \"Ki\":%.4f, \"Kd\":%.4f}",
             multiRunAutotune ? multiCurrentRound + 1 : 1,
             multiRunAutotune ? multiRoundsTotal : 1,
             validCycles, tlKp, tlKi, tlKd);
    client.publish(topic_autotune_result, msg);

    if (multiRunAutotune) {
      // Accumulate and proceed to next round if needed
      accumKp += tlKp; accumKi += tlKi; accumKd += tlKd;
      multiCurrentRound++;
      Serial.print("[Multi-Run] Finished round "); Serial.print(multiCurrentRound);
      Serial.print(" / "); Serial.println(multiRoundsTotal);
      if (multiCurrentRound < multiRoundsTotal) {
        Serial.println("[Multi-Run] Starting next round immediately...");
        autotuneJustStarted = true; // reset internal state for next round
        // keep autotuneRunning=true and currentMode as AUTOTUNING
      } else {
        // Average and apply
        double avgKp = accumKp / (double)multiRoundsTotal;
        double avgKi = accumKi / (double)multiRoundsTotal;
        double avgKd = accumKd / (double)multiRoundsTotal;
        Kp = avgKp; Ki_fwd = avgKi; Ki_rev = avgKi; Kd = avgKd;

        snprintf(msg, 256, "{\"event\":\"autotune_summary\", \"avgKp\":%.4f, \"avgKi\":%.4f, \"avgKd\":%.4f}",
                 avgKp, avgKi, avgKd);
        client.publish(topic_autotune_result, msg);

        multiRunAutotune = false;
        autotuneRunning = false;
        currentMode = IDLE;
        targetRPM = 0;
        Serial.println("[Autotune] Averaged gains applied. Waiting 5s...");
        delay(5000);
      }
    } else {
      // Single run: apply immediately (kept for completeness)
      Kp = tlKp; Ki_fwd = tlKi; Ki_rev = tlKi; Kd = tlKd;
      autotuneRunning = false;
      currentMode = IDLE;
      targetRPM = 0;
      Serial.println("[Autotune] Gains applied. Waiting 5s...");
      delay(5000);
    }
  }
}

void runPIDControl(double dt) {
  if (abs(targetRPM) < 0.1) {
    stopMotor();
    integral = 0; prevError = 0; dFiltered = 0; prevMeasurement = rpmFiltered; lastOutputSaturated = false;
    currentMode = IDLE;
    return;
  }

  // NEW: Allow feedforward-only when gains are zero (so motor can spin before autotune)
  bool gainsZero = (abs(Kp) < 1e-9 && abs(Ki_fwd) < 1e-9 && abs(Kd) < 1e-9);
  if (gainsZero) {
    float pwmFF = pwmFromRPM(targetRPM);
    int pwmVal = (int)fabs(pwmFF);
    if (pwmVal > maxPWM) pwmVal = maxPWM;
    setMotor(pwmVal, targetRPM > 0);
    // Minimal logging for clarity
    Serial.print("[FF-only] Target: "); Serial.print(targetRPM,1);
    Serial.print(" Actual: "); Serial.print(rpmFiltered,1);
    Serial.print(" PWM: "); Serial.println(pwmVal);
    return;
  }
 
  if (abs(Kp) < 1e-9 && abs(Ki_fwd) < 1e-9) {
    Serial.println("PID gains are zero. Please run autotune (send 9999).");
    stopMotor();
    return;
  }

  double measurement = rpmFiltered;
  double error = targetRPM - measurement;
 
  if (!lastOutputSaturated || (lastOutputSaturated && ((error > 0 && prevError < 0) || (error < 0 && prevError > 0)))) {
    integral += error * dt;
    if (integral > integralLimit) integral = integralLimit;
    if (integral < -integralLimit) integral = -integralLimit;
  }
 
  double dMeas = (dt > 0) ? (measurement - prevMeasurement) / dt : 0.0;
  double derivative = -dMeas;
  dFiltered = dFilterAlpha * derivative + (1.0 - dFilterAlpha) * dFiltered;
 
  // Reduce PID gains at low RPM to improve stability and steady-state accuracy
  double gainScale = 1.0;
  if (abs(targetRPM) <= 50.0) {
    gainScale = 0.3;
  } else if (abs(targetRPM) <= 60.0) {
    gainScale = 0.5;
  } else if (abs(targetRPM) <= 90.0) {
    gainScale = 0.7;
  } else if (abs(targetRPM) <= 100.0) {
    gainScale = 0.8;
  } else {
    gainScale = 1.0;
  }  
  double current_Ki = (targetRPM >= 0) ? Ki_fwd : Ki_rev;
  double pwmPID = (Kp * gainScale) * error + (current_Ki * gainScale) * integral + (Kd * gainScale) * dFiltered;
  prevError = error; prevMeasurement = measurement;
 
  float pwmFF = pwmFromRPM(targetRPM);
  double pwmCmd = (targetRPM >= 0) ? (pwmFF + pwmPID) : (pwmFF - pwmPID);
 
  int pwmVal = (int)pwmCmd;
  if (pwmVal < 0) pwmVal = 0;
  if (pwmVal > maxPWM) pwmVal = maxPWM;
 
  lastOutputSaturated = (pwmVal == 0 || pwmVal == maxPWM);
  setMotor(pwmVal, targetRPM > 0);

  // --- Detailed serial logging from Code2 retained ---
  Serial.print("Target: "); Serial.print(targetRPM, 1);
  Serial.print(", Actual: "); Serial.print(rpmFiltered, 1);
  Serial.print(", Error: "); Serial.print(error, 1);
  Serial.print(", PwmCmd: "); Serial.print(pwmCmd, 2);
  Serial.print(", PWM: "); Serial.println(pwmVal);
}


// --- MQTT Functions ---
// --- MQTT Functions ---

// Helper to safely parse command and log
bool parseSetpointCommand(const char* payload, float &out) {
  // Trim leading/trailing whitespace
  String p = String(payload);
  p.trim();

  // Try plain number first
  char* endptr = nullptr;
  out = strtof(p.c_str(), &endptr);

  // If nothing parsed, fail
  if (endptr == p.c_str()) {
    return false;
  }
  return true;
}

void callback(char* topic, byte* payload, unsigned int length) {
  char payloadStr[length + 1];
  memcpy(payloadStr, payload, length);
  payloadStr[length] = '\0';

  Serial.printf("Message arrived [%s] '%s'\n", topic, payloadStr);

  if (String(topic).equals(topic_command_setpoint)) {
    float value = 0.0f;
    bool ok = parseSetpointCommand(payloadStr, value);
    if (!ok) {
      Serial.println("[MQTT] Could not parse setpoint.");
      return;
    }

    // Robust autotune trigger: accept 9999, 9999.0, ~9999 tolerance
    if (fabs(value - 9999.0f) < 0.5f) {
      if (!autotuneRunning) {
        stopMotor();
        multiRunAutotune = true;
        accumKp = accumKi = accumKd = 0.0;
        multiCurrentRound = 0;
        tuneCyclesTarget = multiCyclesPerRound;
        autotuneRunning = true;
        autotuneJustStarted = true;
        currentMode = AUTOTUNING;
        Serial.println("\n[MQTT] Starting Autotune...");
      }
    } else {
      // Regular setpoint
      if (autotuneRunning) {
        autotuneRunning = false;
        stopMotor();
      }
      targetRPM = value;
      integral = 0; prevError = 0;
      currentMode = (abs(targetRPM) > 0.1) ? RUNNING : IDLE;

      // Detailed log + ACK
      Serial.print("[MQTT] Setpoint accepted: "); Serial.println(targetRPM, 3);
      snprintf(msg, 256, "{\"appliedSetpoint\":%.3f}", (double)targetRPM);
      client.publish(topic_ack_setpoint, msg);
    }
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    String clientId = "esp32-motor-client-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass)) {
      Serial.println("connected");
      client.subscribe(topic_command_setpoint);
    } else {
      Serial.printf("failed, rc=%d try again in 5 seconds\n", client.state());
      delay(5000);
    }
  }
}

// ------------ Main Setup and Loop ------------
void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\nPID Controller V4.0 + V7.0 (Corrected MQTT Merge)");
  Serial.println("Send '9999' for autotune.");

  // LCD init
  Wire.begin();               // SDA=21, SCL=22 on ESP32 by default
  lcd.init();
  lcd.backlight();  // Turn off backlight for dark theme (text visible in ambient light)
  lcdPrintRow(0, "Booting...");
  lcdPrintRow(1, "WiFi...");
 
  pinMode(ENCODER_A, INPUT_PULLUP);
  pinMode(ENCODER_B, INPUT_PULLUP);
  lastAB = (digitalRead(ENCODER_A) << 1) | digitalRead(ENCODER_B);
  attachInterrupt(digitalPinToInterrupt(ENCODER_A), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENCODER_B), encoderISR, CHANGE);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  pinMode(PWM_PIN, OUTPUT);
  stopMotor();
 
  // --- WiFi & MQTT Setup ---
  Serial.printf("Connecting to %s\n", ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nWiFi connected");
  Serial.print("IP address: "); Serial.println(WiFi.localIP());
  lcdPrintRow(0, "WiFi OK");
  lcdPrintRow(1, WiFi.localIP().toString());

  configTime(0, 0, "pool.ntp.org");
  Serial.print("Waiting for time to be set");
  struct tm timeinfo;
  while (!getLocalTime(&timeinfo)) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nTime is set.");

  espClient.setCACert(emqx_ca_cert);
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  lastMeasurementMs = millis();
  lastControlMs = millis();
  currentMode = IDLE;
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // Serial commands still work for local debugging
  if (Serial.available()) {
    float command = Serial.parseFloat();
    // This logic mirrors the MQTT callback
    if (command >= 9998.5 && command <= 9999.5) {
        if (!autotuneRunning) {
            stopMotor();
            multiRunAutotune = true; accumKp = 0; accumKi = 0; accumKd = 0; multiCurrentRound = 0;
            tuneCyclesTarget = multiCyclesPerRound;
            autotuneRunning = true; autotuneJustStarted = true;
            currentMode = AUTOTUNING;
            Serial.println("\nStarting Autotune (Serial)...");
            // Publish ACK
            snprintf(msg, 256, "{\"command\":\"autotune\", \"applied\":true}");
            client.publish(topic_ack_setpoint, msg);
        }
    } else {
        if (autotuneRunning) { autotuneRunning = false; stopMotor(); }
        targetRPM = command;
        integral = 0; prevError = 0;
        currentMode = (abs(targetRPM) > 0.1) ? RUNNING : IDLE;
        Serial.print("Serial setpoint: "); Serial.println(targetRPM);
        // Publish ACK
        snprintf(msg, 256, "{\"command\":\"setpoint\", \"applied\":%.1f}", targetRPM);
        client.publish(topic_ack_setpoint, msg);
    }
    while (Serial.available()) { Serial.read(); }
  }

  if (millis() - lastMeasurementMs >= measurementIntervalMs) {
    updateRPM();
  }

  if (millis() - lastControlMs >= controlIntervalMs) {
    unsigned long elapsed = millis() - lastControlMs;
    lastControlMs = millis();
    if (autotuneRunning) {
      runAutotune();
    } else {
      runPIDControl((double)elapsed / 1000.0);
    }
  }
 
  // Update LCD display
  if (millis() - lastLcdMs >= lcdIntervalMs) {
    lastLcdMs = millis();
    updateLCD();
  }
 
  // --- STATE-AWARE MQTT PUBLISHER ---
  unsigned long now = millis();
  if (now - lastMsg > 200) {
    lastMsg = now;
    
    // Calculate current power consumption
    float currentPower = wattsFromPWM(lastPwmValue);
   
    switch (currentMode) {
      case IDLE:
        snprintf(msg, 256, "{\"mode\":\"IDLE\", \"actualRPM\":%.1f, \"power\":%.2f}", rpmFiltered, currentPower);
        break;
     
      case RUNNING:
        snprintf(msg, 256, "{\"mode\":\"RUNNING\", \"targetRPM\":%.1f, \"actualRPM\":%.1f, \"pwm\":%d, \"power\":%.2f}",
                 (float)targetRPM, rpmFiltered, lastPwmValue, currentPower);
        break;
     
      case AUTOTUNING:
        snprintf(msg, 256, "{\"mode\":\"AUTOTUNING\", \"setpoint\":%.1f, \"actualRPM\":%.1f, \"status\":\"Oscillating...\", \"power\":%.2f}",
                 autotuneSetpoint, rpmFiltered, currentPower);
        break;
    }
    client.publish(topic_status, msg);
  }
}