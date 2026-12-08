// Test du module PCM5102A : envoie un "la" (440 Hz) en continu,
// sans WiFi ni bibliothèque audio. Mêmes broches que la radio.
// Core ESP32 2.0.x (ancien pilote I2S).
//
// Moniteur série 115200 : "install: 0  pins: 0" = I2S OK.
// Pas de son malgré ça -> le problème est après l'ESP32
// (SCK non reliée à GND, XSMT à L, câblage, module HS) : voir docs/MONTAGE.md

#include <driver/i2s.h>
#include <math.h>

#define I2S_DOUT 25
#define I2S_BCLK 27
#define I2S_LRC  26
#define FREQ_ECH 44100

void setup() {
  Serial.begin(115200);
  delay(2000);

  i2s_config_t cfg = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = FREQ_ECH,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = 0,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = false,
    .tx_desc_auto_clear = true,
    .fixed_mclk = 0
  };

  i2s_pin_config_t broches = {
    .mck_io_num = I2S_PIN_NO_CHANGE,
    .bck_io_num = I2S_BCLK,
    .ws_io_num = I2S_LRC,
    .data_out_num = I2S_DOUT,
    .data_in_num = I2S_PIN_NO_CHANGE
  };

  esp_err_t e1 = i2s_driver_install(I2S_NUM_0, &cfg, 0, NULL);
  esp_err_t e2 = i2s_set_pin(I2S_NUM_0, &broches);
  Serial.printf("install: %d  pins: %d  (0 = OK)\n", e1, e2);
}

void loop() {
  static float phase = 0;
  int16_t buf[128];               // 64 échantillons stéréo
  for (int i = 0; i < 64; i++) {
    int16_t s = (int16_t)(8000 * sinf(phase));
    phase += 2 * PI * 440.0f / FREQ_ECH;
    if (phase > 2 * PI) phase -= 2 * PI;
    buf[2 * i] = s;               // gauche
    buf[2 * i + 1] = s;           // droite
  }
  size_t ecrit;
  i2s_write(I2S_NUM_0, buf, sizeof(buf), &ecrit, portMAX_DELAY);
}
