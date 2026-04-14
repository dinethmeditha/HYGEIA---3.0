// ============================================================
//  HYGEIA Health Monitor — Smart Glove Firmware
//  Reads vitals (BPM, SpO2, temperature), displays them on an
//  OLED, syncs to Firebase, and sends Telegram emergency alerts.
// ============================================================

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"
#include "spo2_algorithm.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

// ── Pin Definitions ──────────────────────────────────────────
#define VIBRATION_PIN       5
#define ONE_WIRE_BUS        4
#define LED_PIN             2
#define REPORTING_PERIOD_MS 1000

// ── OLED Display ─────────────────────────────────────────────
#define i2c_Address   0x3c
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1
Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ── MAX30102 Pulse-Oximeter / Heart-Rate Sensor ──────────────
MAX30105 particleSensor;
const byte RATE_SIZE = 8;
byte  rates[RATE_SIZE];
byte  rateSpot  = 0;
long  lastBeat  = 0;
int32_t beatsPerMinute;
int8_t  beatAvg;

#define MAX_SPO2_SAMPLES 100
uint32_t irBuffer[MAX_SPO2_SAMPLES];
uint32_t redBuffer[MAX_SPO2_SAMPLES];
int32_t  bufferLength;
int32_t  spo2;
int8_t   validSPO2;

#define MAX_HR_SAMPLES 100
uint32_t irHRBuffer[MAX_HR_SAMPLES];
uint16_t hrBufferIndex = 0;

const byte SPO2_AVG_SIZE = 4;
float      spo2History[SPO2_AVG_SIZE];
byte       spo2HistoryIndex = 0;

float    BPM = 0, SpO2 = 0, temperatureC = 0.0;
uint32_t tsLastReport = 0;
bool     sensorReady  = false;
bool     alertActive  = false;

// ── Calibration Offsets ──────────────────────────────────────
// Adjust these to compensate for sensor variance on your hardware.
const float tempOffset = 0.0;
const int   bpmOffset  = 0;
const int   spo2Offset = 0;

// ── Clinical Alert Thresholds ────────────────────────────────
const float TEMP_NORMAL_LOW  = 35.0;
const float TEMP_NORMAL_HIGH = 38.0;
const int   BPM_NORMAL_LOW   = 60;
const int   BPM_NORMAL_HIGH  = 120;
const int   SPO2_NORMAL_LOW  = 95;

// ── Sensor State Flags ───────────────────────────────────────
uint16_t spo2BufferIndex  = 0;
bool     spo2BufferFilled = false;
bool     fingerDetected   = false;
bool     beatsDetected    = false;
unsigned long fingerPlaceTime = 0;

// ── OLED Bitmaps ─────────────────────────────────────────────
const unsigned char heart_icon[] PROGMEM = {0x66,0xFF,0xFF,0x7E,0x3C,0x18};
const unsigned char pulse_icon[] PROGMEM = {0x08,0x3E,0x08,0x00,0x00,0x00};
const unsigned char temp_icon[]  PROGMEM = {0x1C,0x22,0x37,0x7F,0x7F,0x3E};
const unsigned char lungs_icon[] PROGMEM = {0x3C,0x66,0x66,0x7E,0x3C,0x00};

// ── LED / Vibration Timing ───────────────────────────────────
bool          ledBlinking               = false;
unsigned long ledBlinkStart             = 0;
const unsigned long ledBlinkDuration    = 2000;
unsigned long alertStartTime            = 0;
const unsigned long continuousAlertDuration = 300000UL;  // 5 minutes

bool          isVibrating       = false;
unsigned long vibrationStart    = 0;
const unsigned long vibrationDuration = 10000;           // 10 seconds

// ── Local AP (Messaging Interface) ──────────────────────────
const char* AP_SSID = "Health Monitor";

// ── Temperature Sensor ──────────────────────────────────────
OneWire          oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

// ── Message Buttons ─────────────────────────────────────────
// 8 physical buttons mapped to pre-defined patient messages.
// Customise buttonMessages to match your deployment needs.
const int  buttonPins[8]      = {13, 12, 14, 27, 26, 25, 33, 32};
bool       lastButtonState[8] = {HIGH,HIGH,HIGH,HIGH,HIGH,HIGH,HIGH,HIGH};
unsigned long lastDebounceTime[8] = {0};
const unsigned long debounceDelay = 300;

