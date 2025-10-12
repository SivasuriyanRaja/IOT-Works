#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <NTPClient.h>
#include <WiFiUdp.h>

WiFiUDP ntpUDP;
const long utcOffsetInSeconds = +19800;
NTPClient timeClient(ntpUDP, "pool.ntp.org", utcOffsetInSeconds);

// WiFi credentials
const char* ssid = "Vgp";     
const char* password = "guru 2006";  

ESP8266WebServer server(80);

// Function declarations
String SendHTML(float Sensor1Web, float Sensor2Web, String TimeWeb, String DateWeb, String ledStatus);
void handle_OnConnect();
void handle_NotFound();
void handle_ledOn();
void handle_ledOff();

// Sensor & Time variables
float Sensor1;
float Sensor2;
String formattedTime;
String Date;

// LED variables (use built-in LED)
const int ledPin = LED_BUILTIN;
bool ledState = HIGH;  // start OFF (HIGH = OFF, LOW = ON)

void setup() {
  Serial.begin(115200);
  pinMode(A0, INPUT);
  pinMode(D0, INPUT); 
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, ledState);

  Serial.println("Connecting to WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  } 
  Serial.println("\nConnected to WiFi");
  Serial.print("IP: ");  
  Serial.println(WiFi.localIP());

  // Web server routes
  server.on("/", handle_OnConnect);
  server.on("/ledOn", handle_ledOn);
  server.on("/ledOff", handle_ledOff);
  server.onNotFound(handle_NotFound);

  server.begin();
  timeClient.begin();
}

void loop() {
  server.handleClient();
}

void handle_OnConnect() {
  timeClient.update();
  unsigned long epochTime = timeClient.getEpochTime(); 
  formattedTime = timeClient.getFormattedTime();
  struct tm *ptm = gmtime ((time_t *)&epochTime); 

  int monthDay = ptm->tm_mday;
  int currentMonth = ptm->tm_mon + 1;
  int currentYear = ptm->tm_year + 1900;

  Date = String(currentYear) + "-" + String(currentMonth) + "-" + String(monthDay);
  Sensor1 = analogRead(A0); 
  Sensor2 = digitalRead(D0); 

  String ledStatus = (ledState == LOW) ? "ON" : "OFF"; // inverted logic
  server.send(200, "text/html", SendHTML(Sensor1, Sensor2, formattedTime, Date, ledStatus)); 
}

void handle_ledOn() {
  ledState = LOW; // LOW = ON
  digitalWrite(ledPin, ledState);
  handle_OnConnect();  // Refresh main page
}

void handle_ledOff() {
  ledState = HIGH; // HIGH = OFF
  digitalWrite(ledPin, ledState);
  handle_OnConnect();  // Refresh main page
}

void handle_NotFound() {
  server.send(404, "text/plain", "Not found");
}

String SendHTML(float Sensor1Web, float Sensor2Web, String TimeWeb, String DateWeb, String ledStatus) {
  String ptr = "<!DOCTYPE html> <html>\n";
  ptr += "<head><meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0, user-scalable=no\">\n";
  ptr += "<title>ESP8266 Global Server</title>\n";
  ptr += "</head>\n<body>\n";
  ptr += "<div id=\"webpage\">\n";
  ptr += "<h1>ESP8266 Sensor & LED Control</h1>\n";

  ptr += "<p>Date: " + DateWeb + "</p>";
  ptr += "<p>Time: " + TimeWeb + "</p>";
  ptr += "<p>Gas Level: " + String((int)Sensor1Web) + "</p>";
  ptr += "<p>Count: " + String((int)Sensor2Web) + "</p>";
  ptr += "<p>LED Status: <b>" + ledStatus + "</b></p>";

  // LED Buttons
  ptr += "<p><a href=\"/ledOn\"><button>Turn ON</button></a></p>";
  ptr += "<p><a href=\"/ledOff\"><button>Turn OFF</button></a></p>";

  ptr += "</div>\n</body>\n</html>\n";
  return ptr;
}
