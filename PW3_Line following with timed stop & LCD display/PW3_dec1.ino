#include <LiquidCrystal.h>

// ================================================================
// ----------------------- LCD SETUP ------------------------------
// ================================================================
LiquidCrystal lcd(8, 9, 4, 5, 6, 7);
const int LCD_BACKLIGHT = 10;

// ================================================================
// ----------------------- LINE SENSORS ---------------------------
// ================================================================
const int S_EDGE   = A4;
const int S_FINISH = A5;

bool blackIsHigh = false;

int lastDirection = 0;   // -1 = turned left, +1 = turned right

// ================================================================
// ----------------------- MOTOR DRIVER ---------------------------
// ================================================================
const int ENA = 11;
const int IN1 = 12;
const int IN2 = 2;

const int ENB = 3;
const int IN3 = A1;
const int IN4 = A2;

int SPEED_FAST = 180;
int SPEED_SLOW = 10;
int SEARCH_PWM = 160;

// ================================================================
// ----------------------- ENCODERS -------------------------------
// ================================================================
const int ENC_LEFT  = A3;
const int ENC_RIGHT = 13;

volatile unsigned long leftPulses  = 0;
volatile unsigned long rightPulses = 0;

const float PULSES_PER_REV = 20.0;
const float WHEEL_CIRC_CM  = 20.41;

// ➤ TASK 1 UPDATE
const float TARGET_DISTANCE_CM = 300.0;     // group 30 → 300 cm
const int STOP_TIME = 3000;                 // group 30 is EVEN → stop 3 sec

bool stopDone = false;
unsigned long stopStartTime = 0;
unsigned long startTime     = 0;
unsigned long lastLcdUpdate = 0;

unsigned long finalLineStart = 0;
const unsigned long FINAL_LINE_HOLD_MS = 80;   // must hold both-black for 80ms
bool finalStop = false;

// ================================================================
// ----------------------- 90-DEGREE TURNING -----------------------
// ================================================================

// pulses needed to rotate robot exactly 90 degrees
// (Tune this value during testing)
const int TURN_90_PULSES = 12;   

bool turnMode = false;
int turningDirection = 0;   // +1 = right, -1 = left
unsigned long turnStartPulses = 0;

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
ISR(PCINT1_vect) {
  if (digitalRead(A3) == HIGH) leftPulses++;
}

ISR(PCINT0_vect) {
  if (digitalRead(13) == HIGH) rightPulses++;
}

void initEncoders() {
  pinMode(A3, INPUT_PULLUP);
  PCICR  |= (1 << PCIE1);
  PCMSK1 |= (1 << PCINT11);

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

  // -------------------- CALIBRATION ------------------------
  lcd.clear();
  lcd.setCursor(0,0); lcd.print("Cal 1/2 WHITE");
  lcd.setCursor(0,1); lcd.print("Press SELECT");
  while (readKey() != SELECT_KEY) delay(20);
  int w = digitalRead(S_EDGE); delay(200);

  lcd.clear();
  lcd.setCursor(0,0); lcd.print("Cal 2/2 BLACK");
  lcd.setCursor(0,1); lcd.print("Press SELECT");
  while (readKey() != SELECT_KEY) delay(20);
  int b = digitalRead(S_EDGE); delay(200);

  blackIsHigh = (b > w);

  lcd.clear();
  lcd.print("Cal OK");
  delay(800);

  lcd.clear();
  lcd.print("Press SELECT");
}

void turn90(int dir) {   // dir: +1 = right, -1 = left
  turnMode = true;
  turningDirection = dir;

  noInterrupts();
  turnStartPulses = (leftPulses + rightPulses) / 2;
  interrupts();

  // Start rotation
  if (dir > 0) {
    drive(SEARCH_PWM, -SEARCH_PWM);   // turn RIGHT
  } else {
    drive(-SEARCH_PWM, SEARCH_PWM);   // turn LEFT
  }
}