String      lastMessage = F("No message yet");
const char* buttonMessages[8] = {
  "Message 1", "Message 2", "Message 3", "Message 4",
  "Message 5", "Message 6", "Message 7", "Message 8"
};

// ── Network and Cloud Configuration ─────────────────────────
// Replace these placeholders with your own credentials before flashing.
// Do NOT commit real credentials to version control.
const char* WIFI_SSID        = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD    = "YOUR_WIFI_PASSWORD";

const char* API_KEY          = "YOUR_FIREBASE_API_KEY";
const char* USER_EMAIL       = "YOUR_FIREBASE_EMAIL";
const char* USER_PASSWORD_FB = "YOUR_FIREBASE_PASSWORD";
const char* FIREBASE_PROJECT = "YOUR_FIREBASE_PROJECT_ID";
const char* DEVICE_ID        = "unit_01";

// ── Telegram Alert Configuration ────────────────────────────
// Set BOT_TOKEN to your Telegram bot token and add recipient chat IDs.
const char* BOT_TOKEN = "YOUR_TELEGRAM_BOT_TOKEN";
const int   NUM_RECIPIENTS = 2;
const char* CHAT_IDS[NUM_RECIPIENTS] = {"CHAT_ID_1", "CHAT_ID_2"};

// ── Firebase Token State ─────────────────────────────────────
String        fbToken         = "";
unsigned long fbTokenExpiry   = 0;
unsigned long lastAuthAttempt = 0;
const unsigned long authRetryInterval = 300000;  // 5-minute back-off on auth failure

// ── NTP Configuration ────────────────────────────────────────
const char* ntpServer          = "pool.ntp.org";
const long  gmtOffset_sec      = 0;
const int   daylightOffset_sec = 0;

// ── Outbound Alert Queue ─────────────────────────────────────
const int MAX_ALERTS = 5;
String    alertQueue[MAX_ALERTS];
int       alertCount = 0;

// Shared TLS client reused across all HTTPS requests.
WiFiClientSecure secClient;

// =============================================================
//  Firebase Authentication
// =============================================================

