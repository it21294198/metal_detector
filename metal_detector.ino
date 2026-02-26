#include <driver/rmt.h>

#define pulsepin 10
#define probepin 8
#define LEDpin   13
#define soundpin 12
#define resetpin 4

#define sensitivity 5000

long ref = 0;
long phase = 0;
long phasemax = 0;
int absdiff = 0;

// =============================
// PWM Setup using LEDC
// =============================
void setupPWM(int freq, int duty) {
  // attach pin to LEDC channel
  ledcAttach(pulsepin, freq, 8);   // 8-bit resolution
  // set duty (0–255 for 8 bit)
  ledcWrite(pulsepin, duty);

  // Your metal detector depends on precise pulse timing.
  // ledcAttach(pulsepin, 100000, 10);   // 100kHz, 10-bit resolution
  // ledcWrite(pulsepin, 512);           // 50% duty
}

// =============================
// RMT Setup for pulse capture
// =============================
void setupRMT() {
  rmt_config_t rmt_rx;
  rmt_rx.channel = RMT_CHANNEL_0;
  rmt_rx.gpio_num = (gpio_num_t)probepin;
  rmt_rx.clk_div = 80; // 1 tick = 1us (80MHz/80)
  rmt_rx.mem_block_num = 1;
  rmt_rx.rmt_mode = RMT_MODE_RX;
  rmt_rx.rx_config.filter_en = true;
  rmt_rx.rx_config.filter_ticks_thresh = 10;
  rmt_rx.rx_config.idle_threshold = 1000;

  rmt_config(&rmt_rx);
  rmt_driver_install(rmt_rx.channel, 1000, 0);
}

// =============================
// Measure decay time using RMT
// =============================
long measurePulse() {
  RingbufHandle_t rb = NULL;
  rmt_get_ringbuf_handle(RMT_CHANNEL_0, &rb);
  rmt_rx_start(RMT_CHANNEL_0, true);

  size_t rx_size = 0;
  rmt_item32_t* item = (rmt_item32_t*) xRingbufferReceive(rb, &rx_size, 100 / portTICK_PERIOD_MS);

  long duration = 0;

  if (item) {
    duration = item[0].duration0; // pulse width in microseconds
    vRingbufferReturnItem(rb, (void*) item);
  }

  rmt_rx_stop(RMT_CHANNEL_0);
  return duration;
}

// =============================
void setup() {
  Serial.begin(115200);

  pinMode(LEDpin, OUTPUT);
  pinMode(soundpin, OUTPUT);
  pinMode(resetpin, INPUT_PULLUP);

  setupPWM(50000, 128);   // 50kHz pulse
  setupRMT();

  delay(1000);

  // Initial reference
  ref = measurePulse();
  phasemax = 100000; // tuning parameter
}

// =============================
void loop() {

  long val = measurePulse();

  if (digitalRead(resetpin) == LOW) {
    ref = val;
  }

  int diff = val - ref;
  absdiff = abs(diff);

  int threshold = ref / sensitivity;

  if (absdiff < threshold) {
    phase = 0;
    if (diff > 0) ref++;
    if (diff < 0) ref--;
  } else {
    phase += absdiff;
  }

  if (phase > phasemax) {
    phase = 0;
    digitalWrite(LEDpin, HIGH);
    digitalWrite(soundpin, !digitalRead(soundpin));
    delay(20);
    digitalWrite(LEDpin, LOW);
  }

  Serial.print("Value: ");
  Serial.print(val);
  Serial.print(" Ref: ");
  Serial.print(ref);
  Serial.print(" Diff: ");
  Serial.println(diff);

  delay(5);
}