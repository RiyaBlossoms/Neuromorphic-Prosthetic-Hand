
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include "snn_weights.h"
#include <math.h>
// =====================================================
// 1. HARDWARE CONFIGURATION
// =====================================================
#define EMG_PIN 34
#define NUM_FINGERS 5
#define WINDOW_SIZE 64
#define SERVO_OPEN 150
#define SERVO_CLOSED 420
#define PCA_ADDRESS 0x40
#define SAMPLE_INTERVAL_MS 4
#define LOOP_INTERVAL_MS 20
Adafruit_PWMServoDriver pwm(PCA_ADDRESS);
// Finger order: Index, Middle, Ring, Little, Thumb
const int SERVO_CHANNELS[NUM_FINGERS] = {
  0, 1, 2, 3, 4
};
// =====================================================
// 2. FINGER RECRUITMENT
// =====================================================
const float FINGER_THRESHOLDS[NUM_FINGERS] = {
  0.20,
  0.40,
  0.60,
  0.80,
  0.90
};

// =====================================================
// 3. SENSOR VARIABLES
// =====================================================

float signalWindow[WINDOW_SIZE];
int sampleCount = 0;
float restLevel = 0.0f;
float flexLevel = 0.0f;
float smoothedSignal = 0.0f;
float activation = 0.0f;
const float SMOOTHING = 0.20f;
unsigned long lastSampleTime = 0;
unsigned long lastServoTime = 0;
bool windowReady = false;
// =====================================================
// 4. SERVO VARIABLES
// =====================================================
float targetPosition[NUM_FINGERS] = {
  0, 0, 0, 0, 0
};
float currentPosition[NUM_FINGERS] = {
  0, 0, 0, 0, 0
};
const float MAX_SERVO_STEP = 0.06f;

// =====================================================
// 5. FUNCTION DECLARATIONS
// =====================================================

float readSensor();
void calibrateSensor();
void collectSamples();
void calculateFeatures(float features[4]);
int runSNN(float features[4]);
void controlFingers(float strength);
void updateServos();
void openHand();

// =====================================================
// 6. SETUP
// =====================================================