// Obtains a fresh Firebase ID token using email/password auth.
// Returns true on success; false on network error or bad credentials.
bool refreshFirebaseToken() {
  if (WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  String url = F("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=");
  url += API_KEY;

  if (!http.begin(secClient, url)) return false;
  http.addHeader(F("Content-Type"), F("application/json"));
  http.setTimeout(10000);

  String body = F("{\"email\":\"");
  body += USER_EMAIL;
  body += F("\",\"password\":\"");
  body += USER_PASSWORD_FB;
  body += F("\",\"returnSecureToken\":true}");

  int  code = http.POST(body);
  bool ok   = false;

  if (code == 200) {
    String resp  = http.getString();
    int    keyPos = resp.indexOf(F("idToken"));
    if (keyPos != -1) {
      int start = resp.indexOf('"', resp.indexOf(':', keyPos)) + 1;
      int end   = resp.indexOf('"', start);
      fbToken       = resp.substring(start, end);
      fbTokenExpiry = millis() + 3500000UL;  // Token is valid for ~58 minutes
      ok = true;
    }
  }

  http.end();
  return ok;
}

// =============================================================
//  Firestore — Live Vitals Upload
// =============================================================

// Writes the latest sensor readings to the live vitals document in Firestore.
void uploadToFirestore(float bpm, float sp, float temp, unsigned long ts) {
  if (WiFi.status() != WL_CONNECTED) return;

  // Re-authenticate if the token is missing or about to expire
  if (fbToken.isEmpty() || millis() >= fbTokenExpiry) {
    if (millis() - lastAuthAttempt < authRetryInterval) return;
    lastAuthAttempt = millis();
    if (!refreshFirebaseToken()) return;
  }

  HTTPClient http;
  String url = F("https://firestore.googleapis.com/v1/projects/");
  url += FIREBASE_PROJECT;
  url += F("/databases/(default)/documents/devices/");
  url += DEVICE_ID;
  url += F("/iot/vitals");

  if (!http.begin(secClient, url)) return;
  http.addHeader(F("Content-Type"),  F("application/json"));
  http.addHeader(F("Authorization"), "Bearer " + fbToken);

  String body = F("{\"fields\":{"
    "\"heartRate\":{\"doubleValue\":");
  body += bpm;
  body += F("},\"spo2\":{\"doubleValue\":");
  body += sp;
  body += F("},\"temperature\":{\"doubleValue\":");
  body += temp;
  body += F("},\"fingerDetected\":{\"booleanValue\":");
  body += (fingerDetected ? F("true") : F("false"));
  body += F("},\"timestamp\":{\"integerValue\":\"");
  body += ts;
  body += F("\"},\"lastMessage\":{\"stringValue\":\"");
  body += lastMessage;
  body += F("\"}}}");;

  http.sendRequest("PATCH", body);
  http.end();
}

// =============================================================
//  Firestore — Historical Log
// =============================================================

// Appends a snapshot to the device history collection every 5 minutes.
static unsigned long lastHistoryLog = 0;
void logHistory(float bpm, float sp, float temp, unsigned long ts) {
  if (millis() - lastHistoryLog < 300000) return;
  if (WiFi.status() != WL_CONNECTED) return;
  if (fbToken.isEmpty() || millis() >= fbTokenExpiry) return;

  lastHistoryLog = millis();

  HTTPClient http;
  String url = F("https://firestore.googleapis.com/v1/projects/");
  url += FIREBASE_PROJECT;
  url += F("/databases/(default)/documents/devices/");
  url += DEVICE_ID;
  url += F("/history/");
  url += (ts > 0 ? String(ts) : String(millis()));

  if (!http.begin(secClient, url)) return;
  http.addHeader(F("Content-Type"),  F("application/json"));
  http.addHeader(F("Authorization"), "Bearer " + fbToken);

  String body = F("{\"fields\":{"
    "\"heartRate\":{\"doubleValue\":");
  body += bpm;
  body += F("},\"spo2\":{\"doubleValue\":");
  body += sp;
  body += F("},\"temperature\":{\"doubleValue\":");
  body += temp;
  body += F("},\"timestamp\":{\"integerValue\":\"");
  body += ts;
  body += F("\"}}}");;

  http.sendRequest("PUT", body);
  http.end();
}

// =============================================================
//  Telegram Notifications
// =============================================================

// Sends a single Telegram message to the specified chat ID.
bool sendTelegram(const char* chatId, const String& message) {
  if (WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  String url = F("https://api.telegram.org/bot");
  url += BOT_TOKEN;
  url += F("/sendMessage");

  if (!http.begin(secClient, url)) return false;
  http.addHeader(F("Content-Type"), F("application/json"));

  // Escape special characters for JSON
  String esc = message;
  esc.replace(F("\\"),  F("\\\\"));
  esc.replace(F("\""),  F("\\\""));
  esc.replace(F("\n"),  F("\\n"));

  String body = F("{\"chat_id\":\"");
  body += chatId;
  body += F("\",\"text\":\"");
  body += esc;
  body += F("\"}");

  int code = http.POST(body);
  http.end();
  return (code == 200);
}

// Adds a message to the outbound Telegram queue.
void queueAlert(const String& msg) {
  if (alertCount < MAX_ALERTS) alertQueue[alertCount++] = msg;
}

// Drains the alert queue one message at a time, respecting a 5-second send interval.
void handleTelegramAlerts() {
  static unsigned long lastAttempt = 0;
  if (alertCount == 0 || WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastAttempt < 5000) return;
  lastAttempt = millis();

  bool allSent = true;
  for (int i = 0; i < NUM_RECIPIENTS; i++) {
    if (!sendTelegram(CHAT_IDS[i], alertQueue[0])) allSent = false;
  }

  if (allSent) {
    for (int i = 0; i < alertCount - 1; i++) alertQueue[i] = alertQueue[i + 1];
    alertCount--;
  }
}

// Builds a formatted patient status string for alert messages.
String buildStatusMessage(const String& prefix) {
  float adjBPM  = BPM + bpmOffset;
  float adjTemp = temperatureC + tempOffset;

  String msg = prefix;
  msg += F("\n\n-- Patient Status --\nBPM: ");
  msg += (int)adjBPM;
  msg += F("\nSpO2: ");
  msg += (int)SpO2;
  msg += F("%\nTemp: ");
  msg += String(adjTemp, 1);
  msg += F(" C\n\n");

  bool bpmOK  = (adjBPM >= BPM_NORMAL_LOW  && adjBPM <= BPM_NORMAL_HIGH);
  bool spo2OK = (SpO2   >= SPO2_NORMAL_LOW);
  bool tempOK = (adjTemp >= TEMP_NORMAL_LOW  && adjTemp <= TEMP_NORMAL_HIGH);

  String bad = "";
  if (!bpmOK  && BPM  > 0) bad += F("Heart Rate, ");
  if (!spo2OK && SpO2 > 0) bad += F("SpO2, ");
  if (!tempOK)              bad += F("Temperature, ");

  if (bad.length() > 0) {
    msg += F("Status: ALERT - ");
    msg += bad.substring(0, bad.length() - 2);
    msg += F(" out of range.");
  } else {
    msg += F("Status: All readings normal.");
  }
  return msg;
}

// =============================================================
//  ESP-NOW — Receive Callback
// =============================================================

// Activates the vibration motor when a dispense signal is received from the medicine unit.
void onReceive(const esp_now_recv_info_t* /*info*/, const uint8_t* data, int len) {
  if (len == 1 && data[0] == 1 && !isVibrating) {
    isVibrating    = true;
    vibrationStart = millis();
    digitalWrite(VIBRATION_PIN, HIGH);
  }
}

// =============================================================
//  OLED Display
// =============================================================

void showSplashScreen() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setCursor(20, 10); display.setTextSize(2); display.print(F("HYGEIA"));
  display.setCursor(10, 30); display.setTextSize(1); display.print(F("Health Monitor"));
  display.setCursor(25, 45);                         display.print(F("Starting..."));
  display.display();
  delay(2000);
}

// Renders the live dashboard: connectivity status, vitals, alert state, and last message.
void updateDisplay() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);

  // Header row: device name + connectivity badge
  display.setCursor(0, 0); display.setTextSize(1); display.print(F("HYGEIA"));
  display.setCursor(45, 0);
  if (fbToken.length() > 0 && millis() < fbTokenExpiry) display.print(F("[CLOUD]"));
  else if (WiFi.status() == WL_CONNECTED)                display.print(F("[WIFI]"));
  else                                                   display.print(F("[OFFLINE]"));

  display.setCursor(110, 0);
  display.print(WiFi.softAPgetStationNum() > 0 ? '*' : 'o');

  display.drawFastHLine(0, 9, SCREEN_WIDTH, SH110X_WHITE);

  float adjTemp = temperatureC + tempOffset;
  bool  bpmOK   = ((BPM + bpmOffset) >= BPM_NORMAL_LOW && (BPM + bpmOffset) <= BPM_NORMAL_HIGH) || BPM == 0;
  bool  spo2OK  = (SpO2 >= SPO2_NORMAL_LOW) || SpO2 == 0;
  bool  tempOK  = adjTemp >= TEMP_NORMAL_LOW && adjTemp <= TEMP_NORMAL_HIGH;

  // BPM
  display.drawBitmap(0, 12, pulse_icon, 6, 6, SH110X_WHITE);
  display.setCursor(8, 12);
  if      (sensorReady && BPM > 0)           display.print((int)(BPM + bpmOffset));
  else if (fingerDetected && beatsDetected)   display.print(F(".."));
  else if (fingerDetected)                    display.print(F("NO BEAT"));
  else                                        display.print(F("--"));

  // SpO2
  display.drawBitmap(45, 12, lungs_icon, 6, 6, SH110X_WHITE);
  display.setCursor(53, 12);
  if (sensorReady && SpO2 > 0)               display.print(String((int)SpO2) + "%");
  else                                        display.print(fingerDetected ? F("..%") : F("--%"));

  // Temperature
  display.drawBitmap(85, 12, temp_icon, 6, 6, SH110X_WHITE);
  display.setCursor(93, 12);
  display.print(String(adjTemp, 1) + "C");

  display.drawFastHLine(0, 22, SCREEN_WIDTH, SH110X_WHITE);
  display.setCursor(0, 25);

  // Status line
  if ((!bpmOK && BPM > 0) || (!spo2OK && SpO2 > 0) || !tempOK)
    display.print(F("ALERT: CHECK VITALS"));
  else if (sensorReady && BPM > 0 && SpO2 > 0)
    display.print(F("STATUS: NORMAL"));
  else if (fingerDetected && !beatsDetected && (millis() - fingerPlaceTime > 10000))
    display.print(F("NO BEATS DETECTED"));
  else if (fingerDetected)
    display.print(F("CALCULATING..."));
  else
    display.print(F("PLACE FINGER"));

  // Last received message
  display.drawFastHLine(0, 35, SCREEN_WIDTH, SH110X_WHITE);
  display.setCursor(0, 38); display.print(F("MSG:"));
  display.setCursor(0, 48);
  if (lastMessage == F("No message yet")) {
    display.print(F("No recent messages"));
  } else {
    String s = (lastMessage.length() > 21) ? lastMessage.substring(0, 18) + "..." : lastMessage;
    display.print(s);
  }

  display.display();
}

