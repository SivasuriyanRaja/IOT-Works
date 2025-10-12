#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiClientSecure.h>
#include <WiFiClient.h>
#include <ThingSpeak.h>
#include <PubSubClient.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// -------------------- USER CONFIG --------------------
const char* WIFI_SSID     = "vgb";
const char* WIFI_PASS     = "guru 2006";

// ThingSpeak
unsigned long TS_CHANNEL  = 3043632;                  // Channel ID
const char*   TS_WRITEKEY = "QLOEIZT8R11Z4AM1";       // Write API Key

// Telegram
const char* TG_BOT_TOKEN  = "8298980129:AAEan5h3ZivQf-U9a511IFIsEljhf3LXk9E";
const char* TG_CHAT_ID    = "7238813025";             // your chat or group id

// MQTT (public broker for demo; change in production)
const char*   MQTT_HOST   = "broker.emqx.io";
const uint16_t MQTT_PORT  = 1883;
const char*   MQTT_USER   = "vgb";                       // optional
const char*   MQTT_PASS   = "guru 2006";                       // optional
const char*   TOPIC_STATUS = "spectator/status";
const char*   TOPIC_COUNT  = "spectator/count";
const char*   TOPIC_FIRE   = "spectator/fire";
const char*   TOPIC_LOG    = "spectator/log";
const char*   TOPIC_CMD    = "spectator/cmd";         // "reset|arm|disarm|deadline:<sec>"

// Deadline window (seconds after (re)start/arm during which entry is allowed)
unsigned long deadlineSeconds = 3600;  // 1 hour default
bool          deadlineArmed   = true;

// Fire threshold (tune per sensor & room)
int FIRE_THRESHOLD = 400;

// -------------------- PINS --------------------
#define PIN_IR_ENTRY   D1     // GPIO5 - IR sensor OUT (ACTIVE LOW typical)
#define PIN_MQ2        A0     // MQ2 analog
#define PIN_LED_R      D5     // GPIO14
#define PIN_LED_G      D6     // GPIO12
#define PIN_LED_B      D7     // GPIO13
#define PIN_BUZZER     D8     // GPIO15  (keep LOW at boot)

// -------------------- GLOBALS --------------------
ESP8266WebServer server(80);
WiFiClient wifiClient;
WiFiClientSecure secureClient;
PubSubClient mqtt(wifiClient);
UniversalTelegramBot bot(TG_BOT_TOKEN, secureClient);

volatile int peopleCount = 0;
bool fireDetected = false;          // live fire state
bool fireDetectedPrev = false;      // for edge detection

// timing
unsigned long startEpoch = 0;       // seconds since boot when window armed/reset
unsigned long lastTS = 0;           // ThingSpeak last update (ms)
unsigned long lastMQTT = 0;         // MQTT periodic publish (ms)
unsigned long lastBuzzerToggle = 0; // for beep interval
bool          buzzerOnPhase = false;

// IR debounce
int lastEntryState = HIGH;
unsigned long lastEntryChange = 0;
const unsigned long IR_DEBOUNCE_MS = 120;

// Telegram polling — faster
unsigned long lastTgPoll = 0;
const unsigned long TG_POLL_MS = 500;   // was 3000, now 0.5s

// LED cache to avoid redundant writes
bool curR=false, curG=false, curB=false;

// -------------------- UTILS --------------------
void logLine(const String& s) {
  Serial.println(s);
  mqtt.publish(TOPIC_LOG, s.c_str(), true);
}

void sendTelegram(const String& msg) {
  // TLS already configured once in setup(); just send
  bot.sendMessage(TG_CHAT_ID, msg, "");
}

String snapshotJSON() {
  StaticJsonDocument<256> doc;
  doc["count"] = peopleCount;
  doc["fire"] = fireDetected ? 1 : 0;
  doc["deadlineArmed"] = deadlineArmed;
  unsigned long nowS = millis() / 1000;
  long left = (long)deadlineSeconds - (long)(nowS - startEpoch);
  if (left < 0) left = 0;
  doc["deadlineLeft"] = left;
  String out;
  serializeJson(doc, out);
  return out;
}

bool entryAllowedNow() {
  if (!deadlineArmed) return true;                 // disarmed = always allowed
  unsigned long nowS = millis() / 1000;
  return (nowS - startEpoch) <= deadlineSeconds;   // inside window
}

