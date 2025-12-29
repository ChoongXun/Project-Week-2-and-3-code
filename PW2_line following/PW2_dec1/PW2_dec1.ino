#include <LiquidCrystal.h>

// ================================================================
// ----------------------- LCD SETUP ------------------------------
// ================================================================
LiquidCrystal lcd(8, 9, 4, 5, 6, 7);
const int LCD_BACKLIGHT = 10;

// ================================================================
// ----------------------- LINE SENSORS ---------------------------
// ================================================================
// Main line-follow sensor (RIGHT)
const int S_EDGE   = A4;      // Right IR sensor OUT pin
// Second finish sensor (LEFT)
const int S_FINISH = A5;      // Left IR sensor OUT pin

bool blackIsHigh = false;     // determined during calibration

// ================================================================
// ----------------------- MOTOR DRIVER ---------------------------
// ================================================================
const int ENA = 11; // Left PWM
const int IN1 = 12; // Left dir
const int IN2 = 2;  // Left dir

const int ENB = 3;  // Right PWM
const int IN3 = A1; // Right dir
const int IN4 = A2; // Right dir

// Speeds
int SPEED_FAST = 180;
int SPEED_SLOW = 10;
int SEARCH_PWM = 160;

// Corner-detection timing (still here if you want later)
const unsigned long LOST_TIMEOUT_MS = 660;
unsigned long lastBlackTime = 0;

// ================================================================
// ----------------------- ENCODERS -------------------------------
// ================================================================
const int ENC_LEFT  = A3;   // left encoder
const int ENC_RIGHT = 13;   // right encoder
bool finishArmed = false;

volatile unsigned long leftPulses  = 0;
volatile unsigned long rightPulses = 0;

const float PULSES_PER_REV = 20.0;
const float WHEEL_CIRC_CM  = 20.41;

unsigned long startTime     = 0;
unsigned long lastLcdUpdate = 0;

// ================================================================
// ----------------------- FINISH DETECTION ------------------------
// ================================================================
unsigned long blackStableStart = 0;
bool blackStable = false;

// how long both sensors must stay black
const unsigned long FINISH_BLACK_MS = 68;     

// when to arm finish detection (ms after start)
const unsigned long FINISH_ARM_MS   = 28000UL;   // <- TUNE THIS

// ================================================================
// ----------------------- BUTTON HANDLING -------------------------
// ================================================================
enum Key { NONE, SELECT_KEY };

Key readKey() {
  int x = analogRead(A0);
  if (x > 650 && x < 850) return SELECT_KEY;
  return NONE;
}

// ================================================================
// ----------------------- ENCODER ISRs ---------------------------
// ================================================================
ISR(PCINT1_vect) {        // A0–A5 pin group
  if (digitalRead(A3) == HIGH) leftPulses++;
}

ISR(PCINT0_vect) {        // D8–D13 pin group
  if (digitalRead(13) == HIGH) rightPulses++;
}

void initEncoders() {
  // LEFT encoder = A3
  pinMode(A3, INPUT_PULLUP);
  PCICR  |= (1 << PCIE1);
  PCMSK1 |= (1 << PCINT11);

  // RIGHT encoder = D13
  pinMode(13, INPUT_PULLUP);
  PCICR  |= (1 << PCIE0);
  PCMSK0 |= (1 << PCINT5);
}

// ================================================================
// ----------------------- MOTOR HELPERS --------------------------
// ================================================================
void drive(int L, int R) {
  if (L >= 0) { digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); }
  else        { digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  L = -L; }

  if (R >= 0) { digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); }
  else        { digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);  R = -R; }

  analogWrite(ENA, constrain(L,0,255));
  analogWrite(ENB, constrain(R,0,255));
}

