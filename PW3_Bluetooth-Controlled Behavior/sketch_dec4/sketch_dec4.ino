#include <SoftwareSerial.h>

// =====================================================
// BLUETOOTH SETUP (HC-05)
// =====================================================
SoftwareSerial BT(0, 1);   // RX = Pin 0, TX = Pin 1

// =====================================================
// L298N MOTOR DRIVER PINS
// =====================================================
// Left Motor
const int IN1 = 12;
const int IN2 = 2;   // 
const int ENA = 11;  // PWM pin

// Right Motor
const int IN3 = A1;
const int IN4 = A2;
const int ENB = 3;   // PWM pin

// =====================================================
// SPEED CONTROL
// =====================================================
int speedPWM = 150;   // default speed (0–255)

void setup() {
  // Motor pins
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  pinMode(ENA, OUTPUT);
  pinMode(ENB, OUTPUT);

  // Start Bluetooth
  BT.begin(9600);

  // Debug Serial
  Serial.begin(9600);
  Serial.println("Bluetooth Control Ready");

  // --- FORCE STOP ON STARTUP ---
  // This ensures the motor is stopped when you connect power/Bluetooth
  stopCar(); 
}

// =====================================================
// BASIC MOTOR FUNCTIONS
// =====================================================
void forward() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  analogWrite(ENA, speedPWM); analogWrite(ENB, speedPWM);
}

void backward() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
  analogWrite(ENA, speedPWM); analogWrite(ENB, speedPWM);
}

void leftTurn() {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  analogWrite(ENA, speedPWM); analogWrite(ENB, speedPWM);
}

void rightTurn() {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH);
  analogWrite(ENA, speedPWM); analogWrite(ENB, speedPWM);
}

void stopCar() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
  analogWrite(ENA, 0); analogWrite(ENB, 0);
}

// =====================================================
// MAIN LOOP
// =====================================================
void loop() {
  // Check if data is coming from Bluetooth
  if (BT.available()) {
    char cmd = BT.read();
    Serial.print("Received: ");
    Serial.println(cmd);

    switch (cmd) {
      case 'F': forward(); break;
      case 'B': backward(); break;
      case 'L': leftTurn(); break;
      case 'R': rightTurn(); break;
      
      // Stop Car when 'S' is received OR if you want a safety stop
      case 'S': stopCar(); break;

      // Speed levels
      case '1': speedPWM = 80;  break;
      case '2': speedPWM = 100; break;
      case '3': speedPWM = 120; break;
      case '4': speedPWM = 140; break;
      case '5': speedPWM = 160; break;
      case '6': speedPWM = 180; break;
      case '7': speedPWM = 200; break;
      case '8': speedPWM = 220; break;
      case '9': speedPWM = 255; break;
    }
  }
}
