
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <math.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);
Adafruit_MPU6050 mpu;

// Pin assignments
const int MQ2_AOUT_PIN = 34;
const int STEP_PIN = 26;
const int DIR_PIN = 33;
const int EN_PIN = 23;
const int BUZZER_PIN = 25;
const int CANCEL_PIN = 27;

// Fixed RGUKT RK Valley demo location
const double LOCATION_LATITUDE = 14.335300;
const double LOCATION_LONGITUDE = 78.536915;
const char PLUS_CODE[] = "7J6W8GMP+X5";

// Alcohol detection threshold
const int ALCOHOL_THRESHOLD = 2000;

// Accident detection settings
const float CRASH_DELTA_G = 1.0;
const float CALM_DELTA_G = 0.25;
const int REQUIRED_IMPACT_READINGS = 3;
const unsigned long CANCEL_WINDOW_MS = 5000;

// LCD alert timing
const unsigned long LOCATION_SCREEN_DELAY_MS = 3000;
const unsigned long ALERT_DISPLAY_MS = 9000;
const unsigned long CANCEL_MESSAGE_MS = 1500;

bool mpuReady = false;
bool accidentPending = false;
bool crashAlertActive = false;
bool crashArmed = true;
bool locationScreenShown = false;
bool cancelMessageActive = false;

int impactReadings = 0;
int lastCountdownShown = -1;

float baselineG = 1.0;
float accelerationG = 1.0;
float accelerationChangeG = 0.0;

unsigned long pendingStartMs = 0;
unsigned long alertStartMs = 0;
unsigned long cancelMessageStartMs = 0;
unsigned long lastLcdUpdateMs = 0;
unsigned long lastStepMicros = 0;
unsigned long lastSensorPrintMs = 0;

bool stepState = false;

// Debounced button press detector
bool cancelButtonPressed() {
  static bool lastRawState = HIGH;
  static bool stableState = HIGH;
  static unsigned long lastChangeMs = 0;

  bool rawState = digitalRead(CANCEL_PIN);

  if (rawState != lastRawState) {
    lastRawState = rawState;
    lastChangeMs = millis();
  }

  if (millis() - lastChangeMs >= 30 &&
      rawState != stableState) {
    stableState = rawState;

    if (stableState == LOW) {
      return true;
    }
  }

  return false;
}

void showNormalStatus(bool alcoholDetected) {
  lcd.clear();

  if (alcoholDetected) {
    lcd.setCursor(0, 0);
    lcd.print("ALCOHOL DETECTED");
    lcd.setCursor(0, 1);
    lcd.print("Motor locked");
  } else {
    lcd.setCursor(0, 0);
    lcd.print("Alcohol: CLEAR");
    lcd.setCursor(0, 1);
    lcd.print("Ride enabled");
  }
}

void showPendingCountdown(int secondsLeft) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Possible crash!");
  lcd.setCursor(0, 1);
  lcd.print("Cancel: ");
  lcd.print(secondsLeft);
  lcd.print(" sec");
}

void showCancelledMessage() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Alert cancelled");
  lcd.setCursor(0, 1);
  lcd.print("No alert sent");
}

void showAccidentMessage() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("ACCIDENT DETECTED");
  lcd.setCursor(0, 1);
  lcd.print("Sending alert...");
}

void showLocationOnLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Lat:");
  lcd.print(LOCATION_LATITUDE, 6);
  lcd.setCursor(0, 1);
  lcd.print("Lon:");
  lcd.print(LOCATION_LONGITUDE, 6);
}

void printAccidentAlert(int mq2Reading, float accelChange) {
  Serial.println();
  Serial.println("=== SIMULATED EMERGENCY ALERT ===");
  Serial.println("Accident confirmed after cancellation countdown.");

  Serial.print("MQ2 AOUT ADC: ");
  Serial.println(mq2Reading);

  Serial.print("Acceleration change: ");
  Serial.print(accelChange, 2);
  Serial.println(" g");

  Serial.print("Latitude: ");
  Serial.println(LOCATION_LATITUDE, 6);

  Serial.print("Longitude: ");
  Serial.println(LOCATION_LONGITUDE, 6);

  Serial.print("Plus Code: ");
  Serial.println(PLUS_CODE);

  Serial.print("Map: https://maps.google.com/?q=");
  Serial.print(LOCATION_LATITUDE, 6);
  Serial.print(",");
  Serial.println(LOCATION_LONGITUDE, 6);

  Serial.println("Location label: Fixed RGUKT RK Valley demo location.");
  Serial.println("Guardian alert: Please check on the rider.");
  Serial.println("Hospital alert: Possible accident; please verify.");
  Serial.println("(Simulation only; no real messages were sent.)");
  Serial.println("=================================");
}

void startAccidentCountdown() {
  accidentPending = true;
  crashArmed = false;
  impactReadings = 0;
  pendingStartMs = millis();
  lastCountdownShown = -1;
  cancelMessageActive = false;

  // Stop the stepper during cancellation window
  digitalWrite(EN_PIN, HIGH);
  digitalWrite(STEP_PIN, LOW);

  showPendingCountdown(CANCEL_WINDOW_MS / 1000);

  Serial.println("Possible impact. Press GPIO 27 button within 5 seconds to cancel.");
}

void triggerCrashAlert(int mq2Reading) {
  accidentPending = false;
  crashAlertActive = true;
  locationScreenShown = false;
  alertStartMs = millis();

  digitalWrite(EN_PIN, HIGH);
  digitalWrite(STEP_PIN, LOW);
  tone(BUZZER_PIN, 1000);

  showAccidentMessage();
  printAccidentAlert(mq2Reading, accelerationChangeG);
}

