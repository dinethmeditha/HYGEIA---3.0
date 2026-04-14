#include <WiFi.h>
#include <time.h>
#include <esp_now.h>
#include <Firebase_ESP_Client.h>
#include <addons/TokenHelper.h>
#include <Preferences.h>

// ── Stepper Motor Pin Definitions ───────────────────────────
#define STEP_PIN 19
#define DIR_PIN  18

const int  ledPin             = 21;
const int  msgLedPin          = 13;
const int  stepsPerRevolution = 20;
const int  microsteps         = 10;
const long totalSteps         = (stepsPerRevolution * microsteps) / 12;
const long delayPerStep       = 2500;

// ── Network and Firebase Configuration ──────────────────────
// Replace these placeholders with your own credentials before flashing.
// Do NOT commit real credentials to version control.
const char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

#define API_KEY           "YOUR_FIREBASE_API_KEY"
#define USER_EMAIL        "YOUR_FIREBASE_EMAIL"
#define USER_PASSWORD     "YOUR_FIREBASE_PASSWORD"
#define FIREBASE_PROJECT_ID "YOUR_FIREBASE_PROJECT_ID"

const char* DEVICE_ID = "unit_01";

// ── NTP Time Configuration ───────────────────────────────────
const char* ntpServer         = "pool.ntp.org";
const long  gmtOffset_sec     = 0;
const int   daylightOffset_sec = 0;

// ── ESP-NOW Peer Configuration ───────────────────────────────
// Replace with the MAC address of the paired Smart Glove unit.
uint8_t receiverMAC[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

uint8_t senderMAC[6];

// ── Schedule State ───────────────────────────────────────────
bool scheduled[12]      = {false};
bool triggered[12]      = {false};
bool expired[12]        = {false};
int  scheduleHours[12]  = {-1};
int  scheduleMinutes[12]= {-1};
bool isRunning[12]      = {false};
bool manualRunning      = false;

// ── Stepper / LED Timing State ───────────────────────────────
bool          stepperSequenceActive  = false;
unsigned long stepperSequenceStart   = 0;
const unsigned long ledOnDuration    = 3000;

bool          msgLedBlink    = false;
unsigned long msgLedStart    = 0;
const unsigned long msgLedDuration = 2000;

// ── Misc State ───────────────────────────────────────────────
String lastReceivedMessage  = "";
String currentScheduleConfig = "";

FirebaseData   fbdo;
FirebaseAuth   auth;
FirebaseConfig config;
Preferences    preferences;

// Forward declarations
void startStepperSequence(bool isManual, int scheduleIndex = -1);
void handleStepperSequence();
void uploadStatusToFirestore();

// ── Setup ────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  pinMode(STEP_PIN,  OUTPUT);
  pinMode(DIR_PIN,   OUTPUT);
  pinMode(ledPin,    OUTPUT);
  pinMode(msgLedPin, OUTPUT);
  digitalWrite(DIR_PIN,   HIGH);
  digitalWrite(msgLedPin, LOW);

  WiFi.mode(WIFI_AP_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected.");

  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.print("Waiting for NTP time sync");
  struct tm timeinfo;
  while (!getLocalTime(&timeinfo)) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\nTime synced.");

  // Restore saved schedule from NVS flash storage
  preferences.begin("hygeia", false);
  for (int i = 0; i < 12; i++) {
    char keyH[8], keyM[8], keyT[8];
    sprintf(keyH, "h%d", i);
    sprintf(keyM, "m%d", i);
    sprintf(keyT, "t%d", i);

    scheduleHours[i]   = preferences.getInt(keyH,  -1);
    scheduleMinutes[i] = preferences.getInt(keyM,  -1);
    triggered[i]       = preferences.getBool(keyT, false);

    if (scheduleHours[i] != -1 && scheduleMinutes[i] != -1) {
      scheduled[i] = true;
      Serial.printf("Slot %d restored: %02d:%02d (triggered: %d)\n",
                    i, scheduleHours[i], scheduleMinutes[i], triggered[i]);

      if (currentScheduleConfig.length() > 0) currentScheduleConfig += ",";
      char timeBuf[16];
      sprintf(timeBuf, "%d-%02d:%02d", i, scheduleHours[i], scheduleMinutes[i]);
      currentScheduleConfig += String(timeBuf);
    }
  }

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }

  WiFi.macAddress(senderMAC);

  // Register the paired dispenser unit as an ESP-NOW peer
  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, receiverMAC, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add ESP-NOW peer — check receiverMAC.");
  }

  esp_now_register_recv_cb(onDataRecv);

  // Initialise Firebase with stored credentials
  config.api_key                 = API_KEY;
  auth.user.email                = USER_EMAIL;
  auth.user.password             = USER_PASSWORD;
  config.token_status_callback   = tokenStatusCallback;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}