// ================================================================
// ----------------------- LOOP -----------------------------------
// ================================================================
void loop() {

  // Wait for user start
  while (readKey() != SELECT_KEY) { stopMotors(); delay(20); }

  // Reset values
  noInterrupts();
  leftPulses = rightPulses = 0;
  interrupts();

  startTime = millis();
  stopDone  = false;

  finalStop = false;         
finalLineStart = 0;        

  lcd.clear();
  lcd.print("Following...");

  // ===========================================================
  // ----------------------- MAIN LOOP --------------------------
  // ===========================================================
  while (1) {

    unsigned long now = millis();

    // --------- CALCULATE DISTANCE ----------
    noInterrupts();
    unsigned long lp = leftPulses;
    unsigned long rp = rightPulses;
    interrupts();

    float avgPulse = (lp + rp) * 0.5;
    float dist_cm  = avgPulse * (WHEEL_CIRC_CM / PULSES_PER_REV);

    // ===============================================================
    //    TASK 1 — CHECK IF REACHED 300 CM THEN STOP FOR 3 SECONDS
    // ===============================================================
    if (!stopDone && dist_cm >= TARGET_DISTANCE_CM) {
      stopDone = true;
      stopStartTime = now;

      stopMotors();
      lcd.clear();
      lcd.print("STOP 3 SECONDS");
    }

    // HOLD STOP (3 seconds)
    if (stopDone && (now - stopStartTime < STOP_TIME)) {
      continue;  // stay stopped
    }

    // AFTER STOP → continue following the line
    // ---------------- READ SENSORS ----------------
    int rawR = digitalRead(S_EDGE);
    int rawL = digitalRead(S_FINISH);

    bool rightBlack = blackIsHigh ? (rawR == HIGH) : (rawR == LOW);
    bool leftBlack  = blackIsHigh ? (rawL == HIGH) : (rawL == LOW);

    // ===============================================================
//          FINAL LINE DETECTION (STOP AT END OF LINE)
// ===============================================================
if (!finalStop) {

    bool bothBlack = rightBlack && leftBlack;

    if (bothBlack) {
        drive(80, 80);   // slow for detection

        if (finalLineStart == 0) finalLineStart = now;

        if (now - finalLineStart > 80) {   // faster detection
            finalStop = true;
            stopMotors();
            lcd.clear();
            lcd.print("FINAL LINE STOP");
            while(1);
        }
    } else {
        finalLineStart = 0;
    }
}

if (finalStop) continue;


    // ---------------- LINE FOLLOWING ----------------
   // ------------------- IMPROVED, STABLE LINE FOLLOWING --------------------
if (rightBlack && leftBlack) {
    // Centered on the line
    drive(SPEED_FAST, SPEED_FAST);
    lastDirection = 0;   // straight
}
else if (!rightBlack && leftBlack) {
    // Robot drifted LEFT → correct RIGHT
    drive(SPEED_SLOW, SPEED_FAST);
    lastDirection = +1;
    delay(80);  // small smoothing delay
}
else if (rightBlack && !leftBlack) {
    // Robot drifted RIGHT → correct LEFT
    drive(SPEED_FAST, SPEED_SLOW);
    lastDirection = -1;
    delay(80);
}
else {
    // Line lost: use last known direction to search
    if (lastDirection > 0) {
        drive(SEARCH_PWM, -SEARCH_PWM);  // spin right
    } else {
        drive(-SEARCH_PWM, SEARCH_PWM);  // spin left
    }
    delay(50);
}

// =======================================================
// ---------------- 90 DEGREE TURN HANDLER ---------------
// =======================================================
if (turnMode) {
    // check distance pulses rotated
    noInterrupts();
    unsigned long avgNow = (leftPulses + rightPulses) / 2;
    interrupts();

    if (avgNow - turnStartPulses >= TURN_90_PULSES) {
        turnMode = false;
        drive(0, 0);
        delay(150);
    }
    continue;  // skip normal following until turn done
}

else {
    // ------------------------- 90° TURN DETECTION -------------------------
    // BOTH sensors white = strong indicator of corner / junction
    if (lastDirection == +1) {
        turn90(+1);   // perform RIGHT TURN
    } else if (lastDirection == -1) {
        turn90(-1);   // perform LEFT TURN
    } else {
        // Still lost; rotate based on last known direction
        drive(-SEARCH_PWM, SEARCH_PWM);
    }
}

    // ---------------- LCD UPDATE ----------------
    if (now - lastLcdUpdate > 100) {
      lastLcdUpdate = now;

      float t_s = (now - startTime)/1000.0;

      lcd.setCursor(0,0);
      lcd.print("t=");
      lcd.print(t_s,1);
      lcd.print("s ");

      lcd.print("d=");
      lcd.print(dist_cm,1);
      lcd.print("cm   ");
    }

    delay(4);
  }
}




