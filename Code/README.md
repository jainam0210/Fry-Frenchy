# Code Directory

This directory contains all the source code for the **DC Motor PID Control & Smart Fan System** project. The system consists of ESP32 firmware, calibration tools, and two web-based React dashboards for monitoring and control.

---

## 📁 Directory Structure

```
Code/
├── Calibration Code/       # Motor calibration tools
├── ESP32 Code/            # Main ESP32 firmware
├── PID Dashboard/         # Real-time motor control dashboard
└── Smart Fan Dashboard/   # Climate-aware fan control dashboard
```

---

## 🔧 Calibration Code

### Overview
Tools for collecting motor calibration data to create accurate PWM-to-RPM lookup tables used for feedforward control.

### Files
- **`calibrate.ino`** - Arduino sketch for ESP32 that runs the motor in open-loop mode
- **`calibrate_collect.py`** - Python script that automates calibration data collection

### Features
- Sweeps PWM values from 0-255 in configurable steps (default: 120 points)
- Records voltage equivalent, RPM average, and RPM standard deviation
- Supports both forward and reverse direction calibration
- Outputs data in CSV and JSON formats for easy integration
- Statistical analysis with multiple samples per PWM value

### Hardware Setup
- **Encoder Pins**: A=GPIO32, B=GPIO26 (600 PPR encoder with quadrature)
- **Motor Driver**: PWM=GPIO12, IN1=GPIO18, IN2=GPIO16, STBY=GPIO33

### Usage

1. **Flash the calibration sketch to ESP32:**
   ```bash
   # Upload calibrate.ino via Arduino IDE or PlatformIO
   ```

2. **Run the Python collector script:**
   ```bash
   # Install dependencies
   pip install pyserial
   
   # Auto-detect port and collect forward direction (120 steps)
   python3 calibrate_collect.py --direction forward
   
   # Collect both directions with user prompt between
   python3 calibrate_collect.py --both
   
   # Custom configuration
   python3 calibrate_collect.py --direction forward --steps 150 --settle 1.5 --collect 1.5
   ```

3. **Output files:**
   - `calibration_forward.csv` - Spreadsheet-compatible data
   - `calibration_forward.json` - Arrays ready for code integration
   - Similar files for reverse direction if collected

### Parameters
- `--port`: Serial port (auto-detected if omitted)
- `--steps`: Number of PWM steps (default: 120)
- `--min`, `--max`: PWM range (default: 0-255)
- `--settle`: Stabilization time per step in seconds (default: 1.2s)
- `--collect`: Data collection duration per step (default: 1.2s)
- `--direction`: `forward` or `reverse`
- `--both`: Collect both directions sequentially

---