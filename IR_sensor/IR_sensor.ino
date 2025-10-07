void setup() {
  pinMode(D0,INPUT);
  
  Serial.begin(9600);// put your setup code here, to run once:

}

void loop() {
  int rr;
  rr = digitalRead(D0);
  Serial.println(rr);
  delay(500);
  // put your main code here, to run repeatedly:

}
