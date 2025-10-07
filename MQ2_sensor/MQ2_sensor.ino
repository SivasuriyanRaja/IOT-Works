
int gasValue = 0;

void setup() {
  Serial.begin(115200);  

}

void loop() {
  gasValue = analogRead(A0);   
  Serial.print("MQ2 Gas Value: ");
  Serial.println(gasValue);
  if (gasValue > 300) {   
    Serial.println("⚠️ Gas Leak Detected!");
  } else {
    Serial.println("😂 Safe");
  }

  Serial.println("-------------------");
  delay(1000); 
}
