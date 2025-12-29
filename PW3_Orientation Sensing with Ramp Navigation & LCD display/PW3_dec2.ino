#include <LiquidCrystal.h>
#include <Wire.h>
#include <MPU6050_tockn.h>

// ================================================================
// ----------------------- LCD SETUP ------------------------------
// ================================================================
LiquidCrystal lcd(8, 9, 4, 5, 6, 7);
const int LCD_BACKLIGHT = 10;

// ================================================================
// ----------------------- MPU6050 SETUP --------------------------
// ================================================================
MPU6050 mpu(Wire);

// Ramp detection thresholds
const float CLIMB_THRESHOLD = 10.0;   // climbing
const float PEAK_CROSSING   = -3.0;   // peak detected when pitch goes negative

// Rotation
const float TURN_TARGET     = 360.0;

// ================================================================
// ----------------------- MOTOR PINS -----------------------------
// ================================================================
const int ENA = 11;
const int IN1 = 12;
const int IN2 = 2;

const int ENB = 3;
const int IN3 = A1;
const int IN4 = A2;

int SPEED_FWD  = 130;
int SPEED_TURN = 150;

// ================================================================
// ----------------------- STATE MACHINE --------------------------
// ================================================================
// 0 = approach
// 1 = climbing
// 2 = 4-sec stop
// 3 = rotate 360
// 4 = finish ON TOP
int stepMode = 0;

unsigned long timerStart = 0;
unsigned long lastLCD    = 0;
float yawStart = 0;

// ================================================================
// ----------------------- MOTOR CONTROL ---------------------------
// ================================================================
void drive(int L, int R) {
  if (L >= 0) { digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); }
  else        { digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  L = -L; }

  if (R >= 0) { digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); }
  else        { digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);  R = -R; }

  analogWrite(ENA, constrain(L,0,255));
  analogWrite(ENB, constrain(R,0,255));
}

void activeBrake() {
  drive(-200, -200);
  delay(250);
  drive(0, 0);
}

// ================================================================
// ----------------------- SETUP ----------------------------------
// ================================================================
void setup() {

  pinMode(LCD_BACKLIGHT, OUTPUT);
  digitalWrite(LCD_BACKLIGHT, HIGH);
  lcd.begin(16,2);

  lcd.print("Calibrating...");
  delay(200);

  pinMode(ENA, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);

  Wire.begin();
  mpu.begin();

  lcd.setCursor(0,1);
  lcd.print("Keep Still!");
  mpu.calcGyroOffsets(true);

  lcd.clear();
  lcd.print("Task 2 Ready");
  delay(900);
}

// ================================================================
// ----------------------- MAIN LOOP ------------------------------
// ================================================================
void loop() {

  mpu.update();
  float pitch = mpu.getAngleX();
  float yaw   = mpu.getAngleY();

  // LCD update
  if (millis() - lastLCD > 200) {
    lastLCD = millis();
    lcd.setCursor(0,0);
    lcd.print("Step:");
    lcd.print(stepMode);
    lcd.print(" P:");
    lcd.print((int)pitch);
    lcd.print("   ");
  }

  // ---------------- STEP 0: APPROACH RAMP ----------------
  if (stepMode == 0) {
    drive(SPEED_FWD, SPEED_FWD);

    if (pitch > CLIMB_THRESHOLD) {
      stepMode = 1; // climbing
    }
  }

  // ---------------- STEP 1: CLIMBING ---------------------
  else if (stepMode == 1) {
    drive(SPEED_FWD, SPEED_FWD);

    // detect peak (slope from + angle → negative angle)
    if (pitch < PEAK_CROSSING) {
      activeBrake();
      stepMode = 2;
      timerStart = millis();
    }
  }

  // ---------------- STEP 2: STOP 4 SECONDS -----------------
  else if (stepMode == 2) {
    drive(0,0);

    unsigned long elapsed = millis() - timerStart;

    lcd.setCursor(0,1);
    lcd.print("Wait: ");
    lcd.print(4 - elapsed/1000);
    lcd.print("s     ");

    if (elapsed >= 4000) {
      yawStart = yaw;
      lcd.clear();
      stepMode = 3;
    }
  }

  // ---------------- STEP 3: ROTATE 360 ---------------------
  else if (stepMode == 3) {
    drive(-SPEED_TURN, SPEED_TURN);

    float turned = abs(yaw - yawStart);

    lcd.setCursor(0,0);
    lcd.print("Rotating...   ");
    lcd.setCursor(0,1);
    lcd.print("Deg:");
    lcd.print((int)turned);
    lcd.print("   ");

    if (turned >= TURN_TARGET) {
      activeBrake();
      stepMode = 4;
      lcd.clear();
    }
  }

  // ---------------- STEP 4: FINISH ON TOP -------------------
  else if (stepMode == 4) {
    drive(0,0);
    lcd.setCursor(0,0);
    lcd.print("Done on TOP!   ");
    while(1);
  }
}



