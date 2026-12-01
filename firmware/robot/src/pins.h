// Robot ESP32 pin haritasi. Sitedeki (cdtp-robot.netlify.app > Sema > Robot pinleri) ile aynidir.
#pragma once

// IMU (MPU6050, I2C 400 kHz, adres 0x68: AD0 -> GND)
constexpr int PIN_SDA = 21;
constexpr int PIN_SCL = 22;
constexpr int PIN_IMU_INT = 19;

// TB6612FNG. Yon: IN1/IN2, hiz: PWMx. STBY dusukken motorlar serbest.
// Kablolama: "Balance Robot Wiring" v1.1 (01.12.2026), 30 pin ESP32.
constexpr int PIN_L_RPWM = 27;  // AIN1 (sol motor ileri)
constexpr int PIN_L_LPWM = 14;  // AIN2 (sol motor geri)
constexpr int PIN_R_RPWM = 16;  // BIN1 (sag motor ileri; WROVER kartta 16/17 PSRAM'e gider: WROOM kullanin)
constexpr int PIN_R_LPWM = 17;  // BIN2 (sag motor geri)
constexpr int PIN_L_PWM = 18;   // PWMA
constexpr int PIN_R_PWM = 23;   // PWMB
constexpr int PIN_MOTOR_EN = 4;  // STBY

// Enkoderler (Hall, 3,3 V ile beslenir)
constexpr int PIN_ENC_L_A = 32;
constexpr int PIN_ENC_L_B = 33;
constexpr int PIN_ENC_R_A = 25;
constexpr int PIN_ENC_R_B = 26;

// IR gozleri (VS1838B; TSOP1838 4,5 V ister, 3,3 V'ta calismaz). Yalniz-giris pinleri.
// ESP32 hatasi (errata 3.11): ADC/Wi-Fi acikken GPIO36/39'da ~80 ns'lik dusuk darbeler olur.
// Kesme yerine PCNT + 12,8 us cam filtresi kullanildigi icin bu darbeler sayilmaz.
constexpr int PIN_IR_L = 36;
constexpr int PIN_IR_R = 39;

// Olcumler (ADC1; Wi-Fi acikken calisir). Bolucu takilmadan HAS_* false kalmali: bos pin rastgele okur.
// Pil: GPIO34, 100k / 22k (12,6 V -> 2,27 V). Sarj algilama: GPIO35, 100k / 27k (12,6 V -> 2,68 V).
constexpr bool HAS_VBAT = false;
constexpr bool HAS_VCHG = false;
constexpr int PIN_VBAT = 34;
constexpr int PIN_VCHG = 35;
constexpr float DIVIDER_VBAT = (100.0f + 22.0f) / 22.0f;
constexpr float DIVIDER_VCHG = (100.0f + 27.0f) / 27.0f;

// Acil stop sonrasi motor hatti: 100k/33k bolucu -> GPIO13 (12,6 V -> 3,1 V). Takili degilse false yapin.
constexpr bool HAS_MOTOR_SENSE = false;
constexpr int PIN_MOTOR_SENSE = 13;

constexpr int PIN_LED = 2;  // kart uzerindeki mavi LED (yalniz durum gosterir; sarj gostergesi DEGIL)
