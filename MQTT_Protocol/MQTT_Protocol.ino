#include "Rajan_Robotics.h"

const char* ssid = "Vgp";     // Enter SSID(Wifi name) here
const char* password = "guru 2006";  // Enter Password here

const char* mqtt_server = "broker.emqx.io"; //broker link
const int mqtt_port =1883;//broker port


void setup() 
{
Serial.begin(9600);
RR_netconnect(ssid,password);
pinMode(D0,INPUT);
pinMode(D5,OUTPUT);
client.setServer(mqtt_server, mqtt_port);
client.setCallback(callback);
}

void loop() 
{
if (!client.connected()) 
{
  reconnect();
client.subscribe("Spectarator");//Subscribe topic
}  
  client.loop();
  int rr;
  rr=digitalRead(D0);
    publishMessage("Spectarator",String(rr),true);
//  publishMessage(   Topic,         Value,     true);

}//end of void loop

void callback(char* topic, byte* payload, unsigned int length) 
{
  String incommingMessage = "";
  for (int i = 0; i < length; i++) 
      {
      incommingMessage+=(char)payload[i];
      }     
  Serial.println("Message arrived ["+String(topic)+"]"+incommingMessage); 
   
//---- check the incomming message
    if( strcmp(topic,"Spectarator") == 0)
    {  
      //for student value update    
     int s=(incommingMessage).toInt();
     if(s==0)
     {
      Serial .println("Home Door closed");
      digitalWrite(D5,LOW);
     }      
    else 
    {
      Serial.println("Home doors OPEN");      
      digitalWrite(D5,HIGH);
    }
    ////for student value update
    }    
delay(1000);
}