void cancelAccidentAlert() {
  bool cancelledBeforeAlert = accidentPending;

  accidentPending = false;
  crashAlertActive = false;
  impactReadings = 0;
  crashArmed = false;

  noTone(BUZZER_PIN);

  cancelMessageActive = true;
  cancelMessageStartMs = millis();

  showCancelledMessage();

  if (cancelledBeforeAlert) {
    Serial.println("Possible accident cancelled. No emergency alert was sent.");
  } else {
    Serial.println("Local alarm stopped.");
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(MQ2_AOUT_PIN, INPUT);
  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  pinMode(EN_PIN, OUTPUT);
  pinMode(CANCEL_PIN, INPUT_PULLUP);

  digitalWrite(EN_PIN, HIGH);
  digitalWrite(STEP_PIN, LOW);
  digitalWrite(DIR_PIN, HIGH);

  Wire.begin(21, 22);

  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SafeRide starting");

  if (mpu.begin()) {
    mpuReady = true;

    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

    // Keep MPU6050 still while measuring startup baseline
    sensors_event_t a, g, temp;
    float sumG = 0.0;

    for (int i = 0; i < 20; i++) {
      mpu.getEvent(&a, &g, &temp);

      float magnitude = sqrt(
        a.acceleration.x * a.acceleration.x +
        a.acceleration.y * a.acceleration.y +
        a.acceleration.z * a.acceleration.z
      );

      sumG += magnitude / 9.80665;
      delay(50);
    }

    baselineG = sumG / 20.0;

  } else {
    Serial.println("ERROR: MPU6050 not found. Check I2C wiring.");

    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("MPU6050 missing");
  }

  Serial.println("SafeRide ready.");
  Serial.println("MQ2 AOUT: GPIO 34.");
  Serial.println("Cancel button: GPIO 27 to GND.");
  Serial.println("Alert location is fixed to the RGUKT RK Valley demo coordinates.");
}

void loop() {
  int mq2Reading = analogRead(MQ2_AOUT_PIN);
  bool alcoholDetected = mq2Reading >= ALCOHOL_THRESHOLD;

  if (mpuReady) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    float magnitude = sqrt(
      a.acceleration.x * a.acceleration.x +
      a.acceleration.y * a.acceleration.y +
      a.acceleration.z * a.acceleration.z
    );

    accelerationG = magnitude / 9.80665;
    accelerationChangeG = fabs(accelerationG - baselineG);

    if (crashArmed && !accidentPending && !crashAlertActive) {
      if (accelerationChangeG >= CRASH_DELTA_G) {
        impactReadings++;
      } else {
        impactReadings = 0;
      }

      if (impactReadings >= REQUIRED_IMPACT_READINGS) {
        startAccidentCountdown();
      }
    }

    // Rearm after sensor settles near baseline
    if (!crashArmed && !accidentPending && !crashAlertActive &&
        accelerationChangeG < CALM_DELTA_G) {
      crashArmed = true;
      impactReadings = 0;
    }
  }

  // Print live readings every 500 ms
  if (millis() - lastSensorPrintMs >= 500) {
    lastSensorPrintMs = millis();

    Serial.print("MQ2 AOUT ADC: ");
    Serial.print(mq2Reading);

    Serial.print(" | Alcohol status: ");
    Serial.print(alcoholDetected ? "DETECTED" : "CLEAR");

    Serial.print(" | Acceleration: ");
    Serial.print(accelerationG, 2);

    Serial.print(" g | Change: ");
    Serial.print(accelerationChangeG, 2);
    Serial.println(" g");
  }

  // Process button before countdown expiry
  if (cancelButtonPressed() &&
      (accidentPending || crashAlertActive)) {
    cancelAccidentAlert();
  }

  // Send simulated alert after five-second window expires
  if (accidentPending) {
    unsigned long elapsed = millis() - pendingStartMs;

    if (elapsed >= CANCEL_WINDOW_MS) {
      triggerCrashAlert(mq2Reading);
    } else {
      int secondsLeft =
        (int)((CANCEL_WINDOW_MS - elapsed + 999) / 1000);

      if (secondsLeft != lastCountdownShown) {
        lastCountdownShown = secondsLeft;
        showPendingCountdown(secondsLeft);
      }
    }
  }

  // Show fixed campus location three seconds after accident message
  if (crashAlertActive) {
    unsigned long elapsed = millis() - alertStartMs;

    if (elapsed >= LOCATION_SCREEN_DELAY_MS &&
        !locationScreenShown) {
      showLocationOnLCD();
      locationScreenShown = true;
    }

    if (elapsed >= ALERT_DISPLAY_MS) {
      crashAlertActive = false;
      noTone(BUZZER_PIN);
      crashArmed = false;
      showNormalStatus(alcoholDetected);
    }
  }

  if (cancelMessageActive &&
      millis() - cancelMessageStartMs >= CANCEL_MESSAGE_MS) {
    cancelMessageActive = false;
    showNormalStatus(alcoholDetected);
  }

  // Motor disabled for detected alcohol, pending accident, or active alert
  if (!alcoholDetected && !accidentPending && !crashAlertActive) {
    digitalWrite(EN_PIN, LOW);

    if (micros() - lastStepMicros >= 1000) {
      lastStepMicros = micros();
      stepState = !stepState;
      digitalWrite(STEP_PIN, stepState);
    }
  } else {
    digitalWrite(EN_PIN, HIGH);
    digitalWrite(STEP_PIN, LOW);
  }

  if (!accidentPending && !crashAlertActive &&
      !cancelMessageActive &&
      millis() - lastLcdUpdateMs >= 1000) {
    lastLcdUpdateMs = millis();
    showNormalStatus(alcoholDetected);
  }

  delay(20);
}