// =============================================================
//  Sensor Reading
// =============================================================

// Reads a sample from the MAX30102 and updates BPM / SpO2 averages.
void readSensorData() {
  if (!sensorReady) return;
  particleSensor.check();
  if (!particleSensor.available()) return;

  uint32_t irValue  = particleSensor.getFIFOIR();
  uint32_t redValue = particleSensor.getFIFORed();
  particleSensor.nextSample();

  fingerDetected = (irValue > 50000);
  if (fingerDetected && fingerPlaceTime == 0) fingerPlaceTime = millis();

  if (!fingerDetected) {
    BPM = 0; SpO2 = 0; beatsDetected = false;
    spo2BufferIndex = 0; spo2BufferFilled = false; hrBufferIndex = 0;
    fingerPlaceTime = 0;
    return;
  }

  // Fill circular buffer for SpO2 algorithm
  irBuffer[spo2BufferIndex]  = irValue;
  redBuffer[spo2BufferIndex] = redValue;
  spo2BufferIndex = (spo2BufferIndex + 1) % MAX_SPO2_SAMPLES;
  if (spo2BufferIndex == 0) spo2BufferFilled = true;

  if (spo2BufferFilled) {
    bufferLength = MAX_SPO2_SAMPLES;
    maxim_heart_rate_and_oxygen_saturation(irBuffer, bufferLength, redBuffer,
                                           &spo2, &validSPO2, &beatsPerMinute, &beatAvg);

    if (validSPO2 > 0 && spo2 > 70 && spo2 < 101 && beatsPerMinute > 20 && beatsPerMinute < 255) {
      beatsDetected = true;

      spo2History[spo2HistoryIndex] = (float)spo2;
      spo2HistoryIndex = (spo2HistoryIndex + 1) % SPO2_AVG_SIZE;

      rates[rateSpot++] = (byte)beatsPerMinute;
      rateSpot %= RATE_SIZE;

      long total = 0;
      for (byte i = 0; i < RATE_SIZE; i++) total += rates[i];
      BPM = total / RATE_SIZE;
    }
  }

  // Compute rolling average SpO2
  float totalSpo2 = 0; int validSamples = 0;
  for (byte i = 0; i < SPO2_AVG_SIZE; i++) {
    if (spo2History[i] > 0) { totalSpo2 += spo2History[i]; validSamples++; }
  }
  if (validSamples > 0) SpO2 = totalSpo2 / validSamples;
}