void stopMotors() {
  analogWrite(ENA, 0);
  analogWrite(ENB, 0);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

// ================================================================
// ----------------------- SETUP ----------------------------------
// ================================================================
void setup() {
  pinMode(LCD_BACKLIGHT, OUTPUT);
  digitalWrite(LCD_BACKLIGHT, HIGH);
  lcd.begin(16,2);

  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  stopMotors();

  pinMode(S_EDGE,   INPUT);
  pinMode(S_FINISH, INPUT);

  initEncoders();

  // -------------------- CALIBRATION (A4) ------------------------
  lcd.clear();
  lcd.setCursor(0,0); lcd.print("Cal 1/2: WHITE");
  lcd.setCursor(0,1); lcd.print("Place & SELECT");

  while (readKey() != SELECT_KEY) delay(20);
  delay(150);
  int w = digitalRead(S_EDGE);

  lcd.clear();
  lcd.setCursor(0,0); lcd.print("Cal 2/2: BLACK");
  lcd.setCursor(0,1); lcd.print("Place & SELECT");

  while (readKey() != SELECT_KEY) delay(20);
  delay(150);
  int b = digitalRead(S_EDGE);

  blackIsHigh = (b > w);

  lcd.clear();
  lcd.setCursor(0,0); lcd.print("Cal OK");
  lcd.setCursor(0,1); lcd.print(blackIsHigh ? "BLACK = HIGH" : "BLACK = LOW");
  delay(1000);

  lcd.clear();
  lcd.setCursor(0,0); lcd.print("2-sensor follow");
  lcd.setCursor(0,1); lcd.print("Press SELECT");
}

// ================================================================
// ----------------------- LOOP -----------------------------------
// ================================================================
void loop() {
  while (readKey() != SELECT_KEY) {
    stopMotors();
    delay(20);
  }

  // reset encoder counts
  noInterrupts();
  leftPulses  = 0;
  rightPulses = 0;
  interrupts();

  startTime      = millis();
  lastLcdUpdate  = startTime;
  blackStable    = false;
  finishArmed    = false;

  lcd.clear();
  lcd.setCursor(0,0); lcd.print("t=0.0s d=0.0cm");
  lcd.setCursor(0,1); lcd.print("Following line");

  // ------------------------- RUNNING -------------------------
  while (1) {
    unsigned long now = millis();

    // ===== ARM FINISH AFTER SOME TIME =====
    if (!finishArmed && (now - startTime >= FINISH_ARM_MS)) {
      finishArmed = true;
    }

    // ===== READ BOTH SENSORS =====
    int  rawRight = digitalRead(S_EDGE);
    int  rawLeft  = digitalRead(S_FINISH);

    bool rightBlack = blackIsHigh ? (rawRight == HIGH) : (rawRight == LOW);
    bool leftBlack  = blackIsHigh ? (rawLeft  == LOW) : (rawLeft  == HIGH);

    bool bothBlack  = rightBlack && leftBlack;
    bool bothWhite  = !rightBlack && !leftBlack;

    // ============= FINISH: BOTH BLACK FOR >= FINISH_BLACK_MS AND ARMED =============
    if (finishArmed && bothBlack) {
      if (!blackStable) {
        blackStable      = true;
        blackStableStart = now;
      }

      if (now - blackStableStart >= FINISH_BLACK_MS) {
        // Finish condition met
        stopMotors();

        float t_s = (now - startTime) / 1000.0;

        noInterrupts();
        unsigned long lp = leftPulses;
        unsigned long rp = rightPulses;
        interrupts();

        float avg     = (lp + rp) * 0.5;
        float dist_cm = avg * (WHEEL_CIRC_CM / PULSES_PER_REV);

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("FINISH t=");
        lcd.print(t_s, 1);
        lcd.print("s");

        lcd.setCursor(0, 1);
        lcd.print("d=");
        lcd.print(dist_cm, 1);
        lcd.print("cm");

        while (1) { delay(1000); }
      }
    } else {
      blackStable = false;
    }

    // ===================== LINE FOLLOW BEHAVIOUR =====================
    if (bothBlack) {
      // While both are black but NOT yet stable/armed → go straight a bit
      drive(SPEED_FAST, SPEED_FAST);
      lcd.setCursor(0,1); lcd.print("CENTER -> straight");
    }
    else if (!rightBlack && leftBlack) {
      // Right WHITE, Left BLACK -> robot too far left -> turn LEFT
      drive(SPEED_SLOW, SPEED_FAST);   // right wheel faster
      lcd.setCursor(0,1); lcd.print("R=W, L=B -> LEFT ");
      delay(130);
    }
    else if (rightBlack && !leftBlack) {
      // Left WHITE, Right BLACK -> robot too far right -> turn RIGHT
      drive(SPEED_FAST, SPEED_SLOW);   // left wheel faster
      lcd.setCursor(0,1); lcd.print("L=W, R=B -> RIGHT");
    }
    else if (bothWhite) {
      // Both WHITE: no line under either -> search (spin)
      drive(SEARCH_PWM, -SEARCH_PWM);  // spin right
      lcd.setCursor(0,1); lcd.print("LOST -> search R ");
    }

    // ---------------- LCD UPDATE (every 100 ms) ----------------
    if (now - lastLcdUpdate >= 100) {
      lastLcdUpdate = now;

      float t_s = (now - startTime)/1000.0;

      noInterrupts();
      unsigned long lp = leftPulses;
      unsigned long rp = rightPulses;
      interrupts();

      float avg     = (lp + rp)*0.5;
      float dist_cm = avg * (WHEEL_CIRC_CM / PULSES_PER_REV);

      lcd.setCursor(0,0);
      lcd.print("t=");
      lcd.print(t_s,1);
      lcd.print("s ");

      lcd.print("d=");
      lcd.print(dist_cm,1);
      lcd.print("cm ");
    }

    delay(4);
  }
}