// ── Main Loop ────────────────────────────────────────────────
void loop() {
  handleMedicineUnit();

  if (msgLedBlink && (millis() - msgLedStart >= msgLedDuration)) {
    digitalWrite(msgLedPin, LOW);
    msgLedBlink = false;
  }

  handleStepperSequence();
}

bool forceStatusUpload = false;

// Runs the core scheduling cycle: cloud poll → local time check → status upload.
void handleMedicineUnit() {
  checkFirestoreSchedule();
  checkAndRunSchedule();

  static unsigned long lastSlowTask = 0;
  unsigned long uploadInterval = (stepperSequenceActive || forceStatusUpload) ? 2000UL : 8000UL;

  if (forceStatusUpload || (millis() - lastSlowTask > uploadInterval)) {
    forceStatusUpload = false;
    uploadStatusToFirestore();
    lastSlowTask = millis();
  }
}

// Triggers dispensing for any schedule slot whose time has arrived.
void checkAndRunSchedule() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) return;

  for (int i = 0; i < 12; i++) {
    if (scheduled[i] && !triggered[i]) {
      if (timeinfo.tm_hour == scheduleHours[i] && timeinfo.tm_min == scheduleMinutes[i]) {
        startStepperSequence(false, i);
        triggered[i] = true;
        char keyT[8];
        sprintf(keyT, "t%d", i);
        preferences.putBool(keyT, true);
        Serial.printf("Slot %d triggered at %02d:%02d\n", i, timeinfo.tm_hour, timeinfo.tm_min);
      }
    }
  }
}

// Polls Firestore for schedule updates and manual trigger commands.
void checkFirestoreSchedule() {
  static unsigned long lastCheck = 0;
  if (millis() - lastCheck < 2000) return;
  lastCheck = millis();

  if (!Firebase.ready()) return;

  String path = "devices/" + String(DEVICE_ID) + "/iot/schedule";
  if (Firebase.Firestore.getDocument(&fbdo, FIREBASE_PROJECT_ID, "", path.c_str())) {
    FirebaseJson     json;
    FirebaseJsonData result;
    json.setJsonData(fbdo.payload().c_str());

    // Apply new schedule if the cloud config has changed
    json.get(result, "fields/config/stringValue");
    if (result.success) {
      String param = result.to<String>();
      if (param != currentScheduleConfig) parseScheduleString(param);
    }

    // Process a one-shot manual dispense command
    json.get(result, "fields/manualTrigger/booleanValue");
    if (result.success && result.to<bool>()) {
      startStepperSequence(true);

      FirebaseJson content;
      content.set("fields/manualTrigger/booleanValue", false);
      Firebase.Firestore.patchDocument(&fbdo, FIREBASE_PROJECT_ID, "", path.c_str(),
                                       content.raw(), "manualTrigger");
    }
  }
}

// Parses a comma-separated schedule string and stores each slot to NVS.
// Format: "<index>-HH:MM,<index>-HH:MM,..."
void parseScheduleString(String param) {
  currentScheduleConfig = param;
  param.trim();

  // Clear all existing slots before applying the new schedule
  for (int i = 0; i < 12; i++) {
    scheduled[i]    = false;
    triggered[i]    = false;
    expired[i]      = false;
    scheduleHours[i]   = -1;
    scheduleMinutes[i] = -1;

    char keyH[8], keyM[8], keyT[8];
    sprintf(keyH, "h%d", i); preferences.putInt(keyH,  -1);
    sprintf(keyM, "m%d", i); preferences.putInt(keyM,  -1);
    sprintf(keyT, "t%d", i); preferences.putBool(keyT, false);
  }

  while (param.length() > 0) {
    int    sep  = param.indexOf(',');
    String pair = (sep == -1) ? param : param.substring(0, sep);
    int    dash = pair.indexOf('-');

    if (dash > 0) {
      int    index   = pair.substring(0, dash).toInt();
      String timeStr = pair.substring(dash + 1);
      int    colon   = timeStr.indexOf(':');

      if (index >= 0 && index < 12 && colon > 0) {
        int h = timeStr.substring(0, colon).toInt();
        int m = timeStr.substring(colon + 1).toInt();

        scheduled[index]     = true;
        scheduleHours[index]   = h;
        scheduleMinutes[index] = m;

        char keyH[8], keyM[8], keyT[8];
        sprintf(keyH, "h%d", index); preferences.putInt(keyH, h);
        sprintf(keyM, "m%d", index); preferences.putInt(keyM, m);
        sprintf(keyT, "t%d", index); preferences.putBool(keyT, false);
      }
    }
    if (sep == -1) break;
    param = param.substring(sep + 1);
  }
}

