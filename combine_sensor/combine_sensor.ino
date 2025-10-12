void setup() {
  pinMode(A0,INPUT);
  pinMode(D2,INPUT);
  pinMode(D0,OUTPUT);
  Serial.begin(9600);

}

void loop() {
  int a,b;
  a=analogRead(A0);
  b=digitalRead(D2);
  Serial.print(a);
   Serial.print(" , ");
   Serial.println(b);
  if(a>300 && b==0){
    digitalWrite(D0,HIGH);
  }
  else{
    digitalWrite(D0,LOW);
  }
  delay(1000);
}
