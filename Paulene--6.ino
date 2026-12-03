
#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <FirebaseClient.h>
#include <DHT.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

const char* AP_SSID = "Paulene_WiFi_";
const char* AP_PASSWORD = "";


#define API_KEY "AIzaSyBNI3pcIJ-KY76QxgVEs-WRBn6yXtMZ3-4"
#define USER_EMAIL "pauleneconsular0987@gmail.com"
#define USER_PASSWORD "PAULENEJOY0987"


#define DATABASE_URL "https://paulene-15bb9-default-rtdb.europe-west1.firebasedatabase.app"

// ---------------- SENSOR AND RELAYS ----------------

#define DHTPIN 4
#define DHTTYPE DHT11

#define RELAY1_PIN 26
#define RELAY2_PIN 27

// Active LOW relay
#define RELAY_ON LOW
#define RELAY_OFF HIGH

// ---------------- TIMING ----------------

const unsigned long SENSOR_INTERVAL = 10000;

unsigned long lastSensorRead = 0;

// ---------------- OBJECTS ----------------

DHT dht(DHTPIN, DHTTYPE);

WebServer server(80);

Preferences preferences;

// Firebase authentication client
WiFiClientSecure ssl_client;

using AsyncClient = AsyncClientClass;

AsyncClient aClient(ssl_client);

UserAuth user_auth(
  API_KEY,
  USER_EMAIL,
  USER_PASSWORD
);

FirebaseApp app;

RealtimeDatabase Database;

// Separate clients for Firebase streams
WiFiClientSecure relay1_ssl_client;
WiFiClientSecure relay2_ssl_client;

AsyncClient relay1StreamClient(relay1_ssl_client);
AsyncClient relay2StreamClient(relay2_ssl_client);

// ---------------- RELAY STATES ----------------

bool relay1State = false;
bool relay2State = false;

bool relay1Initialized = false;
bool relay2Initialized = false;

bool relayListenersStarted = false;

// =====================================================
// TIME - PHILIPPINE TIME GMT+8
// =====================================================

void setupTime() {

  configTime(
    8 * 3600,
    0,
    "pool.ntp.org",
    "time.nist.gov",
    "time.google.com"
  );

  Serial.println("[TIME] Synchronizing Philippine time...");

  struct tm timeinfo;

  int attempts = 0;

  while (!getLocalTime(&timeinfo) && attempts < 20) {

    delay(500);
    Serial.print(".");
    attempts++;

  }

  if (getLocalTime(&timeinfo)) {

    Serial.println();
    Serial.println("[TIME] Philippine time synchronized.");

  } else {

    Serial.println();
    Serial.println("[TIME] Synchronization failed.");

  }

}

String getDateString() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo)) {
    return "";
  }

  char buffer[11];

  strftime(
    buffer,
    sizeof(buffer),
    "%Y-%m-%d",
    &timeinfo
  );

  return String(buffer);

}

String getTimeString() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo)) {
    return "";
  }

  char buffer[9];

  strftime(
    buffer,
    sizeof(buffer),
    "%H:%M:%S",
    &timeinfo
  );

  return String(buffer);

}

// =====================================================
// RELAY HARDWARE CONTROL
// =====================================================

void updateRelays() {

  digitalWrite(
    RELAY1_PIN,
    relay1State ? RELAY_ON : RELAY_OFF
  );

  digitalWrite(
    RELAY2_PIN,
    relay2State ? RELAY_ON : RELAY_OFF
  );

}

// =====================================================
// RELAY STATUS UPLOAD TO FIREBASE
// =====================================================

void uploadRelayStatus(int number, bool state) {

  if (!app.ready()) {

    Serial.println("[RELAY] Firebase not ready.");

    return;

  }

  String path;

  if (number == 1) {
    path = "/Relay_Status/relay1";
  } else {
    path = "/Relay_Status/relay2";
  }

  Serial.printf(
    "[FIREBASE] Updating Relay %d status: %s\n",
    number,
    state ? "ON" : "OFF"
  );

  Database.set<bool>(
    aClient,
    path,
    state,
    processFirebaseResult,
    number == 1 ? "relay1Status" : "relay2Status"
  );

}

// =====================================================
// RELAY 1 STREAM CALLBACK
// =====================================================

