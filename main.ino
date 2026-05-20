// =====================================================
// DYNAMIC AUDIO REACTIVE DFPLAYER SYSTEM
// =====================================================
//
// FEATURES
// -----------------------------------------------------
// - LEFT MIC controls song selection
// - RIGHT MIC controls LEDs
// - Runtime serial tuning
// - Dynamic thresholds
// - Persistent smoothing
// - Hysteresis
// - Stability protection
//
// SERIAL COMMANDS
// -----------------------------------------------------
//
// SONG THRESHOLDS
// T12=2500
// T23=4500
// T34=7500
//
// HYSTERESIS
// HYS=700
//
// LED SENSITIVITY
// LEDMAX=2500
//
// NOISE FLOOR
// NOISE=350
//
// SMOOTHING
// SMOOTH=92
//
// STABILITY
// STABLE=40
//
// SHOW CURRENT SETTINGS
// STATUS
//
// =====================================================

#include <Adafruit_NeoPixel.h>
#include "driver/i2s.h"

// =====================================================
// DFPLAYER IO CONTROL
// =====================================================

#define DF_IO1 22
#define DF_IO2 23

// =====================================================
// LED CONFIG
// =====================================================

#define LED_PIN       2
#define NUM_PIXELS    45

Adafruit_NeoPixel strip(
  NUM_PIXELS,
  LED_PIN,
  NEO_GRB + NEO_KHZ800
);

// =====================================================
// I2S CONFIG
// =====================================================

#define I2S_WS   15
#define I2S_SD   32
#define I2S_SCK  14

#define I2S_PORT I2S_NUM_0

int32_t samples[2048];

// =====================================================
// AUDIO LEVELS
// =====================================================

float leftMicLevel  = 0;
float rightMicLevel = 0;

// =====================================================
// TRACK STATE MACHINE
// =====================================================

const int TOTAL_TRACKS = 4;

int currentTrack = 1;

unsigned long lastTriggerTime = 0;

// =====================================================
// RUNTIME TUNABLE PARAMETERS
// =====================================================

// Thresholds
int THRESH_1_TO_2 = 2500;
int THRESH_2_TO_3 = 4500;
int THRESH_3_TO_4 = 7500;

// LED scaling
int LED_MAX_LEVEL = 2500;

// Noise rejection
int NOISE_FLOOR = 350;

// Hysteresis
int HYSTERESIS = 700;

// Stability
int STABILITY_REQUIRED = 40;

// Debounce
int DEBOUNCE_TIME = 2500;

// Smoothing
float SMOOTHING_ALPHA = 0.92;

// =====================================================
// MOVING AVERAGE
// =====================================================

const int SMOOTHING_SAMPLES = 10;

int levelHistory[SMOOTHING_SAMPLES];

int historyIndex = 0;

long smoothedLevel = 0;

int trackStabilityCounter = 0;

// =====================================================
// BUTTON HELPERS
// =====================================================

void pressIO1() {

  digitalWrite(DF_IO1, LOW);

  delay(180);

  digitalWrite(DF_IO1, HIGH);

  delay(350);
}

void pressIO2() {

  digitalWrite(DF_IO2, LOW);

  delay(180);

  digitalWrite(DF_IO2, HIGH);

  delay(350);
}

// =====================================================
// SMART TRACK NAVIGATION
// =====================================================

void goToTrack(int targetTrack) {

  if (targetTrack == currentTrack) {
    return;
  }

  int forwardSteps =
    (targetTrack - currentTrack + TOTAL_TRACKS)
    % TOTAL_TRACKS;

  int backwardSteps =
    (currentTrack - targetTrack + TOTAL_TRACKS)
    % TOTAL_TRACKS;

  Serial.println();
  Serial.println("TRACK CHANGE");

  Serial.print("CURRENT: ");
  Serial.println(currentTrack);

  Serial.print("TARGET: ");
  Serial.println(targetTrack);

  if (forwardSteps <= backwardSteps) {

    for (int i = 0; i < forwardSteps; i++) {

      pressIO2();

      currentTrack++;

      if (currentTrack > TOTAL_TRACKS) {
        currentTrack = 1;
      }
    }
  }

  else {

    for (int i = 0; i < backwardSteps; i++) {

      pressIO1();

      currentTrack--;

      if (currentTrack < 1) {
        currentTrack = TOTAL_TRACKS;
      }
    }
  }

  Serial.print("NOW PLAYING: ");
  Serial.println(currentTrack);
}

// =====================================================
// SERIAL COMMAND PARSER
// =====================================================

