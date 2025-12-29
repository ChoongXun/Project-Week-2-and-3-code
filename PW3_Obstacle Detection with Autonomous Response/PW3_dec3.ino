int trigPin= 1;
int echoPin= 0;
float duration,distance;

const int BASE_SPEED=180;
const int TURN_SPEED=180;

//MOTOR PINS
int ena = 11; // left motor speed (PWM)
int in1 = 12; // left move
int in2 = 2; // left move
int enb = 3;  // right motor speed (PWM) 
int in3 = A1;  // right move
int in4 = A2; // right move

void moveforward();
void stopcar();
void turn();


void setup() {
  pinMode(trigPin,OUTPUT);
  pinMode(echoPin,INPUT);

  // PIN SETUP
  pinMode(ena, OUTPUT);
  pinMode(in1, OUTPUT);
  pinMode(in2, OUTPUT);
  pinMode(enb, OUTPUT);
  pinMode(in3, OUTPUT);
  pinMode(in4, OUTPUT);
  
  Serial.begin(9600);

}

void loop() {
  digitalWrite(trigPin,LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin,HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin,LOW);

  duration=pulseIn(echoPin,HIGH);
  distance=(duration*0.0343)/2;

  Serial.print("Distance");
  Serial.print(distance);
  Serial.println(" cm");

  if(distance > 0 && distance < 20){
    stopcar();
    delay(500);
    turn();
    delay(550);
  }
  else{
    moveforward();

  }
}

void moveforward(){

  digitalWrite(in1,HIGH);
  digitalWrite(in2,LOW);
  analogWrite(ena, BASE_SPEED);
  digitalWrite(in3,HIGH);
  digitalWrite(in4,LOW);
  analogWrite(enb, BASE_SPEED);

}

void stopcar(){

  digitalWrite(in1,LOW);
  digitalWrite(in2,LOW);
  digitalWrite(in3,LOW);
  digitalWrite(in4,LOW);

}

void turn(){
  digitalWrite(in1,HIGH);
  digitalWrite(in2,LOW);
  analogWrite(ena, TURN_SPEED); 
  digitalWrite(in3,LOW);
  digitalWrite(in4,HIGH);
  analogWrite(enb, TURN_SPEED); }