void setup() {
  Serial.begin(115200);
  delay(1000);
  analogReadResolution(12);
  Wire.begin(21, 22);
  pwm.begin();
  pwm.setPWMFreq(50);
  randomSeed(analogRead(35));
  Serial.println();
  Serial.println("==============================");
  Serial.println("SNN PROSTHETIC HAND");
  Serial.println("==============================");
  // Initialize all servos in the open position.
  for (int i = 0; i < NUM_FINGERS; i++) {
    pwm.setPWM(
      SERVO_CHANNELS[i],
      0,
      SERVO_OPEN
    );
  }
  openHand();
  // Calibrate every time ESP32 starts.
  calibrateSensor();
  Serial.println();
  Serial.println("Calibration complete.");
  Serial.println("Starting SNN operation.");
}
// =====================================================
// 7. MAIN LOOP
// =====================================================
void loop() {
  collectSamples();
  if (windowReady) {
    float features[4];
    calculateFeatures(features);
    int prediction = runSNN(features);
    // Calculate contraction intensity.
    float averageSignal = 0.0f;
    for (int i = 0; i < WINDOW_SIZE; i++) {
      averageSignal += signalWindow[i];
    }
    averageSignal /= WINDOW_SIZE;
    activation = constrain(
      averageSignal,
      0.0f,
      1.0f
    );
    // 0 = REST
    // 1 = FLEX
    if (prediction == 1 && activation >= 0.20f) {
      controlFingers(activation);
    }
    else {
      openHand();
    }
    // Serial monitoring.
    Serial.print("SNN: ");
    Serial.print(
      prediction == 1 ? "FLEX" : "REST"
    );
    Serial.print(" | Activation: ");
    Serial.print(activation * 100.0f, 1);
    Serial.print("% | Fingers: ");
    for (int i = 0; i < NUM_FINGERS; i++) {
      Serial.print(
        targetPosition[i] > 0.01f ? "1" : "0"
      );
      Serial.print(" ");
    }
    Serial.println();
    sampleCount = 0;
    windowReady = false;
  }
  updateServos();
}
// =====================================================
// 8. MUSCLE SENSOR READING
// =====================================================
float readSensor() {
  const int READ_COUNT = 8;
  long total = 0;
  for (int i = 0; i < READ_COUNT; i++) {
    total += analogRead(EMG_PIN);
    delayMicroseconds(100);
  }
  return (float)total / READ_COUNT;
}
// =====================================================
// 9. STARTUP CALIBRATION
// =====================================================
void calibrateSensor() {
  // -------------------------------------
  // REST CALIBRATION
  // -------------------------------------
  Serial.println();
  Serial.println("==============================");
  Serial.println("REST CALIBRATION");
  Serial.println("==============================");
  Serial.println("Relax your forearm.");
  Serial.println("Get ready...");
  delay(1500);
  Serial.println("RECORDING REST NOW!");
  float total = 0.0f;
  int count = 0;
  unsigned long startTime = millis();
  // Record REST for 3 seconds.
  while (millis() - startTime < 3000) {
    total += readSensor();
    count++;
    delay(5);
  }
  if (count == 0) {
    Serial.println("REST recording failed.");
    while (true) {
      delay(100);
    }
  }
  restLevel = total / count;
  Serial.print("REST LEVEL: ");
  Serial.println(restLevel);

  // -------------------------------------
  // FLEX CALIBRATION
  // -------------------------------------

  Serial.println();
  Serial.println("==============================");
  Serial.println("FLEX CALIBRATION");
  Serial.println("==============================");
  Serial.println("Relax your forearm for now.");
  Serial.println("Prepare to contract your muscle.");
  delay(1000);
  Serial.println();
  Serial.println("FLEX NOW!");
  Serial.println("Contract your forearm muscle.");
  Serial.println("Hold the contraction.");
  Serial.println("Recording starts in 3 seconds...");
  // Wait 3 seconds AFTER saying FLEX NOW.
  delay(3000);
  Serial.println();
  Serial.println("RECORDING FLEX NOW!");
  total = 0.0f;
  count = 0;
  startTime = millis();
  // Record FLEX for 3 seconds.
  while (millis() - startTime < 3000) {
    total += readSensor();
    count++;
    delay(5);
  }
  if (count == 0) {
    Serial.println("FLEX recording failed.");
    while (true) {
      delay(100);
    }
  }
  flexLevel = total / count;
  Serial.print("FLEX LEVEL: ");
  Serial.println(flexLevel);

  // -------------------------------------
  // CALIBRATION VALIDATION
  // -------------------------------------

  if (flexLevel <= restLevel + 1.0f) {
    Serial.println();
    Serial.println("CALIBRATION ERROR!");
    Serial.println("FLEX signal must be higher than REST.");
    Serial.println("Check sensor connections and try again.");
    while (true) {
      openHand();
      updateServos();
      delay(100);
    }
  }
  smoothedSignal = restLevel;
  Serial.println();
  Serial.println("Sensor calibrated successfully.");
}

// =====================================================
// 10. COLLECT 64 SAMPLES
// =====================================================

void collectSamples() {
  if (windowReady) {
    return;
  }
  if (millis() - lastSampleTime < SAMPLE_INTERVAL_MS) {
    return;
  }
  lastSampleTime = millis();
  float raw = readSensor();
  // Smooth the signal.
  smoothedSignal =
    SMOOTHING * raw +
    (1.0f - SMOOTHING) * smoothedSignal;
  // Normalize using startup calibration.
  float normalized =
    (smoothedSignal - restLevel) /
    (flexLevel - restLevel);
  normalized = constrain(
    normalized,
    0.0f,
    1.0f
  );
  signalWindow[sampleCount] = normalized;
  sampleCount++;
  if (sampleCount >= WINDOW_SIZE) {
    windowReady = true;
  }
}

// =====================================================
// 11. FEATURE EXTRACTION
// =====================================================