void handleSerialCommands() {

  if (!Serial.available()) {
    return;
  }

  String cmd =
    Serial.readStringUntil('\n');

  cmd.trim();

  // =================================================
  // THRESHOLDS
  // =================================================

  if (cmd.startsWith("T12=")) {

    THRESH_1_TO_2 =
      cmd.substring(4).toInt();

    Serial.println("Updated T12");
  }

  else if (cmd.startsWith("T23=")) {

    THRESH_2_TO_3 =
      cmd.substring(4).toInt();

    Serial.println("Updated T23");
  }

  else if (cmd.startsWith("T34=")) {

    THRESH_3_TO_4 =
      cmd.substring(4).toInt();

    Serial.println("Updated T34");
  }

  // =================================================
  // LED SENSITIVITY
  // =================================================

  else if (cmd.startsWith("LEDMAX=")) {

    LED_MAX_LEVEL =
      cmd.substring(7).toInt();

    Serial.println("Updated LEDMAX");
  }

  // =================================================
  // NOISE FLOOR
  // =================================================

  else if (cmd.startsWith("NOISE=")) {

    NOISE_FLOOR =
      cmd.substring(6).toInt();

    Serial.println("Updated NOISE");
  }

  // =================================================
  // HYSTERESIS
  // =================================================

  else if (cmd.startsWith("HYS=")) {

    HYSTERESIS =
      cmd.substring(4).toInt();

    Serial.println("Updated HYS");
  }

  // =================================================
  // SMOOTHING
  // =================================================

  else if (cmd.startsWith("SMOOTH=")) {

    int val =
      cmd.substring(7).toInt();

    SMOOTHING_ALPHA =
      val / 100.0;

    Serial.println("Updated SMOOTH");
  }

  // =================================================
  // STABILITY
  // =================================================

  else if (cmd.startsWith("STABLE=")) {

    STABILITY_REQUIRED =
      cmd.substring(7).toInt();

    Serial.println("Updated STABLE");
  }

  // =================================================
  // STATUS
  // =================================================

  else if (cmd == "STATUS") {

    Serial.println();
    Serial.println("===== SETTINGS =====");

    Serial.print("T12: ");
    Serial.println(THRESH_1_TO_2);

    Serial.print("T23: ");
    Serial.println(THRESH_2_TO_3);

    Serial.print("T34: ");
    Serial.println(THRESH_3_TO_4);

    Serial.print("LEDMAX: ");
    Serial.println(LED_MAX_LEVEL);

    Serial.print("NOISE: ");
    Serial.println(NOISE_FLOOR);

    Serial.print("HYS: ");
    Serial.println(HYSTERESIS);

    Serial.print("SMOOTH: ");
    Serial.println(SMOOTHING_ALPHA);

    Serial.print("STABLE: ");
    Serial.println(STABILITY_REQUIRED);

    Serial.println("====================");
    delay(3000);
  }
}

// =====================================================
// SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  delay(2000);

  Serial.println();
  Serial.println("SYSTEM START");

  pinMode(DF_IO1, OUTPUT_OPEN_DRAIN);
  pinMode(DF_IO2, OUTPUT_OPEN_DRAIN);

  digitalWrite(DF_IO1, HIGH);
  digitalWrite(DF_IO2, HIGH);

  strip.begin();

  strip.clear();

  strip.show();

  // =================================================
  // I2S CONFIG
  // =================================================

  i2s_config_t i2s_config = {

    .mode =
      (i2s_mode_t)(
        I2S_MODE_MASTER |
        I2S_MODE_RX
      ),

    .sample_rate = 16000,

    .bits_per_sample =
      I2S_BITS_PER_SAMPLE_32BIT,

    .channel_format =
      I2S_CHANNEL_FMT_RIGHT_LEFT,

    .communication_format =
      I2S_COMM_FORMAT_I2S,

    .intr_alloc_flags =
      ESP_INTR_FLAG_LEVEL1,

    .dma_buf_count = 8,

    .dma_buf_len = 128,

    .use_apll = false,

    .tx_desc_auto_clear = false,

    .fixed_mclk = 0
  };

  i2s_pin_config_t pin_config = {

    .bck_io_num = I2S_SCK,

    .ws_io_num = I2S_WS,

    .data_out_num =
      I2S_PIN_NO_CHANGE,

    .data_in_num = I2S_SD
  };

  i2s_driver_install(
    I2S_PORT,
    &i2s_config,
    0,
    NULL
  );

  i2s_set_pin(
    I2S_PORT,
    &pin_config
  );

  i2s_zero_dma_buffer(I2S_PORT);

  Serial.println("READY");
}

// =====================================================
// LOOP
// =====================================================

void loop() {

  handleSerialCommands();

  readMicrophones();

  handleTrackSelection();

  updateLEDs();
}

// =====================================================
// READ MICROPHONES
// =====================================================