void setLED(bool r, bool g, bool b) {
  if (r != curR) { digitalWrite(PIN_LED_R, r ? HIGH : LOW); curR = r; }
  if (g != curG) { digitalWrite(PIN_LED_G, g ? HIGH : LOW); curG = g; }
  if (b != curB) { digitalWrite(PIN_LED_B, b ? HIGH : LOW); curB = b; }
}

void buzzerOff() {
  digitalWrite(PIN_BUZZER, LOW);
  buzzerOnPhase = false;
}

void beepInterval(unsigned long onMs, unsigned long offMs) {
  unsigned long now = millis();
  unsigned long phase = buzzerOnPhase ? onMs : offMs;
  if (now - lastBuzzerToggle >= phase) {
    buzzerOnPhase = !buzzerOnPhase;
    lastBuzzerToggle = now;
    digitalWrite(PIN_BUZZER, buzzerOnPhase ? HIGH : LOW);
  }
}

// LED Policy (single source of truth):
//  - FIRE -> Red (buzzer beeps)
//  - else if peopleCount > 0 and allowed -> Blue (occupied)
//  - else -> Green (safe/empty or entries closed)
void applyLEDPolicy() {
  if (fireDetected) {
    setLED(true, false, false);   // Red
    return;
  }
  if (peopleCount > 0 && entryAllowedNow()) {
    setLED(false, false, true);   // Blue
  } else {
    setLED(false, true, false);   // Green
  }
}

// -------------------- MQTT --------------------
void handleMqttMessage(char* topic, byte* payload, unsigned int length) {
  String cmd;
  for (unsigned int i = 0; i < length; i++) cmd += (char)payload[i];
  cmd.trim();
  logLine("MQTT cmd: " + cmd);

  if (cmd.equalsIgnoreCase("reset")) {
    peopleCount = 0;
    startEpoch = millis() / 1000;
    sendTelegram("🔄 Reset via MQTT. Count=0");
  } else if (cmd.equalsIgnoreCase("arm")) {
    deadlineArmed = true;
    startEpoch = millis() / 1000;
    sendTelegram("🕒 Deadline ARMED via MQTT.");
  } else if (cmd.equalsIgnoreCase("disarm")) {
    deadlineArmed = false;
    sendTelegram("🕒 Deadline DISARMED via MQTT.");
  } else if (cmd.startsWith("deadline:")) {
    int v = cmd.substring(9).toInt();
    if (v > 0 && v <= 24 * 3600) {
      deadlineSeconds = (unsigned long)v;
      startEpoch = millis() / 1000;
      sendTelegram("⏱ Deadline set via MQTT to " + String(v) + "s");
    }
  }
}

void ensureMqtt() {
  if (mqtt.connected()) return;

  logLine("MQTT connecting...");
  String clientId = "Spectator-" + String(ESP.getChipId(), HEX);

  bool ok;
  if (MQTT_USER[0] == 0)
    ok = mqtt.connect(clientId.c_str());
  else
    ok = mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASS);

  if (!ok) {
    logLine("MQTT connect failed.");
    return;
  }

  mqtt.subscribe(TOPIC_CMD);
  logLine("MQTT connected. Subscribed to " + String(TOPIC_CMD));
}

// -------------------- ThingSpeak --------------------
void updateThingSpeak() {
  unsigned long now = millis();
  if (now - lastTS < 16000) return;     // respect TS rate limit (>=15s)

  ThingSpeak.setField(1, peopleCount);               // F1: People
  ThingSpeak.setField(2, fireDetected ? 1 : 0);      // F2: Fire (1/0)
  ThingSpeak.setField(3, entryAllowedNow() ? 1 : 0); // F3: Allowed (1/0)

  int code = ThingSpeak.writeFields(TS_CHANNEL, TS_WRITEKEY);
  if (code == 200) logLine("ThingSpeak updated.");
  else             logLine("ThingSpeak error: " + String(code));

  lastTS = now;
}