void calculateFeatures(float features[4]) {
  float sum = 0.0f;
  float squareSum = 0.0f;
  float waveformLength = 0.0f;
  for (int i = 0; i < WINDOW_SIZE; i++) {
    float x = signalWindow[i];
    sum += x;
    squareSum += x * x;
    if (i > 0) {
      waveformLength += fabs(
        signalWindow[i] - signalWindow[i - 1]
      );
    }
  }
  float mean = sum / WINDOW_SIZE;
  float variance =
    (squareSum / WINDOW_SIZE) - (mean * mean);
  variance = max(0.0f, variance);
  // Feature order:
  // RMS, MAV, Waveform Length, Variance.
  features[0] = sqrt(squareSum / WINDOW_SIZE);
  features[1] = mean;
  features[2] = waveformLength;
  features[3] = variance;
  // Feature normalization.
  for (int i = 0; i < 4; i++) {
    float range = FEAT_MAX[i] - FEAT_MIN[i];
    float normalizedFeature = 0.0f;
    if (range > 0.000001f) {
      normalizedFeature =
        (features[i] - FEAT_MIN[i]) / range;
    }
    normalizedFeature = constrain(
      normalizedFeature,
      0.0f,
      1.0f
    );
    features[i] =
      NORM_LO +
      (NORM_HI - NORM_LO) * normalizedFeature;
  }
}
// =====================================================
// 12. SNN INFERENCE
// 4 INPUTS -> 16 LIF NEURONS -> 2 OUTPUTS
// =====================================================
int runSNN(float features[4]) {
  float hiddenMembrane[16] = {0};
  float outputMembrane[2] = {0};
  int outputSpikeCount[2] = {0};
  for (int t = 0; t < TIME_STEPS; t++) {
    float inputSpikes[4] = {0};
    float hiddenSpikes[16] = {0};
    // Input spike encoding.
    for (int i = 0; i < 4; i++) {
      float probability = features[i];
      float randomValue =
        (float)random(10000) / 10000.0f;
      if (randomValue < probability) {
        inputSpikes[i] = 1.0f;
      }
    }
    // Input to hidden layer.
    for (int h = 0; h < 16; h++) {
      float current = SNN_B1[h];
      for (int i = 0; i < 4; i++) {
        current += W1[h][i] * inputSpikes[i];
      }
      hiddenMembrane[h] =
        BETA * hiddenMembrane[h] + current;

      if (hiddenMembrane[h] >= THRESHOLD) {

        hiddenSpikes[h] = 1.0f;
        hiddenMembrane[h] -= THRESHOLD;
      }
    }
    // Hidden to output layer.
    for (int o = 0; o < 2; o++) {
      float current = B2[o];
      for (int h = 0; h < 16; h++) {
        current += W2[o][h] * hiddenSpikes[h];
      }
      outputMembrane[o] =
        BETA * outputMembrane[o] + current;
      if (outputMembrane[o] >= THRESHOLD) {
        outputSpikeCount[o]++;
        outputMembrane[o] -= THRESHOLD;
      }
    }
  }
  if (outputSpikeCount[1] > outputSpikeCount[0]) {
    return 1;
  }
  return 0;
}

// =====================================================
// 13. PROGRESSIVE FINGER RECRUITMENT
// =====================================================

void controlFingers(float strength) {
  for (int i = 0; i < NUM_FINGERS; i++) {
    float start = FINGER_THRESHOLDS[i];
    float end;
    if (i < NUM_FINGERS - 1) {
      end = FINGER_THRESHOLDS[i + 1];
    }
    else {
      end = 1.0f;
    }

    if (strength <= start) {
      targetPosition[i] = 0.0f;
    }
    else {
      float progress =
        (strength - start) / (end - start);
      targetPosition[i] = constrain(
        progress,
        0.0f,
        1.0f
      );
    }
  }
}

// =====================================================
// 14. SERVO MOVEMENT
// =====================================================

void updateServos() {
  if (millis() - lastServoTime < LOOP_INTERVAL_MS) {
    return;
  }
  lastServoTime = millis();
  for (int i = 0; i < NUM_FINGERS; i++) {
    float target = targetPosition[i];
    if (currentPosition[i] < target) {
      float difference = target - currentPosition[i];
      if (difference > MAX_SERVO_STEP) {
        currentPosition[i] += MAX_SERVO_STEP;
      }
      else {
        currentPosition[i] = target;
      }
    }
    else if (currentPosition[i] > target) {
      float difference = currentPosition[i] - target;
      if (difference > MAX_SERVO_STEP) {
        currentPosition[i] -= MAX_SERVO_STEP;
      }
      else {
        currentPosition[i] = target;
      }
    }
    currentPosition[i] = constrain(
      currentPosition[i],
      0.0f,
      1.0f
    );
    int pulse = SERVO_OPEN +
      (int)(
        currentPosition[i] *
        (SERVO_CLOSED - SERVO_OPEN)
      );
    pwm.setPWM(
      SERVO_CHANNELS[i],
      0,
      pulse
    );
  }
}

// =====================================================
// 15. OPEN ALL FINGERS
// =====================================================

void openHand() {

  for (int i = 0; i < NUM_FINGERS; i++) {

    targetPosition[i] = 0.0f;

  }

}