// Handles incoming ESP-NOW messages from the Smart Glove.
void onDataRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  lastReceivedMessage = "";
  for (int i = 0; i < len; i++) lastReceivedMessage += (char)data[i];

  digitalWrite(msgLedPin, HIGH);
  msgLedStart = millis();
  msgLedBlink = true;
}

// Initiates the motor dispense sequence and sends a vibration signal to the glove.
void startStepperSequence(bool isManual, int scheduleIndex) {
  if (stepperSequenceActive) return;

  stepperSequenceActive = true;
  stepperSequenceStart  = millis();
  manualRunning         = isManual;

  if (scheduleIndex != -1) isRunning[scheduleIndex] = true;

  // Notify the paired glove unit via ESP-NOW
  uint8_t msg[] = {1};
  esp_err_t result = esp_now_send(receiverMAC, msg, sizeof(msg));
  if (result != ESP_OK) Serial.println("ESP-NOW send failed — check receiverMAC.");

  // Drive stepper motor for one dispense cycle
  for (long i = 0; i < totalSteps; i++) {
    digitalWrite(STEP_PIN, HIGH);
    delayMicroseconds(delayPerStep);
    digitalWrite(STEP_PIN, LOW);
    delayMicroseconds(delayPerStep);
  }

  digitalWrite(ledPin, HIGH);
}

// Turns off the indicator LED once the dispense duration has elapsed.
void handleStepperSequence() {
  if (!stepperSequenceActive) return;

  if (millis() - stepperSequenceStart >= ledOnDuration) {
    digitalWrite(ledPin, LOW);
    stepperSequenceActive = false;
    manualRunning         = false;
    for (int i = 0; i < 12; i++) isRunning[i] = false;
  }
}

// Uploads the current slot status and device time to Firestore.
void uploadStatusToFirestore() {
  static unsigned long lastUpload = 0;
  if (millis() - lastUpload < 3000) return;
  lastUpload = millis();

  if (WiFi.status() != WL_CONNECTED || !Firebase.ready()) return;

  FirebaseJson content;

  // Build slot status string: "Running", "Done", "Expired", "Scheduled", or "None"
  String statusStr = "";
  for (int i = 0; i < 12; i++) {
    if (i > 0) statusStr += ",";
    if      (isRunning[i])  statusStr += "Running";
    else if (triggered[i])  statusStr += "Done";
    else if (expired[i])    statusStr += "Expired";
    else if (scheduled[i])  statusStr += "Scheduled";
    else                    statusStr += "None";
  }

  time_t now;
  time(&now);
  unsigned long timestamp = (unsigned long)now;
  if (timestamp < 1600000000) timestamp = 0;  // Reject pre-epoch values

  content.set("fields/timestamp/integerValue", timestamp);

  struct tm timeinfo;
  char timeString[10] = "--:--:--";
  if (getLocalTime(&timeinfo)) strftime(timeString, sizeof(timeString), "%H:%M:%S", &timeinfo);

  content.set("fields/deviceTime/stringValue",  timeString);
  content.set("fields/slotStatus/stringValue",  statusStr);

  String path = "devices/" + String(DEVICE_ID) + "/iot/dispenser";
  Firebase.Firestore.patchDocument(&fbdo, FIREBASE_PROJECT_ID, "", path.c_str(),
                                   content.raw(), "slotStatus,deviceTime,timestamp");
}