// =============================================================
//  Button Handling
// =============================================================

// Polls all message buttons and queues an alert if one is pressed.
void checkButtons() {
  for (int i = 0; i < 8; i++) {
    bool cur = digitalRead(buttonPins[i]);
    if (cur == LOW && lastButtonState[i] == HIGH &&
        (millis() - lastDebounceTime[i] > debounceDelay)) {

      lastDebounceTime[i] = millis();
      lastMessage = buttonMessages[i];
      queueAlert(buildStatusMessage(buttonMessages[i]));

      digitalWrite(LED_PIN, HIGH);
      ledBlinking   = true;
      ledBlinkStart = millis();
    }
    lastButtonState[i] = cur;
  }
}

// =============================================================
//  Setup
// =============================================================
void setup() {
  Serial.begin(115200);
  pinMode(VIBRATION_PIN, OUTPUT); digitalWrite(VIBRATION_PIN, LOW);
  pinMode(LED_PIN,       OUTPUT); digitalWrite(LED_PIN,       LOW);

  Wire.begin();
  sensors.begin();

  if (!display.begin(i2c_Address, true)) {
    Serial.println(F("SH1106 init failed"));
    for (;;);
  }
  showSplashScreen();

  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println(F("MAX30102 not found — check wiring"));
    sensorReady = false;
  } else {
    sensorReady = true;
    particleSensor.setup(60, 4, 2, 200, 411, 16384);

    for (int i = 0; i < MAX_SPO2_SAMPLES; i++) { irBuffer[i] = 0; redBuffer[i] = 0; }
    for (int i = 0; i < MAX_HR_SAMPLES;   i++) irHRBuffer[i] = 50000;
    for (int i = 0; i < RATE_SIZE;        i++) rates[i] = 72;
    for (int i = 0; i < SPO2_AVG_SIZE;    i++) spo2History[i] = 0;
  }

  for (int i = 0; i < 8; i++) pinMode(buttonPins[i], INPUT_PULLUP);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print(F("Connecting to WiFi"));
  for (int a = 0; a < 20 && WiFi.status() != WL_CONNECTED; a++) {
    delay(500); Serial.print('.');
  }

  // Enable AP mode on the same channel as STA for ESP-NOW compatibility
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, "", WiFi.channel());
  Serial.print(F("\nAP channel: ")); Serial.println(WiFi.channel());

  secClient.setInsecure();  // Bypass TLS certificate validation (acceptable for embedded use)

  if (WiFi.status() == WL_CONNECTED) {
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
    struct tm ti;
    for (int a = 0; !getLocalTime(&ti) && a < 10; a++) delay(1000);
    refreshFirebaseToken();
  } else {
    Serial.println(F("WiFi connection failed — check SSID and password."));
  }

  // Print this device's MAC address so it can be entered in the medicine unit firmware
  uint8_t mac[6];
  esp_wifi_get_mac(WIFI_IF_AP, mac);
  Serial.println(F("\n**** RECEIVER MAC (copy to medicine unit firmware) ****"));
  for (int i = 0; i < 6; i++) {
    if (mac[i] < 16) Serial.print('0');
    Serial.print(mac[i], HEX);
    if (i < 5) Serial.print(':');
  }
  Serial.println(F("\n***************************************\n"));

  if (esp_now_init() != ESP_OK) Serial.println(F("ESP-NOW init failed"));
  else { esp_now_register_recv_cb(onReceive); Serial.println(F("ESP-NOW ready")); }

  if (WiFi.status() == WL_CONNECTED) {
    delay(2000);
    for (int i = 0; i < NUM_RECIPIENTS; i++)
      sendTelegram(CHAT_IDS[i], F("HYGEIA Health Monitor started."));
  }

  Serial.println(F("Setup complete."));
}