void readMicrophones() {

  size_t bytesRead = 0;

  i2s_read(
    I2S_PORT,
    &samples,
    sizeof(samples),
    &bytesRead,
    100
  );

  int samplesRead = bytesRead / 4;

  long leftTotal = 0;

  long rightTotal = 0;

  int stereoPairs = 0;

  for (int i = 0;
       i < samplesRead - 1;
       i += 2) {

    int32_t leftSample =
      samples[i];

    int32_t rightSample =
      samples[i + 1];

    leftSample >>= 14;
    rightSample >>= 14;

    if (abs(leftSample) < 15) {
      leftSample = 0;
    }

    if (abs(rightSample) < 15) {
      rightSample = 0;
    }

    leftTotal += abs(leftSample);

    rightTotal += abs(rightSample);

    stereoPairs++;
  }

  if (stereoPairs == 0) {
    return;
  }

  float leftRaw =
    leftTotal / stereoPairs;

  float rightRaw =
    rightTotal / stereoPairs;

  if (leftRaw < NOISE_FLOOR) {
    leftRaw = 0;
  }

  if (rightRaw < NOISE_FLOOR) {
    rightRaw = 0;
  }

  leftMicLevel =
    (leftMicLevel * SMOOTHING_ALPHA) +
    (leftRaw * (1.0 - SMOOTHING_ALPHA));

  rightMicLevel =
    (rightMicLevel * SMOOTHING_ALPHA) +
    (rightRaw * (1.0 - SMOOTHING_ALPHA));

  Serial.print("L:");
  Serial.print(leftMicLevel);

  Serial.print(" R:");
  Serial.print(rightMicLevel);

  Serial.print(" S:");
  Serial.println(smoothedLevel);

  Serial.print(" Track:");
  Serial.println(currentTrack);


}

// =====================================================
// TRACK SELECTION
// =====================================================

void handleTrackSelection() {

  if (
    millis() - lastTriggerTime
    < DEBOUNCE_TIME
  ) {

    return;
  }

  levelHistory[historyIndex] =
    leftMicLevel;

  historyIndex++;

  if (historyIndex >= SMOOTHING_SAMPLES) {
    historyIndex = 0;
  }

  long sum = 0;

  for (int i = 0;
       i < SMOOTHING_SAMPLES;
       i++) {

    sum += levelHistory[i];
  }

  smoothedLevel =
    sum / SMOOTHING_SAMPLES;

  int targetTrack =
    currentTrack;

  if (currentTrack == 1) {

    if (
      smoothedLevel >=
      THRESH_1_TO_2
    ) {

      targetTrack = 2;
    }
  }

  else if (currentTrack == 2) {

    if (
      smoothedLevel <
      THRESH_1_TO_2 - HYSTERESIS
    ) {

      targetTrack = 1;
    }

    else if (
      smoothedLevel >=
      THRESH_2_TO_3
    ) {

      targetTrack = 3;
    }
  }

  else if (currentTrack == 3) {

    if (
      smoothedLevel <
      THRESH_2_TO_3 - HYSTERESIS
    ) {

      targetTrack = 2;
    }

    else if (
      smoothedLevel >=
      THRESH_3_TO_4
    ) {

      targetTrack = 4;
    }
  }

  else if (currentTrack == 4) {

    if (
      smoothedLevel <
      THRESH_3_TO_4 - HYSTERESIS
    ) {

      targetTrack = 3;
    }
  }

  if (targetTrack != currentTrack) {

    trackStabilityCounter++;

    if (
      trackStabilityCounter >=
      STABILITY_REQUIRED
    ) {

      goToTrack(targetTrack);

      lastTriggerTime = millis();

      trackStabilityCounter = 0;
    }
  }

  else {

    trackStabilityCounter = 0;
  }
}

// =====================================================
// LED CONTROL
// =====================================================

void updateLEDs() {

  int ledsToLight = map(
    rightMicLevel,
    0,
    LED_MAX_LEVEL,
    0,
    NUM_PIXELS
  );

  ledsToLight =
    constrain(
      ledsToLight,
      0,
      NUM_PIXELS
    );

  strip.clear();

  for (int i = 0;
       i < ledsToLight;
       i++) {

    int red = 255;

    int green =
      map(
        i,
        0,
        NUM_PIXELS,
        0,
        220
      );

    int blue =
      random(
        0,
        rightMicLevel / 25
      );

    blue =
      constrain(
        blue,
        0,
        120
      );

    strip.setPixelColor(
      i,
      strip.Color(
        red,
        green,
        blue
      )
    );
  }

  if (rightMicLevel > LED_MAX_LEVEL * 1.5) {

    for (int i = 0;
         i < NUM_PIXELS;
         i++) {

      strip.setPixelColor(
        i,
        strip.Color(
          255,
          255,
          255
        )
      );
    }
  }

  strip.show();
}
