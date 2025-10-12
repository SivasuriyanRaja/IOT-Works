//Rajan Robotics
//Send message to Telegram Bot

/******get the Bot token and chat id******/
/******befor starting this program******/

#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>

// WiFi credentials
const char* ssid = "Vgp";
const char* password = "guru 2006";

// Telegram Bot details                   
String BOTtoken = "8298980129:AAEan5h3ZivQf-U9a511IFIsEljhf3LXk9E";  // Bot token
String chat_id = "7238813025";             // Your chat ID

WiFiClientSecure client;

void setup() {
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");

  client.setInsecure(); // Skip certificate check (for simplicity)

  sendMessage("Vanakam da Mapla");
  pinMode(D0,INPUT);
}

void loop() {
  // Example: send message every 3 seconds
  int rr=digitalRead(D0);
  if(300<rr){
  sendMessage("Gas Leak agitichi da Mapla");}
  else{
    sendMessage ("Ipa Ok da Mapla");
  }
}

void sendMessage(String text) {
  if (client.connect("api.telegram.org", 443)) {
    String url = "/bot" + BOTtoken + "/sendMessage?chat_id=" + chat_id + "&text=" + text;
    client.print(String("GET ") + url + " HTTP/1.1\r\n" +
                 "Host: api.telegram.org\r\n" +
                 "Connection: close\r\n\r\n");
    Serial.println("Message sent: " + text);
  } else {
    Serial.println("Connection to Telegram failed!");
  }
}