void processRelay1Stream(AsyncResult &aResult) {

  if (!aResult.isResult()) {
    return;
  }

  if (aResult.isError()) {

    Serial.printf(
      "[RELAY 1 ERROR] %s\n",
      aResult.error().message().c_str()
    );

    return;

  }

  if (!aResult.available()) {
    return;
  }

  RealtimeDatabaseResult &stream =
    aResult.to<RealtimeDatabaseResult>();

  if (!stream.isStream()) {
    return;
  }

  String event = stream.event();

  if (
    event != "get" &&
    event != "put" &&
    event != "patch"
  ) {
    return;
  }

  bool newState = stream.to<bool>();

  Serial.printf(
    "[RELAY 1 STREAM] Event: %s | Value: %s\n",
    event.c_str(),
    newState ? "ON" : "OFF"
  );

  bool changed = !relay1Initialized ||
                 relay1State != newState;

  relay1State = newState;

  relay1Initialized = true;

  digitalWrite(
    RELAY1_PIN,
    relay1State ? RELAY_ON : RELAY_OFF
  );

  Serial.printf(
    "[RELAY 1] %s\n",
    relay1State ? "ON" : "OFF"
  );

  if (changed) {

    uploadRelayStatus(1, relay1State);

  }

}

// =====================================================
// RELAY 2 STREAM CALLBACK
// =====================================================

void processRelay2Stream(AsyncResult &aResult) {

  if (!aResult.isResult()) {
    return;
  }

  if (aResult.isError()) {

    Serial.printf(
      "[RELAY 2 ERROR] %s\n",
      aResult.error().message().c_str()
    );

    return;

  }

  if (!aResult.available()) {
    return;
  }

  RealtimeDatabaseResult &stream =
    aResult.to<RealtimeDatabaseResult>();

  if (!stream.isStream()) {
    return;
  }

  String event = stream.event();

  if (
    event != "get" &&
    event != "put" &&
    event != "patch"
  ) {
    return;
  }

  bool newState = stream.to<bool>();

  Serial.printf(
    "[RELAY 2 STREAM] Event: %s | Value: %s\n",
    event.c_str(),
    newState ? "ON" : "OFF"
  );

  bool changed = !relay2Initialized ||
                 relay2State != newState;

  relay2State = newState;

  relay2Initialized = true;

  digitalWrite(
    RELAY2_PIN,
    relay2State ? RELAY_ON : RELAY_OFF
  );

  Serial.printf(
    "[RELAY 2] %s\n",
    relay2State ? "ON" : "OFF"
  );

  if (changed) {

    uploadRelayStatus(2, relay2State);

  }

}

// =====================================================
// GENERIC FIREBASE CALLBACK
// =====================================================

void processFirebaseResult(AsyncResult &aResult) {

  if (!aResult.isResult()) {
    return;
  }

  if (aResult.isError()) {

    Serial.printf(
      "[FIREBASE ERROR] Task: %s | Message: %s\n",
      aResult.uid().c_str(),
      aResult.error().message().c_str()
    );

  }

  if (aResult.available()) {

    Serial.printf(
      "[FIREBASE] Task: %s | Response: %s\n",
      aResult.uid().c_str(),
      aResult.c_str()
    );

  }

}

// =====================================================
// START FIREBASE RELAY LISTENERS
// =====================================================

void startRelayFirebaseListeners() {

  if (relayListenersStarted) {
    return;
  }

  if (!app.ready()) {
    return;
  }

  relay1_ssl_client.setInsecure();
  relay2_ssl_client.setInsecure();

  // Receive initial values and changes
  relay1StreamClient.setSSEFilters(
    "get,put,patch,keep-alive,cancel,auth_revoked"
  );

  relay2StreamClient.setSSEFilters(
    "get,put,patch,keep-alive,cancel,auth_revoked"
  );

  Serial.println();
  Serial.println("[RELAY] Starting Firebase streams...");

  Database.get(
    relay1StreamClient,
    "/Relay_Control/relay1",
    processRelay1Stream,
    true,
    "relay1Stream"
  );

  Database.get(
    relay2StreamClient,
    "/Relay_Control/relay2",
    processRelay2Stream,
    true,
    "relay2Stream"
  );

  relayListenersStarted = true;

  Serial.println("[RELAY] Firebase streams started.");

}

// =====================================================
// LITTLEFS WEBSITE
// =====================================================

String getContentType(String filename) {

  if (filename.endsWith(".html")) {
    return "text/html";
  }

  if (filename.endsWith(".css")) {
    return "text/css";
  }

  if (filename.endsWith(".js")) {
    return "application/javascript";
  }

  if (filename.endsWith(".json")) {
    return "application/json";
  }

  if (filename.endsWith(".png")) {
    return "image/png";
  }

  if (filename.endsWith(".jpg")) {
    return "image/jpeg";
  }

  if (filename.endsWith(".ico")) {
    return "image/x-icon";
  }

  return "text/plain";

}