// =============================================================
//  Main Loop
// =============================================================
void loop() {
  handleTelegramAlerts();
  readSensorData();

  if (millis() - tsLastReport > REPORTING_PERIOD_MS) {
    tsLastReport = millis();

    sensors.requestTemperatures();
    temperatureC = sensors.getTempCByIndex(0);

    float adjBPM  = BPM + bpmOffset;
    float adjTemp = temperatureC + tempOffset;
    bool  bpmOK   = (adjBPM  >= BPM_NORMAL_LOW  && adjBPM  <= BPM_NORMAL_HIGH) || BPM  == 0;
    bool  spo2OK  = (SpO2    >= SPO2_NORMAL_LOW)                                 || SpO2 == 0;
    bool  tempOK  = (adjTemp >= TEMP_NORMAL_LOW  && adjTemp <= TEMP_NORMAL_HIGH);

    bool wasAlert = alertActive;
    alertActive   = !(bpmOK && spo2OK && tempOK) && fingerDetected;

    if      (alertActive  && !wasAlert) alertStartTime = millis();
    else if (!alertActive &&  wasAlert) alertStartTime = 0;

    if (!fingerDetected && fingerPlaceTime > 0 && (millis() - fingerPlaceTime > 5000))
      beatsDetected = false;

    updateDisplay();

    time_t now; time(&now);
    unsigned long ts = (now > 1600000000L) ? (unsigned long)now : 0;
    uploadToFirestore(adjBPM, SpO2, adjTemp, ts);
    logHistory(adjBPM, SpO2, adjTemp, ts);
  }

  checkButtons();

  // Manage the alert indicator LED
  if (alertActive && !ledBlinking) {
    digitalWrite(LED_PIN, HIGH);
    ledBlinking   = true;
    ledBlinkStart = millis();
  }
  if (ledBlinking && millis() - ledBlinkStart >= ledBlinkDuration) {
    digitalWrite(LED_PIN, LOW);
    ledBlinking = false;
  }

  // Turn off vibration motor after its duration has elapsed
  if (isVibrating && (millis() - vibrationStart >= vibrationDuration)) {
    isVibrating = false;
    digitalWrite(VIBRATION_PIN, LOW);
  }

  // Re-queue a persistent alert message if vitals remain abnormal for 5+ minutes
  if (alertActive && alertStartTime > 0 && (millis() - alertStartTime >= continuousAlertDuration)) {
    queueAlert(buildStatusMessage(F("PERSISTENT ALERT (5+ min) - Vitals out of range")));
    alertStartTime = millis();
  }

  delay(10);
}
