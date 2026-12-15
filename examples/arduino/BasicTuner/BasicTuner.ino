/*
 * BasicTuner - minimal TunerBase example for Arduino.
 *
 * Not tested on hardware yet. It generates a test tone in software, so it runs
 * on any supported board without a microphone. To tune a real instrument,
 * replace readAudio() with your microphone code (I2S on ESP32, PDM on the
 * Nano 33 BLE Sense) and use the rate the microphone delivers.
 *
 * Boards: 32-bit with an FPU and about 80 KB of free RAM (ESP32, ESP32-S3,
 * Nano 33 BLE, Portenta H7, Giga R1). Not AVR boards (Uno, Nano, Mega).
 */
#include <tunerbase.h>

const float SAMPLE_RATE = 22050.0f;
const int BLOCK = 256;

tb_t *tuner = nullptr;
uint32_t lastSequence = 0;

// Test tone: an A2 (110 Hz) string, 6 cents flat. Replace with a microphone.
int readAudio(int16_t *block, int count) {
  static float phase = 0.0f;
  const float hz = 110.0f * 0.99654f;
  for (int i = 0; i < count; ++i) {
    float s = 0.5f * sinf(phase) + 0.25f * sinf(2.0f * phase) + 0.12f * sinf(3.0f * phase);
    block[i] = (int16_t)(s * 20000.0f);
    phase += 6.2831853f * hz / SAMPLE_RATE;
    if (phase > 6.2831853f) phase -= 6.2831853f;
  }
  return count;
}

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  tb_config cfg = tb_default_config(SAMPLE_RATE);
  cfg.min_hz = 60.0f;  // guitar range: fewer candidates, less memory and CPU
  cfg.max_hz = 1400.0f;

  Serial.print("TunerBase ");
  Serial.print(tb_version());
  Serial.print(", memory needed: ");
  Serial.println((unsigned long)tb_required_memory(&cfg));

  tb_status status;
  tuner = tb_create(&cfg, NULL, 0, &status);
  if (!tuner) {
    Serial.print("tb_create failed: ");
    Serial.println(tb_status_string(status));
    while (true) {}
  }

  const float guitar[6] = {82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f};
  tb_set_tuning(tuner, guitar, 6);
}

void loop() {
  int16_t block[BLOCK];
  int n = readAudio(block, BLOCK);
  tb_process_i16(tuner, block, n);

  tb_result r;
  tb_get_result(tuner, &r);
  if (r.sequence == lastSequence) return;  // no new analysis yet
  lastSequence = r.sequence;

  if (!r.note_on) {
    Serial.println("--");
    return;
  }
  Serial.print("string ");
  Serial.print(r.string_index + 1);
  Serial.print("  ");
  Serial.print(r.note_name);
  Serial.print(r.octave);
  Serial.print("  ");
  Serial.print(r.cents, 1);
  Serial.println(r.in_tune ? " cents  IN TUNE" : " cents");
}