bool serveFile(String path) {

  if (path.endsWith("/")) {
    path += "index.html";
  }

  if (!LittleFS.exists(path)) {
    return false;
  }

  File file = LittleFS.open(path, "r");

  if (!file) {
    return false;
  }

  server.streamFile(
    file,
    getContentType(path)
  );

  file.close();

  return true;

}

// =====================================================
// WIFI MANAGER ACCESS POINT
// =====================================================

void startAccessPoint() {

  WiFi.mode(WIFI_AP_STA);

  if (strlen(AP_PASSWORD) >= 8) {

    WiFi.softAP(
      AP_SSID,
      AP_PASSWORD
    );

  } else {

    WiFi.softAP(AP_SSID);

  }

  Serial.println();
  Serial.println("======================================");
  Serial.println("[WIFI MANAGER] ACCESS POINT STARTED");
  Serial.println("======================================");

  Serial.print("[WIFI MANAGER] Name: ");
  Serial.println(AP_SSID);

  Serial.print("[WIFI MANAGER] Open this IP: ");
  Serial.println(WiFi.softAPIP());

}

// =====================================================
// CONNECT TO SAVED WIFI
// =====================================================

void connectSavedWiFi() {

  preferences.begin(
    "paulene-wifi",
    false
  );

  String savedSSID =
    preferences.getString("ssid", "");

  String savedPassword =
    preferences.getString("password", "");

  preferences.end();

  if (savedSSID.length() == 0) {

    Serial.println("[WIFI] No saved WiFi credentials.");

    startAccessPoint();

    return;

  }

  Serial.println("[WIFI] Saved WiFi credentials found.");

  Serial.print("[WIFI] Connecting to: ");
  Serial.println(savedSSID);

  WiFi.mode(WIFI_STA);

  WiFi.begin(
    savedSSID.c_str(),
    savedPassword.c_str()
  );

  unsigned long startAttempt = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startAttempt < 20000
  ) {

    delay(500);
    Serial.print(".");

  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println();
    Serial.println("[WIFI] Connected successfully!");

    Serial.print("[WIFI] Network: ");
    Serial.println(WiFi.SSID());

    Serial.print("[WIFI] LOCAL IP: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println();
    Serial.println("[WIFI] Connection failed.");

    startAccessPoint();

  }

}

// =====================================================
// SAVE HOME WIFI CREDENTIALS
// =====================================================

void handleSaveWiFi() {

  if (!server.hasArg("ssid")) {

    server.send(
      400,
      "text/plain",
      "WiFi name is required."
    );

    return;

  }

  String ssid = server.arg("ssid");
  String password = server.arg("password");

  if (ssid.length() == 0) {

    server.send(
      400,
      "text/plain",
      "Please enter your WiFi name."
    );

    return;

  }

  preferences.begin(
    "paulene-wifi",
    false
  );

  preferences.putString("ssid", ssid);
  preferences.putString("password", password);

  preferences.end();

  Serial.println("[WIFI] New WiFi credentials saved.");

  server.send(
    200,
    "text/html",
    "<!DOCTYPE html>"
    "<html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>WiFi Saved</title></head>"
    "<body style='font-family:Arial;text-align:center;padding:40px;background:#fffafa;color:#3d3034'>"
    "<h2 style='color:#b96786'>WiFi Settings Saved!</h2>"
    "<p>Your ESP32 is restarting.</p>"
    "<p>Connect your laptop to your home WiFi.</p>"
    "<p>Check Arduino Serial Monitor for the new IP address.</p>"
    "</body></html>"
  );

  delay(2000);

  ESP.restart();

}

// =====================================================
// FIREBASE SENSOR UPLOAD
// =====================================================

void uploadSensorData(
  float temperature,
  float humidity
) {

  if (!app.ready()) {

    Serial.println("[FIREBASE] Not ready. Upload skipped.");

    return;

  }

  String datePart = getDateString();
  String timePart = getTimeString();

  if (
    datePart.length() == 0 ||
    timePart.length() == 0
  ) {

    Serial.println("[TIME] Invalid date/time.");

    return;

  }

  String path = "/ESP32_Data/";
  path += datePart;
  path += "/";
  path += timePart;

  object_t json;

  JsonWriter writer;

  writer.create(
    json,
    "temperature",
    number_t(temperature, 1)
  );

  writer.create(
    json,
    "humidity",
    number_t(humidity, 1)
  );

  Serial.print("[FIREBASE] Uploading: ");
  Serial.println(path);

  Database.set<object_t>(
    aClient,
    path,
    json,
    processFirebaseResult,
    "sensorUpload"
  );

}

