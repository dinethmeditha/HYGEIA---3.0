<div align="center">

# 🏥 HYGEIA 3.0
### Intelligent Wearable Patient Monitoring & Medication Management System

[![Live Demo](https://img.shields.io/badge/🌐_Live_Demo-Visit_Dashboard-2ea44f?style=for-the-badge)](https://hygeia-48aa8.web.app)
[![License](https://img.shields.io/badge/License-MIT-blue?style=for-the-badge)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-ESP32-orange?style=for-the-badge)](https://www.espressif.com/)
[![AI Model](https://img.shields.io/badge/AI-CNN--BiLSTM-purple?style=for-the-badge)](Hygeia-3.0%20ML/)
[![Firebase](https://img.shields.io/badge/Backend-Firebase-yellow?style=for-the-badge)](https://firebase.google.com/)

---

*HYGEIA 3.0 is a real-time, AI-powered patient monitoring platform combining wearable biosensor hardware, a cloud-connected medication dispenser, a machine-learning health classifier, and a multi-patient web dashboard — all linked through Firebase and instant Telegram emergency alerts.*

---

**[🌐 Live Demo](https://hygeia-48aa8.web.app)** · **[📦 Download Project](#-download)** · **[🚀 Quick Start](#-quick-start)**

</div>

---

## 📋 Table of Contents

1. [Project Overview](#-project-overview)
2. [System Architecture](#-system-architecture)
3. [Hardware Components](#-hardware-components)
4. [Firestore Data Model](#-firestore-data-model)
5. [Data Flow — End to End](#-data-flow--end-to-end)
6. [Multi-Patient Management](#-multi-patient-management)
7. [AI Health Classification (ML)](#-ai-health-classification-ml)
8. [Telegram Emergency Alerts](#-telegram-emergency-alerts)
9. [Web Dashboard](#-web-dashboard)
10. [Quick Start](#-quick-start)
11. [Configuration Reference](#-configuration-reference)
12. [Download](#-download)

---

## 🔭 Project Overview

HYGEIA 3.0 is a full-stack IoT healthcare system designed for ward-level patient monitoring. It addresses three core problems simultaneously:

| Problem | HYGEIA Solution |
|---|---|
| Nurses can't continuously watch every patient | Smart Glove streams live vitals to a cloud dashboard, visible from any browser |
| Medication is given late or missed | Medicine Supply Unit autonomously dispenses on a cloud-scheduled timetable |
| Emergencies go unnoticed in busy wards | AI classifier + Telegram bot sends instant alerts to multiple caregivers |
| Patient records are scattered | Web dashboard centralises every patient's profile, vitals history and medication schedule |

### Key Capabilities at a Glance

- **Real-time vitals streaming** — Heart rate (BPM), SpO₂, and body temperature updated every second to the cloud
- **AI-powered health classification** — CNN-BiLSTM model classifies patient state as *Normal / Warning / Critical* with **90.91% accuracy**
- **Automated medication dispensing** — Stepper-motor dispenser triggered by a cloud schedule or a one-tap manual command from the web
- **Emergency messaging** — Patient presses one of 8 physical buttons on the glove; a Telegram message with full vitals is sent instantly to all registered caregivers
- **Multi-patient dashboard** — Unlimited patients, each linked to their own device, managed from a single web interface
- **Persistent history** — Every vitals snapshot is logged to Firestore for trend analysis and clinical review

---

## 🏗 System Architecture

The system is composed of four layers: **Edge Hardware**, **Wireless Transport**, **Cloud Backend**, and **User Interfaces**.

```
┌─────────────────────────────────────────────────────────────────────────┐
│                        HYGEIA 3.0 — SYSTEM ARCHITECTURE                  │
└─────────────────────────────────────────────────────────────────────────┘

  ┌─────────────────────┐          ┌──────────────────────┐
  │   SMART GLOVE       │          │  MEDICINE SUPPLY     │
  │   (ESP32 Wearable)  │          │  UNIT (ESP32)        │
  │                     │          │                      │
  │  ┌───────────────┐  │  ESP-NOW │  ┌────────────────┐  │
  │  │ MAX30102      │  │◄────────►│  │ Stepper Motor  │  │
  │  │ BPM / SpO2    │  │  (Local  │  │ Dispenser      │  │
  │  ├───────────────┤  │  RF Link)│  ├────────────────┤  │
  │  │ DS18B20       │  │          │  │ Slot LEDs x12  │  │
  │  │ Temperature   │  │          │  └────────────────┘  │
  │  ├───────────────┤  │          │                      │
  │  │ SH1106 OLED   │  │          └──────────┬───────────┘
  │  ├───────────────┤  │                     │ HTTPS / REST
  │  │ 8x MSG Buttons│  │                     │ (Firestore)
  │  ├───────────────┤  │                     ▼
  │  │ Vibration     │  │        ┌─────────────────────────┐
  │  │ Motor         │  │        │    FIREBASE FIRESTORE   │
  │  └───────────────┘  │        │    (Cloud Database)     │
  └─────────┬───────────┘        │                         │
            │ HTTPS / REST       │  patients/{patientId}   │
            │ (Firestore +       │  devices/{deviceId}/    │
            │  Telegram)         │    iot/vitals           │
            │                    │    iot/dispenser        │
            │                    │    iot/schedule         │
            │                    │    history/{timestamp}  │
            └───────────────────►│                         │
                                 └────────────┬────────────┘
                                              │ Real-time onSnapshot
                                              │ listeners (SDK)
                                              ▼
                      ┌───────────────────────────────────────┐
                      │         WEB DASHBOARD (Browser)       │
                      │                                       │
                      │  patients.html — Patient List / CRUD  │
                      │  patient.html  — Patient Profile      │
                      │  index.html    — Live IoT Dashboard   │
                      └───────────────────────────────────────┘
                                              │
                                              │ Telegram Bot API
                                              ▼
                      ┌───────────────────────────────────────┐
                      │         TELEGRAM (Emergency Alerts)   │
                      │  Instant push to N caregivers         │
                      └───────────────────────────────────────┘
```

### Component Interaction Map

```mermaid
graph TD
    subgraph Hardware
        SG[Smart Glove ESP32]
        MU[Medicine Unit ESP32]
    end

    subgraph Sensors
        MAX[MAX30102\nBPM / SpO2]
        DS[DS18B20\nTemperature]
        BTN[8x Message\nButtons]
    end

    subgraph Actuators
        OLED[SH1106 OLED\nDisplay]
        VIB[Vibration Motor]
        STEP[Stepper Motor\nDispenser]
        LED[Status LEDs]
    end

    subgraph Cloud
        FS[(Firebase\nFirestore)]
        AUTH[Firebase\nAuth]
    end

    subgraph Interfaces
        WEB[Web Dashboard\n3 HTML pages]
        TG[Telegram Bot\nEmergency Alerts]
    end

    subgraph AI
        ML[CNN-BiLSTM\nHealth Classifier]
    end

    MAX -->|Pulse + IR| SG
    DS -->|Temperature| SG
    BTN -->|Button Press| SG

    SG -->|Live Vitals\nHTTPS PATCH| FS
    SG -->|History Log\nHTTPS PUT| FS
    SG -->|Emergency Alert\nHTTPS POST| TG
    SG -->|Vibration Signal\nESP-NOW| MU
    MU -->|Dispense Status\nHTTPS PATCH| FS

    FS -->|Schedule Config\nonSnapshot| MU
    FS -->|Manual Trigger\nonSnapshot| MU
    FS -->|Live Vitals\nonSnapshot| WEB
    FS -->|Patient Profiles\nonSnapshot| WEB
    FS -->|History Data\ngetDocs| WEB

    AUTH -->|ID Token| SG
    AUTH -->|ID Token| WEB

    WEB -->|Schedule Commands\nupdateDoc| FS
    WEB -->|Patient CRUD\naddDoc / updateDoc| FS

    SG -.->|Raw vitals\nfor training| ML
    ML -.->|Trained model\n.h5 file| SG

    SG -->|Vitals + Status| OLED
    MU -->|Dispense Signal| VIB
    MU -->|Motor Drive| STEP
    MU -->|Dispense Confirm| LED
```

---

## 🔧 Hardware Components

### Smart Glove (Wearable Unit)

| Component | Purpose | Interface |
|---|---|---|
| **ESP32** | Main microcontroller — WiFi, ESP-NOW, compute | — |
| **MAX30102** | Pulse oximeter — measures BPM and SpO₂ | I²C |
| **DS18B20** | Waterproof temperature sensor | 1-Wire (GPIO 4) |
| **SH1106 OLED** | 128×64 display — live vitals dashboard | I²C (0x3C) |
| **8× Tactile Buttons** | Pre-programmed patient message buttons | GPIO 13,12,14,27,26,25,33,32 |
| **Vibration Motor** | Medication reminder (triggered by medicine unit) | GPIO 5 |
| **LED Indicator** | Alert and acknowledgement feedback | GPIO 2 |

**Pin Summary:**

```
ESP32 Smart Glove
─────────────────────────────────────────
GPIO  2  →  LED indicator
GPIO  4  →  DS18B20 (1-Wire data)
GPIO  5  →  Vibration motor
GPIO 13  →  Button 1
GPIO 12  →  Button 2
GPIO 14  →  Button 3
GPIO 27  →  Button 4
GPIO 26  →  Button 5
GPIO 25  →  Button 6
GPIO 33  →  Button 7
GPIO 32  →  Button 8
SDA/SCL  →  MAX30102 + SH1106 OLED (shared I²C bus)
```

### Medicine Supply Unit

| Component | Purpose | Interface |
|---|---|---|
| **ESP32** | Main controller — WiFi, Firebase, ESP-NOW | — |
| **Stepper Motor** | Rotates dispenser wheel to release medication | GPIO 18 (DIR), 19 (STEP) |
| **LED (Dispense)** | Confirms a dispense cycle completed | GPIO 21 |
| **LED (Message)** | Blinks when an ESP-NOW message is received | GPIO 13 |

**Dispense Mechanism:**
The stepper motor turns a wheel divided into 12 compartments (one per scheduled slot). Each dispense command drives the motor by exactly `(stepsPerRevolution × microsteps) / 12` steps — rotating one compartment position and releasing the medication into the patient's tray.

---

## 🗄 Firestore Data Model

```
Firestore Root
│
├── patients/                          ← Collection
│   └── {patientId}/                   ← Document (auto-ID)
│       ├── name:          string
│       ├── dob:           string
│       ├── gender:        string
│       ├── bloodType:     string
│       ├── room:          string
│       ├── deviceId:      string       ← Links to a device (e.g. "unit_01")
│       ├── condition:     string
│       ├── allergies:     string
│       ├── admissionDate: string
│       ├── medications:   string
│       ├── notes:         string
│       ├── ecName:        string       ← Emergency contact name
│       ├── ecRelation:    string
│       ├── ecPhone:       string
│       └── createdAt:     timestamp
│
└── devices/                           ← Collection
    └── {deviceId}/                    ← Document (e.g. "unit_01")
        │
        ├── iot/                       ← Sub-collection
        │   │
        │   ├── vitals/                ← Document (live, overwritten every second)
        │   │   ├── heartRate:    double
        │   │   ├── spo2:         double
        │   │   ├── temperature:  double
        │   │   ├── fingerDetected: boolean
        │   │   ├── lastMessage:  string
        │   │   └── timestamp:    integer (Unix epoch)
        │   │
        │   ├── dispenser/             ← Document (written by medicine unit)
        │   │   ├── slotStatus:   string   "Running,Done,Scheduled,None,..."
        │   │   ├── deviceTime:   string   "HH:MM:SS"
        │   │   └── timestamp:    integer
        │   │
        │   └── schedule/              ← Document (written by web dashboard)
        │       ├── config:       string   "0-08:00,1-12:00,2-18:00,..."
        │       └── manualTrigger: boolean
        │
        └── history/                   ← Sub-collection
            └── {timestamp}/           ← Document (snapshot every 5 min)
                ├── heartRate:    double
                ├── spo2:         double
                ├── temperature:  double
                └── timestamp:    integer
```

### Key Design Decisions

**Device-Patient Decoupling:** A `deviceId` field inside the patient document links a patient to a physical device. Reassigning a patient to a different device is a single field update — all existing history stays attached to the device, not the patient.

**Two-tier vitals storage:** `iot/vitals` is a single document overwritten every second (low storage cost, always shows the latest reading). `history/` creates a new time-stamped document every 5 minutes (long-term trend data for clinical review).

**Slot status as a CSV string:** The dispenser reports 12 slot statuses as a single `"Running,Done,Scheduled,None,..."` string. This means one Firestore write per update cycle instead of 12 individual field writes — a significant cost and latency saving.

---

## 🔄 Data Flow — End to End

### 1. Live Vitals Flow

```
┌─────────────────────────────────────────────────────────────────┐
│                     VITALS DATA FLOW                            │
└─────────────────────────────────────────────────────────────────┘

MAX30102 sensor                DS18B20 sensor
     │  (IR + Red samples)          │  (1-Wire temperature)
     ▼                              ▼
[readSensorData()] ←────── called every 1 second ──────────────
     │
     │  Accumulates 100 samples in circular buffer
     │  Runs maxim_heart_rate_and_oxygen_saturation()
     │  Computes 8-sample rolling average BPM
     │  Computes 4-sample rolling average SpO₂
     │
     ▼
[uploadToFirestore(bpm, spo2, temp, timestamp)]
     │
     │  1. Check: Firebase token valid?
     │     └─ No → refreshFirebaseToken() → POST to Identity Toolkit API
     │              (back-off 5 min after failure)
     │
     │  2. PATCH request to:
     │     firestore.googleapis.com/v1/projects/{id}/
     │       databases/(default)/documents/devices/{unit}/iot/vitals
     │
     │  3. Every 5 minutes → logHistory() → PUT to history/{timestamp}
     │
     ▼
Firebase Firestore
     │
     │  onSnapshot() listener in browser (index.html)
     │  fires within ~200ms of write
     │
     ▼
Web Dashboard updates:
  - BPM / SpO₂ / Temp gauges
  - Alert banner (if thresholds exceeded)
  - Last-message field
```

### 2. Medication Dispensing Flow

```
┌─────────────────────────────────────────────────────────────────┐
│                   MEDICATION DISPENSE FLOW                      │
└─────────────────────────────────────────────────────────────────┘

          WEB DASHBOARD                   MEDICINE UNIT (ESP32)
               │                                  │
 Nurse sets    │                                  │
 schedule      │  updateDoc(iot/schedule,         │
 ─────────────►│  { config: "0-08:00,1-12:00" }) │
               │                                  │
               │         Firestore                │
               │      ──────────────              │
               │      onSnapshot fires            │
               │                                 ◄│── checkFirestoreSchedule()
               │                                  │   polls every 2 seconds
               │                                  │
               │                                  │  parseScheduleString()
               │                                  │  saves to NVS flash
               │                                  │  (persists across reboot)
               │                                  │
               │              OR                  │
               │                                  │
               │  Nurse taps                      │
               │  "Dispense Now"                  │
 ─────────────►│  updateDoc({ manualTrigger:true})│
               │                                 ◄│── detects manualTrigger=true
               │                                  │   resets flag in Firestore
               │                                  │
               │                     startStepperSequence()
               │                                  │
               │                         ┌────────┴────────┐
               │                         │                 │
               │                    ESP-NOW msg         Drive stepper
               │                    to Smart Glove      N steps
               │                         │                 │
               │                    Vibration motor    LED on (3s)
               │                    activates (10s)        │
               │                                           │
               │         uploadStatusToFirestore()         │
               │◄── slotStatus: "Running" → "Done" ───────┘
               │
  Slot badge
  updates in
  browser
```

### 3. Emergency Alert Flow

```
┌─────────────────────────────────────────────────────────────────┐
│                   EMERGENCY ALERT FLOW                          │
└─────────────────────────────────────────────────────────────────┘

Patient presses button on glove
             │
             ▼
  checkButtons() — debounced at 300ms
             │
             ▼
  lastMessage = buttonMessages[i]        (e.g. "Need assistance")
             │
             ▼
  buildStatusMessage(prefix)
  ┌──────────────────────────────────┐
  │  "Need assistance                │
  │                                  │
  │  -- Patient Status --            │
  │  BPM: 112                        │
  │  SpO₂: 94%                       │
  │  Temp: 38.2 C                    │
  │                                  │
  │  Status: ALERT - Heart Rate,     │
  │  Temperature out of range."      │
  └──────────────────────────────────┘
             │
             ▼
  queueAlert(msg)
  alertQueue[alertCount++] = msg
             │
             ▼
  handleTelegramAlerts()
  — sends every 5 seconds to each CHAT_ID
             │
    ┌────────┴────────────┐
    ▼                     ▼
  Caregiver 1         Caregiver 2
  Telegram            Telegram
  notification        notification

  Also triggered automatically when:
  • Any vital crosses threshold (alertActive = true)
  • Vitals stay abnormal for 5+ minutes (persistent alert)
```

---

## 👥 Multi-Patient Management

HYGEIA 3.0 was built to handle an entire hospital ward from a single deployment. Here is how it scales across many patients.

### How It Works

```
                patients/ collection
               ┌─────────────────────────────────────────────┐
               │  {patientId_A}                              │
               │    name: "John Smith"                       │
               │    deviceId: "unit_01"  ──────────────────► device unit_01
               ├─────────────────────────────────────────────┤
               │  {patientId_B}                              │
               │    name: "Aisha Perera"                     │
               │    deviceId: "unit_02"  ──────────────────► device unit_02
               ├─────────────────────────────────────────────┤
               │  {patientId_C}                              │
               │    name: "David Ngo"                        │
               │    deviceId: "unit_03"  ──────────────────► device unit_03
               └─────────────────────────────────────────────┘

Each device (unit_01, unit_02 ...) has its own:
  • Real-time vitals stream      (devices/unit_XX/iot/vitals)
  • Medication schedule          (devices/unit_XX/iot/schedule)
  • Dispenser status             (devices/unit_XX/iot/dispenser)
  • Full history log             (devices/unit_XX/history/*)
```

### Patient Lifecycle

```
1. ADMIT                    2. ASSIGN                  3. MONITOR
patients.html               index.html                 index.html
─────────────               ─────────────              ─────────────
Fill patient form:          Select patient from        Live vitals gauges
• Name, DOB, gender         the list → opens           BPM / SpO₂ / Temp
• Blood type, room          their dashboard            update every 1s
• Allergies, meds                                      
• Emergency contact         Link to a device:          12-slot medication
• Admission notes           type "unit_01" in          scheduler shown
                            device field               with live slot
addDoc() → Firestore        updateDoc() saves          status badges
creates record              deviceId on patient        (Scheduled/Running
                                                       /Done/Expired/None)

4. SCHEDULE MEDS            5. EMERGENCY               6. HISTORY
index.html                  Smart Glove                index.html
─────────────               ─────────────              ─────────────
Add up to 12 time slots.    Patient presses            View last 100
Click Save → config         button →                   readings in a
string pushed to            Telegram alert             scrollable table
Firestore → medicine        sent to all                ordered by time.
unit polls and stores       registered                 
to flash memory.            caregivers.                Used for trend
                                                       review and clinical
Click "Dispense Now"        Vitals included            decision-making.
for immediate release.      in every message.
```

### Scaling to More Devices

Each physical Smart Glove + Medicine Unit pair is identified by a unique `DEVICE_ID` string (e.g. `unit_01`, `unit_02`). To add a new patient bed to the system:

1. Flash the firmware with the new `DEVICE_ID`
2. Create the patient record in `patients.html`
3. Set the patient's `deviceId` field to the new ID

The dashboard, Firestore listeners, and history collection all adapt automatically — no code changes required.

---

## 🧠 AI Health Classification (ML)

The machine learning component analyses a rolling window of patient vital signs and classifies the patient's health state in real time.

### Model: CNN-BiLSTM

```
Input: Sequence of 15 time steps × 26 features
         │
         ▼
┌─────────────────────────────────────────┐
│  Path 1: Deep CNN (local patterns)      │
│  Conv1D(128, k=3, ReLU) + BN           │
│  MaxPool1D(2)  +  Dropout(0.3)         │
│  Conv1D(64, k=3, ReLU)  + BN           │
│  Dropout(0.3)                           │
└──────────────┬──────────────────────────┘
               │
               ▼
┌─────────────────────────────────────────┐
│  Path 2: Bidirectional LSTM             │
│  BiLSTM(64 units, return_sequences=F)  │
│  Dropout(0.4)                           │
└──────────────┬──────────────────────────┘
               │
               ▼
┌─────────────────────────────────────────┐
│  Classification Head                    │
│  Dense(128, ReLU) + BN + Dropout(0.4)  │
│  Dense(64, ReLU)  + Dropout(0.3)       │
│  Dense(3, Softmax)                      │
└──────────────┬──────────────────────────┘
               │
               ▼
Output: [P(Normal), P(Warning), P(Critical)]
```

**Why CNN + BiLSTM?**
The CNN layers extract short-range patterns (e.g. a sudden SpO₂ dip). The BiLSTM layer captures the temporal context in both directions — detecting sustained trends like a gradually rising heart rate — which the CNN alone would miss.

### Input Features (26 total)

| Category | Features |
|---|---|
| **Core Vitals** | `Temp`, `SpO2`, `Pulse` |
| **Moving Averages** | `Temp/SpO2/Pulse_MA_3`, `_MA_5`, `_MA_10` (9 features) |
| **Variability** | `Temp/SpO2/Pulse_Std_5`, `_Std_10` (6 features) |
| **Dynamics** | `Temp_Delta`, `SpO2_Delta`, `Pulse_Delta`, `Temp_Accel`, `Pulse_Accel` |
| **Risk Indicators** | `Vital_Risk_Score`, `Pulse_Peak`, `SpO2_Drop` |

### Clinical Classification Rules

The labels used to train the model are derived from evidence-based clinical thresholds:

```python
CRITICAL  (Class 2) — any of:
  SpO₂ < 88%           → severe hypoxia
  Temp > 39.0°C         → high fever
  Pulse > 130 bpm       → severe tachycardia
  Pulse < 45 bpm        → severe bradycardia
  SpO₂_Std_5 > 4        → unstable oxygen saturation
  Vital_Risk_Score > 25 → combined high risk
  SpO₂ < 92 AND Pulse > 110 → combined emergency

WARNING   (Class 1) — any of:
  SpO₂ < 94%            → mild hypoxia
  Temp > 37.8°C          → elevated temperature
  Pulse > 105 bpm        → elevated heart rate
  Pulse < 55 bpm         → low heart rate
  Pulse_Std_5 > 12       → irregular heartbeat
  SpO₂_Delta < -2        → rapid oxygen drop
  Vital_Risk_Score > 12  → moderate risk

NORMAL    (Class 0) — all thresholds within range
```

### Model Performance

| Metric | Value |
|---|---|
| **Overall Accuracy** | **90.91%** |
| **Test Samples** | 77 |
| **Correct Predictions** | 70 |
| **Mean Confidence** | 93.51% |
| **Confidence Std Dev** | 10.56% |

| Class | Precision | Recall | F1-Score | Support |
|---|---|---|---|---|
| Normal | 0.93 | 0.95 | 0.94 | 58 |
| Warning | 0.83 | 0.79 | 0.81 | 19 |
| Critical | — | — | — | 0* |

*The test set did not contain Critical samples; Critical detection is validated via the rule-based pre-classifier at the firmware level.*

### Training Pipeline

```
Raw CSV data (Readings Report.csv)
        │
        ▼
Feature Engineering
  • Multi-scale rolling means (windows 3, 5, 10)
  • Rolling standard deviations (variability)
  • First/second derivatives (delta, acceleration)
  • Composite Vital_Risk_Score
        │
        ▼
RobustScaler normalisation
(chosen over StandardScaler — handles physiological outliers)
        │
        ▼
Sequence generation (length = 15 steps)
        │
        ▼
Stratified 80/20 train-test split
        │
        ▼
CNN-BiLSTM training
  Optimiser: Adam (lr = 0.001)
  Loss: categorical_crossentropy
  Callbacks: EarlyStopping (patience=20),
             ReduceLROnPlateau, ModelCheckpoint
        │
        ▼
Export → hygeia_ai_model_final.h5
```

---

## 📲 Telegram Emergency Alerts

### How Alerts Are Sent

The Smart Glove maintains a queue of up to 5 outbound alert messages. The queue is drained one message every 5 seconds to avoid rate-limiting the Telegram Bot API.

```
Alert Sources:
  1. Patient presses any of the 8 message buttons
  2. Any vital crosses its warning/critical threshold
  3. Vitals remain abnormal for 5+ consecutive minutes
         │
         ▼
   queueAlert(buildStatusMessage(prefix))
         │
         ▼
   handleTelegramAlerts() — called every loop()
   • Rate limited: one send attempt per 5 seconds
   • Retries if any recipient fails
   • Removes from queue only when all recipients confirm
         │
         ▼
   sendTelegram(chatId, message)
   POST https://api.telegram.org/bot{TOKEN}/sendMessage
   Content-Type: application/json
   { "chat_id": "...", "text": "..." }
```

### Sample Alert Message

```
Need assistance

-- Patient Status --
BPM: 112
SpO₂: 94%
Temp: 38.2 C

Status: ALERT - Heart Rate, Temperature out of range.
```

### Setup

1. Create a bot via [@BotFather](https://t.me/botfather) — save the token
2. Get each caregiver's chat ID (use [@userinfobot](https://t.me/userinfobot))
3. Set `BOT_TOKEN` and `CHAT_IDS[]` in the glove firmware
4. The system sends a startup confirmation message to all recipients when the glove boots

---

## 🌐 Web Dashboard

The dashboard is a pure static web app (no server required) using Firebase's client-side SDK. It consists of three pages:

### Page 1 — Patient List (`patients.html`)

```
┌──────────────────────────────────────────────┐
│  HYGEIA 3.0  |  All Patients           [+Add]│
├──────────────────────────────────────────────┤
│  🔍 Search patients...                       │
├──────────────────────────────────────────────┤
│  ┌────────────────────────────────────────┐  │
│  │ John Smith         Room 4A  unit_01   │  │
│  │ Stable  ·  Admitted 2026-03-01  [View]│  │
│  └────────────────────────────────────────┘  │
│  ┌────────────────────────────────────────┐  │
│  │ Aisha Perera       Room 2B  unit_02   │  │
│  │ Post-Op ·  Admitted 2026-03-12  [View]│  │
│  └────────────────────────────────────────┘  │
│              ...                             │
└──────────────────────────────────────────────┘
```

- Ordered by most recent admission
- Add / edit / delete patient records
- Full medical profile: allergies, medications, emergency contacts
- One-click navigation to the patient's IoT dashboard

### Page 2 — Patient Profile (`patient.html`)

Displays the full static medical record for a single patient with read-only view of all fields — name, DOB, blood type, room, condition, allergies, medications, notes, and emergency contact.

### Page 3 — Live IoT Dashboard (`index.html`)

```
┌──────────────────────────────────────────────┐
│  HYGEIA  ·  John Smith's Dashboard  [CLOUD]  │
├──────────────────────────────────────────────┤
│   ❤  BPM: 78     🫁 SpO₂: 98%   🌡 37.1°C   │
│            STATUS: NORMAL                    │
├──────────────────────────────────────────────┤
│  Medicine Schedule         Device: [unit_01] │
│  Slot 1: 08:00  [Done ✓]                    │
│  Slot 2: 12:00  [Scheduled]                  │
│  Slot 3: 18:00  [Scheduled]                  │
│  [+ Add Slot]  [💾 Save]  [⚡ Dispense Now]  │
├──────────────────────────────────────────────┤
│  Device Clock: 11:42:15                      │
├──────────────────────────────────────────────┤
│  Vitals History (last 100 readings)          │
│  Time       BPM   SpO₂   Temp               │
│  11:37:00   76    98%    37.1°C              │
│  11:32:00   79    97%    37.0°C              │
│  ...                                         │
└──────────────────────────────────────────────┘
```

**Key interactions:**
- Real-time vitals update via `onSnapshot` — no page refresh needed
- Medicine schedule syncs bidirectionally — cloud changes appear in the UI automatically, UI changes are saved to cloud on "Save"
- Device selector allows switching between devices without navigating away
- "Dispense Now" writes `manualTrigger: true` to Firestore — medicine unit picks it up within 2 seconds and resets the flag after dispensing
- History table queries the last 100 `history/` documents ordered by timestamp

---

## 🚀 Quick Start

### Prerequisites

- Arduino IDE with ESP32 board support installed
- Firebase project with Firestore and Authentication enabled
- Telegram Bot token (see [Setup](#setup))

### 1. Firebase Setup

1. Go to [console.firebase.google.com](https://console.firebase.google.com) → New Project
2. Enable **Firestore Database** (start in test mode)
3. Enable **Authentication** → Email/Password provider
4. Create one user account (this is the dashboard login)
5. Copy your project config values — you'll need them in step 3

### 2. Flash Smart Glove Firmware

```bash
# Open in Arduino IDE:
codes/Smart glove code Web interface/smartglove_v2_emergency_msg_.ino
```

Edit the configuration section at the top of the file:

```cpp
const char* WIFI_SSID        = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD    = "YOUR_WIFI_PASSWORD";
const char* API_KEY          = "YOUR_FIREBASE_API_KEY";
const char* USER_EMAIL       = "YOUR_FIREBASE_EMAIL";
const char* USER_PASSWORD_FB = "YOUR_FIREBASE_PASSWORD";
const char* FIREBASE_PROJECT = "YOUR_FIREBASE_PROJECT_ID";
const char* BOT_TOKEN        = "YOUR_TELEGRAM_BOT_TOKEN";
const char* CHAT_IDS[]       = {"CHAT_ID_1", "CHAT_ID_2"};
```

Flash to ESP32. Open Serial Monitor at 115200 baud. Copy the MAC address printed on startup — you need it for step 3.

### 3. Flash Medicine Unit Firmware

```bash
# Open in Arduino IDE:
codes/medicine supply unit code with Web interface/medsupply.ino
```

Edit the configuration section:

```cpp
const char* WIFI_SSID    = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
#define API_KEY           "YOUR_FIREBASE_API_KEY"
#define USER_EMAIL        "YOUR_FIREBASE_EMAIL"
#define USER_PASSWORD     "YOUR_FIREBASE_PASSWORD"
#define FIREBASE_PROJECT_ID "YOUR_FIREBASE_PROJECT_ID"

// Paste the MAC address printed by the Smart Glove:
uint8_t receiverMAC[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
```

Flash to the second ESP32.

### 4. Configure Web Dashboard

In each of the three HTML files (`index.html`, `patient.html`, `patients.html`), locate the `firebaseConfig` block and fill in your project values:

```javascript
const firebaseConfig = {
    apiKey:            "YOUR_FIREBASE_API_KEY",
    authDomain:        "YOUR_PROJECT_ID.firebaseapp.com",
    projectId:         "YOUR_PROJECT_ID",
    storageBucket:     "YOUR_PROJECT_ID.firebasestorage.app",
    messagingSenderId: "YOUR_SENDER_ID",
    appId:             "YOUR_APP_ID"
};
```

Also update the login credentials in `index.html`:

```javascript
signInWithEmailAndPassword(auth, "YOUR_FIREBASE_EMAIL", "YOUR_FIREBASE_PASSWORD")
```

### 5. Deploy Dashboard

**Option A — Firebase Hosting (recommended):**
```bash
npm install -g firebase-tools
firebase login
firebase init hosting    # set public directory to "public"
firebase deploy
```

**Option B — Local:**
Open `public/patients.html` directly in a browser. All Firebase calls work from `file://` as long as your Firebase project allows the origin.

### 6. Add Your First Patient

1. Open `patients.html` → click **+ Add Patient**
2. Fill in the profile and set **Device ID** to `unit_01`
3. Click the patient card → opens the live dashboard
4. Power on both ESP32 devices — vitals appear within seconds

---

## ⚙️ Configuration Reference

### Smart Glove Firmware

| Constant | Type | Description |
|---|---|---|
| `WIFI_SSID` | string | Your WiFi network name |
| `WIFI_PASSWORD` | string | Your WiFi password |
| `API_KEY` | string | Firebase Web API key |
| `USER_EMAIL` | string | Firebase Auth email |
| `USER_PASSWORD_FB` | string | Firebase Auth password |
| `FIREBASE_PROJECT` | string | Firebase project ID |
| `DEVICE_ID` | string | Unique device identifier (e.g. `"unit_01"`) |
| `BOT_TOKEN` | string | Telegram bot token from @BotFather |
| `CHAT_IDS[]` | string[] | Telegram chat IDs of all alert recipients |
| `NUM_RECIPIENTS` | int | Number of Telegram recipients |
| `tempOffset` | float | Calibration offset for temperature sensor |
| `bpmOffset` | int | Calibration offset for BPM readings |
| `TEMP_NORMAL_LOW/HIGH` | float | Alert thresholds for temperature (°C) |
| `BPM_NORMAL_LOW/HIGH` | int | Alert thresholds for heart rate (BPM) |
| `SPO2_NORMAL_LOW` | int | Alert threshold for SpO₂ (%) |
| `buttonMessages[8]` | string[] | Labels for the 8 physical alert buttons |

### Medicine Unit Firmware

| Constant | Type | Description |
|---|---|---|
| `WIFI_SSID / PASSWORD` | string | WiFi credentials |
| `API_KEY / USER_EMAIL / USER_PASSWORD` | string | Firebase credentials |
| `FIREBASE_PROJECT_ID` | string | Firebase project ID |
| `DEVICE_ID` | string | Must match the patient's `deviceId` in Firestore |
| `receiverMAC[]` | uint8_t[6] | MAC address of the paired Smart Glove |
| `stepsPerRevolution` | int | Steps for one full stepper motor revolution |
| `microsteps` | int | Microstepping divisor of your motor driver |

### Alert Thresholds (Default Values)

| Vital | Normal Low | Normal High | Warning | Critical |
|---|---|---|---|---|
| Temperature (°C) | 35.0 | 38.0 | > 37.8 | > 39.0 |
| Heart Rate (BPM) | 60 | 120 | > 105 or < 55 | > 130 or < 45 |
| SpO₂ (%) | 95 | 100 | < 94 | < 88 |

---

## 📦 Download

| File | Description |
|---|---|
| [`medsupply.ino`](codes/medicine%20supply%20unit%20code%20with%20Web%20interface/medsupply.ino) | Medicine Supply Unit firmware (ESP32) |
| [`smartglove_v2_emergency_msg_.ino`](codes/Smart%20glove%20code%20Web%20interface/smartglove_v2_emergency_msg_.ino) | Smart Glove firmware (ESP32) |
| [`index.html`](public/index.html) | Live IoT Dashboard |
| [`patient.html`](public/patient.html) | Patient Profile Page |
| [`patients.html`](public/patients.html) | Patient Management List |
| [`HYGEIA code.ipynb`](Hygeia-3.0%20ML/HYGEIA%20code.ipynb) | ML training notebook (Google Colab) |
| [`hygeia_ai_model_final.h5`](Hygeia-3.0%20ML/hygeia_ai_model_final.h5) | Trained CNN-BiLSTM model weights |
| [`Readings Report.csv`](Hygeia-3.0%20ML/Readings%20Report%20.csv) | Raw sensor dataset used for training |

---

## 📁 Project Structure

```
HYGEIA 3.0/
│
├── codes/
│   ├── Smart glove code Web interface/
│   │   └── smartglove_v2_emergency_msg_.ino
│   └── medicine supply unit code with Web interface/
│       └── medsupply.ino
│
├── public/
│   ├── index.html       ← Live IoT dashboard (per patient)
│   ├── patient.html     ← Static patient profile view
│   └── patients.html    ← Patient list + CRUD management
│
├── Hygeia-3.0 ML/
│   ├── HYGEIA code.ipynb           ← Full training pipeline
│   ├── hygeia_ai_model_final.h5    ← Trained model
│   ├── Readings Report .csv        ← Training dataset
│   ├── classification_report.txt   ← Model evaluation results
│   ├── final_metrics_summary.txt   ← Final accuracy summary
│   └── HYGEIA_AI_FINAL_RESULTS/
│       ├── 3d_vital_signs.png
│       ├── advanced_training_metrics.png
│       ├── comprehensive_accuracy_analysis.png
│       ├── comprehensive_evaluation_heatmaps.png
│       └── time_series_panel.png
│
├── .gitignore
└── README.md
```

---

## 🛠 Required Libraries

### Arduino (ESP32)

```
WiFi.h                    — Built-in ESP32
esp_now.h                 — Built-in ESP32
Firebase_ESP_Client        — mobizt/Firebase ESP Client
MAX30105                   — SparkFun MAX3010x Pulse + Oximeter
heartRate / spo2_algorithm — SparkFun Pulse Oximeter Algorithm
OneWire + DallasTemperature — Temperature sensor
Adafruit_GFX + SH110X      — OLED display
Preferences                — Built-in ESP32 NVS storage
```

### Python (ML Notebook)

```python
tensorflow >= 2.x
scikit-learn
pandas
numpy
matplotlib
seaborn
```

---

## 🔒 Security Notes

- Never commit real credentials to version control — all sensitive values use `YOUR_*` placeholders
- Firebase Security Rules should be configured to restrict read/write access to authenticated users only
- For production deployments, move Firebase credentials to environment variables or a server-side proxy rather than embedding them in client-side HTML
- `secClient.setInsecure()` in the firmware bypasses TLS certificate verification — acceptable for closed embedded deployments; replace with a proper certificate bundle for production

---

## 📄 License

This project is released under the [MIT License](LICENSE). You are free to use, modify, and distribute it with attribution.

---

<div align="center">

Built with ❤️ for better patient care

**HYGEIA 3.0** · ESP32 · Firebase · TensorFlow · Telegram

[🌐 Live Demo](https://hygeia-48aa8.web.app) · [⬆ Back to Top](#-hygeia-30)

</div>