// -------------------- Web --------------------
String htmlPage() {
  unsigned long nowS = millis() / 1000;
  long left = (long)deadlineSeconds - (long)(nowS - startEpoch);
  if (left < 0) left = 0;
  String s = R"(<!DOCTYPE html><html><head>
  <meta name='viewport' content='width=device-width, initial-scale=1'/>
  <title>Spectator</title>
  <style>
    body{font-family:Arial;margin:20px;}
    .card{border:1px solid #ddd;border-radius:12px;padding:16px;margin-bottom:12px;}
    button,a.btn{display:inline-block;padding:10px 14px;margin:6px;border-radius:8px;background:#eee;text-decoration:none;color:#000}
    .ok{color:#0b7a0b}.warn{color:#c00}
  </style></head><body>)";

  s += "<h2>Spectator – Attendance & Safety</h2>";
  s += "<div class='card'><b>People Count:</b> " + String(peopleCount) + "</div>";
  s += "<div class='card'><b>Fire Status:</b> " + String(fireDetected ? "<span class=warn>DANGER 🔥</span>" : "<span class=ok>SAFE ✅</span>") + "</div>";
  s += "<div class='card'><b>Deadline:</b> " + String(deadlineSeconds) + "s | ";
  s += "<b>Armed:</b> " + String(deadlineArmed ? "Yes" : "No") + " | ";
  s += "<b>Time left:</b> " + String(left) + "s</div>";

  s += "<div class='card'>";
  s += "<a class='btn' href='/reset'>Reset Count</a>";
  s += deadlineArmed ? "<a class='btn' href='/disarm'>Disarm</a>" : "<a class='btn' href='/arm'>Arm</a>";
  s += "</div>";

  s += "<div class='card'><form action='/deadline' method='get'>"
       "Set deadline (sec): <input type='number' min='1' max='86400' name='sec' required>"
       "<button type='submit'>Update</button></form></div>";

  s += "<div class='card'><b>MQTT Topics</b><br>"
       "Pub: spectator/status, spectator/count, spectator/fire, spectator/log<br>"
       "Sub: spectator/cmd (reset | arm | disarm | deadline:120)</div>";

  s += "</body></html>";
  return s;
}

void handleRoot()      { server.send(200, "text/html", htmlPage()); }
void handleReset()     { peopleCount = 0; startEpoch = millis()/1000; sendTelegram("🔄 Reset via Web. Count=0"); server.sendHeader("Location","/",true); server.send(302); }
void handleArm()       { deadlineArmed = true;  startEpoch = millis()/1000; sendTelegram("🕒 Deadline ARMED via Web."); server.sendHeader("Location","/",true); server.send(302); }
void handleDisarm()    { deadlineArmed = false;                          sendTelegram("🕒 Deadline DISARMED via Web."); server.sendHeader("Location","/",true); server.send(302); }
void handleDeadline()  {
  if (server.hasArg("sec")) {
    int v = server.arg("sec").toInt();
    if (v > 0 && v <= 86400) { deadlineSeconds = (unsigned long)v; startEpoch = millis()/1000; sendTelegram("⏱ Deadline set via Web to " + String(v) + "s"); }
  }
  server.sendHeader("Location","/",true); server.send(302);
}

// -------------------- SENSORS / LOGIC --------------------
// One-IR “entry” model: every valid trigger = one entry attempt.
// If inside deadline (or disarmed), count++ and set BLUE.
// If outside deadline, reject and BLUE stays off (policy later paints GREEN safe).
void processIR() {
  int e = digitalRead(PIN_IR_ENTRY);       // typical modules: LOW = beam broken
  unsigned long now = millis();

  if (e != lastEntryState && (now - lastEntryChange) > IR_DEBOUNCE_MS) {
    lastEntryChange = now;
    lastEntryState = e;

    if (e == LOW) { // trigger
      if (entryAllowedNow()) {
        peopleCount++;
        logLine("Entry detected. Count=" + String(peopleCount));
        sendTelegram("✅ Entry allowed | Count=" + String(peopleCount));
        mqtt.publish(TOPIC_COUNT, String(peopleCount).c_str(), true);
      } else {
        logLine("Entry blocked (deadline passed).");
        sendTelegram("❌ Entry not permitted (deadline passed)");
      }
    }
  }
}

// Fire has highest priority. Buzzer beeps in an interval while fireDetected.
void processFire() {
  int mq = analogRead(PIN_MQ2);
  fireDetected = (mq > FIRE_THRESHOLD);

  if (fireDetected != fireDetectedPrev) {
    if (fireDetected) {
      logLine("🔥 FIRE DETECTED! MQ2=" + String(mq));
      sendTelegram("🔥 FIRE ALERT! Evacuate immediately!\nPeople inside: " + String(peopleCount));
      mqtt.publish(TOPIC_FIRE, "1", true);
    } else {
      logLine("✅ Fire cleared. MQ2=" + String(mq));
      sendTelegram("✅ Room safe again.");
      mqtt.publish(TOPIC_FIRE, "0", true);
      buzzerOff();
    }
    fireDetectedPrev = fireDetected;
  }

  if (fireDetected) {
    beepInterval(350, 650);   // ~1s period beep
  } else {
    buzzerOff();
  }
}

// -------------------- TELEGRAM (poll) --------------------
void pollTelegram() {
  unsigned long now = millis();
  if (now - lastTgPoll < TG_POLL_MS) return;
  lastTgPoll = now;

  int numNew = bot.getUpdates(bot.last_message_received + 1);
  while (numNew) {
    for (int i = 0; i < numNew; i++) {
      String chat_id = String(bot.messages[i].chat_id);
      String text    = bot.messages[i].text;
      text.trim();

      if (chat_id != TG_CHAT_ID) continue;   // simple guard

      if (text.equalsIgnoreCase("/status")) {
        bot.sendMessage(chat_id, snapshotJSON(), "");
      } else if (text.equalsIgnoreCase("/reset")) {
        peopleCount = 0; startEpoch = millis()/1000;
        bot.sendMessage(chat_id, "🔄 Reset done. Count=0", "");
      } else if (text.startsWith("/deadline")) {
        int sp = text.indexOf(' ');
        if (sp > 0) {
          int v = text.substring(sp + 1).toInt();
          if (v > 0 && v <= 86400) {
            deadlineSeconds = (unsigned long)v; startEpoch = millis()/1000;
            bot.sendMessage(chat_id, "⏱ Deadline set to " + String(v) + "s", "");
          } else {
            bot.sendMessage(chat_id, "Enter seconds 1..86400", "");
          }
        } else {
          bot.sendMessage(chat_id, "Usage: /deadline 120", "");
        }
      } else if (text.equalsIgnoreCase("/arm")) {
        deadlineArmed = true; startEpoch = millis()/1000;
        bot.sendMessage(chat_id, "🕒 Deadline ARMED.", "");
      } else if (text.equalsIgnoreCase("/disarm")) {
        deadlineArmed = false;
        bot.sendMessage(chat_id, "🕒 Deadline DISARMED.", "");
      } else {
        bot.sendMessage(chat_id, "Commands: /status, /reset, /deadline <sec>, /arm, /disarm", "");
      }
    }
    numNew = bot.getUpdates(bot.last_message_received + 1);
  }
}

// -------------------- SETUP / LOOP --------------------
void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(PIN_IR_ENTRY, INPUT_PULLUP); // active-low typical
  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  digitalWrite(PIN_BUZZER, LOW);       // ensure safe boot
  setLED(false, true, false);          // GREEN at boot (safe/empty)

  // WiFi
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi connecting");
  while (WiFi.status() != WL_CONNECTED) { delay(400); Serial.print("."); }
  Serial.println("\nWiFi connected, IP: " + WiFi.localIP().toString());
  logLine("Boot OK. Spectator started.");

  // Web
  server.on("/", handleRoot);
  server.on("/reset", handleReset);
  server.on("/arm", handleArm);
  server.on("/disarm", handleDisarm);
  server.on("/deadline", handleDeadline);
  server.begin();

  // ThingSpeak
  ThingSpeak.begin(wifiClient);

  // MQTT
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(handleMqttMessage);

  // Telegram TLS (configure once for speed)
  secureClient.setInsecure();

  // Start deadline window
  startEpoch = millis() / 1000;
}

void loop() {
  server.handleClient();

  ensureMqtt();
  mqtt.loop();

  processIR();         // handle entry attempts
  processFire();       // handle fire state

  // Apply unified LED policy (avoids conflicts)
  applyLEDPolicy();

  // Periodic MQTT JSON snapshot
  if (millis() - lastMQTT > 4000) {   // slightly faster status
    String js = snapshotJSON();
    mqtt.publish(TOPIC_STATUS, js.c_str(), true);
    lastMQTT = millis();
  }

  // ThingSpeak write
  updateThingSpeak();

  // Telegram polling (fast)
  pollTelegram();
}