// =====================================================
// SERVER ROUTES
// =====================================================

void setupServerRoutes() {

  server.on("/", HTTP_GET, []() {

    if (WiFi.status() == WL_CONNECTED) {

      Serial.println("[WEB] Opening dashboard.");

      if (!serveFile("/index.html")) {

        server.send(
          404,
          "text/plain",
          "index.html not found in LittleFS."
        );

      }

    } else {

      Serial.println("[WEB] Opening WiFi Manager.");

      if (!serveFile("/wifi.html")) {

        server.send(
          404,
          "text/plain",
          "wifi.html not found in LittleFS."
        );

      }

    }

  });

  server.on("/wifi", HTTP_GET, []() {

    if (!serveFile("/wifi.html")) {

      server.send(
        404,
        "text/plain",
        "wifi.html not found."
      );

    }

  });

  server.on(
    "/save",
    HTTP_POST,
    handleSaveWiFi
  );

  // Retain local status endpoint for local diagnostics.
  server.on("/relay-status", HTTP_GET, []() {

    String json = "{";

    json += "\"relay1\":";
    json += relay1State ? "true" : "false";

    json += ",\"relay2\":";
    json += relay2State ? "true" : "false";

    json += "}";

    server.send(
      200,
      "application/json",
      json
    );

  });

  server.onNotFound([]() {

    if (!serveFile(server.uri())) {

      server.send(
        404,
        "text/plain",
        "File not found."
      );

    }

  });

  server.begin();

  Serial.println("[WEB SERVER] Started on port 80.");

}

// =====================================================
// SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("======================================");
  Serial.println(" PAULENE ACTIVITY 6");
  Serial.println(" ESP32 DHT11 FIREBASE MONITOR");
  Serial.println("======================================");

  // Initialize relays OFF

  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);

  relay1State = false;
  relay2State = false;

  digitalWrite(RELAY1_PIN, RELAY_OFF);
  digitalWrite(RELAY2_PIN, RELAY_OFF);

  Serial.println("[RELAY] Both relays initialized OFF.");

  // Initialize DHT11

  dht.begin();

  Serial.println("[DHT11] Sensor initialized.");

  // Initialize LittleFS

  if (!LittleFS.begin(true)) {

    Serial.println("[LittleFS] Mount failed!");

  } else {

    Serial.println("[LittleFS] Mounted successfully.");

  }

  // Connect to saved WiFi

  connectSavedWiFi();

  // Start local web server

  setupServerRoutes();

  // Initialize Firebase only when connected

  if (WiFi.status() == WL_CONNECTED) {

    setupTime();

    ssl_client.setInsecure();

    Database.url(DATABASE_URL);

    initializeApp(
      aClient,
      app,
      getAuth(user_auth)
    );

    app.getApp<RealtimeDatabase>(Database);

    Serial.println("[FIREBASE] Authentication initialization started.");

  }

  Serial.println();
  Serial.println("[SYSTEM] Setup complete.");

}

// =====================================================
// LOOP
// =====================================================

void loop() {

  server.handleClient();

  if (WiFi.status() == WL_CONNECTED) {

    // Firebase authentication and background tasks

    app.loop();

    // Start relay streams only after authentication

    if (
      app.ready() &&
      !relayListenersStarted
    ) {

      startRelayFirebaseListeners();

    }

    // Read DHT11 every 10 seconds

    if (
      millis() - lastSensorRead >= SENSOR_INTERVAL
    ) {

      lastSensorRead = millis();

      float humidity = dht.readHumidity();
      float temperature = dht.readTemperature();

      if (
        isnan(humidity) ||
        isnan(temperature)
      ) {

        Serial.println("[DHT11] Failed to read sensor!");

      } else {

        Serial.println();
        Serial.println("[DHT11] New sensor reading");

        Serial.print("Temperature: ");
        Serial.print(temperature, 1);
        Serial.println(" C");

        Serial.print("Humidity: ");
        Serial.print(humidity, 1);
        Serial.println(" %");

        Serial.print("Date: ");
        Serial.println(getDateString());

        Serial.print("Time: ");
        Serial.println(getTimeString());

        uploadSensorData(
          temperature,
          humidity
        );

      }

    }

  }

  delay(5);

}
