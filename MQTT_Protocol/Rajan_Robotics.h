#include <ESP8266WiFi.h>

#include <PubSubClient.h>
#include <WiFiClient.h>

#ifdef ESP8266
 #include <ESP8266WiFi.h>  
 #else
 #include <WiFi.h>  
#endif

WiFiClient espClient;
PubSubClient client(espClient);


/*
0) blinkk
1) RR_netconnect
2) reconnect
3) publishMessage
4) callback
*/


String blinkk(int pin)
{
digitalWrite(pin,HIGH);
Serial.print(pin);
Serial.println(" ON");
delay(1000);
digitalWrite(pin,LOW);
Serial.print(pin);
Serial.println(" OFF");
delay(1000);
return("Ram");
}

void RR_netconnect(const char* ssid,const char* password)
{
 delay(1000);
  Serial.println("Connecting to ");
  Serial.println(ssid); 
 //connect to your local wi-fi network
  WiFi.begin(ssid, password);
  //check wi-fi is connected to wi-fi network
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println("WiFi connected");
}


void reconnect() 
{
  // Loop until we're reconnected
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    String clientId = "ESP32Client-";   // Create a random client ID
    clientId += String(random(0xffff), HEX);
    // Attempt to connect
    if (client.connect(clientId.c_str())) {
    //if (client.connect(clientId.c_str(), mqtt_username, mqtt_password)) {
      Serial.print("connected to ");
      Serial.println(clientId);

      //client.subscribe("Rajan");   
      // subscribe the topics here
      //client.subscribe(command2_topic);   
      
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");   // Wait 5 seconds before retrying
      delay(5000);
    }
  }
}





//======================================= publising as string
void publishMessage(const char* topic, String payload , boolean retained)
{
  if (client.publish(topic, payload.c_str(), true))
      Serial.println("Message publised ["+String(topic)+"]: "+payload);
}


/*
//=======================================  
// This void is called every time we have a message from the broker
void callback(char* topic, byte* payload, unsigned int length) 
{
  String incommingMessage = "";
  for (int i = 0; i < length; i++) 
      {
      incommingMessage+=(char)payload[i];
      }     
  Serial.println("Message arrived ["+String(topic)+"]"+incommingMessage); 
  //fnret(topic,incommingMessage);

}
*/
