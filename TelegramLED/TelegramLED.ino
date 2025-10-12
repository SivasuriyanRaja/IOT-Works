#include <ESP8266WiFi.h>

#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>   // Universal Telegram Bot Library written by Brian Lough: https://github.com/witnessmenow/Universal-Arduino-Telegram-Bot
#include <ArduinoJson.h>

// Replace with your network credentials
const char* ssid = "Vgp";
const char* password = "guru 2006";

// Initialize Telegram BOT
#define BOTtoken "8298980129:AAEan5h3ZivQf-U9a511IFIsEljhf3LXk9E"  // your Bot Token (Get from Botfather)

// Use @myidbot to find out the chat ID of an individual or a group
// Also note that you need to click "start" on a bot before it can
// message you
#define CHAT_ID "7238813025"

#ifdef ESP8266
  X509List cert(TELEGRAM_CERTIFICATE_ROOT);
#endif

WiFiClientSecure client;
UniversalTelegramBot bot(BOTtoken, client);

// Checks for new messages every 1 second.
int botRequestDelay = 100;
unsigned long lastTimeBotRan;

const int ledPin = D4;
bool ledState = LOW;

// Handle what happens when you receive new messages
void handleNewMessages(int numNewMessages) {
  Serial.println("handleNewMessages");
  Serial.println(String(numNewMessages));

  for (int i=0; i<numNewMessages; i++) {
    // Chat id of the requester
    String chat_id = String(bot.messages[i].chat_id);
    if (chat_id != CHAT_ID){
      bot.sendMessage(chat_id, "Unauthorized user", "");
      continue;
    }
    
    // Print the received message
    String text = bot.messages[i].text;
    Serial.println(text);

    String from_name = bot.messages[i].from_name;

    if (text == "/start") {
      String welcome = "🤖 Welcome to Raja siva LED Control.\n\n";
      welcome +="Welcome, " + from_name + ".\n";
      welcome += "Use the following commands to control your outputs.\n\n";
      welcome += "/led_on to turn GPIO ON \n";
      welcome += "/led_off to turn GPIO OFF \n";
      welcome += "/state to request current GPIO state \n";
      bot.sendMessage(chat_id, welcome, "");
    }

    if (text == "/led_on" ) {
      bot.sendMessage(chat_id, "💡 LED ON pannitan Mapla", "");
      ledState = HIGH;
      digitalWrite(ledPin, ledState);

    }
    
    if (text == "/led_off") {
      bot.sendMessage(chat_id, "🌑 LED OFF pannitan Mapla", "");
      ledState = LOW;
      digitalWrite(ledPin, ledState);
    }
     if (text == "/buzzer_on" ) {
      bot.sendMessage(chat_id, "💡 LED ON pannitan Mapla", "");
      
      digitalWrite(D1, HIGH);

    }
    
    if (text == "/buzzer_off") {
      bot.sendMessage(chat_id, "🌑 LED OFF pannitan Mapla", "");
      
      digitalWrite(D1, LOW);
    }
    
    if (text == "/state") {
      if (digitalRead(D1)){
        bot.sendMessage(chat_id, "Buzzer is ON Mapla", "");
      }
      else{
        bot.sendMessage(chat_id, "Buzzer is OFF Mapla", "");
      }
    }
  }
}

    if (text == "/state") {
      if (digitalRead(ledPin)){
        bot.sendMessage(chat_id, "LED is ON", "");
      }
      else{
        bot.sendMessage(chat_id, "LED is OFF", "");
      }
    }
  }

}

void setup() {
  Serial.begin(115200);

  #ifdef ESP8266
    configTime(0, 0, "pool.ntp.org");      // get UTC time via NTP
    client.setTrustAnchors(&cert); // Add root certificate for api.telegram.org
  #endif

  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, ledState);
  
  // Connect to Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  #ifdef ESP32
    client.setCACert(TELEGRAM_CERTIFICATE_ROOT); // Add root certificate for api.telegram.org
  #endif
  while (WiFi.status() != WL_CONNECTED) {
    delay(100);
    Serial.println("Connecting to WiFi..");
  }
  // Print ESP32 Local IP Address
  Serial.println(WiFi.localIP());
  //bot.sendMessage(CHAT_ID, "🤖 Welcome to RR LED Control", "");
}

void loop() {
  if (millis() > lastTimeBotRan + botRequestDelay)  {
    int numNewMessages = bot.getUpdates(bot.last_message_received + 1);

    while(numNewMessages) {
      Serial.println("got response");
      handleNewMessages(numNewMessages);
      numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    }
    lastTimeBotRan = millis();
  }
}