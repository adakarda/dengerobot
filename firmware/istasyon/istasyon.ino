// Sarj istasyonu IR isareti: Arduino Uno.
// Robotun bekledigi cerceve (common/cdtp_core/src/ir_frame.h, sim/harness.h ile ayni):
//   78 ms'de bir cerceve: 45 ms boyunca 44 patlama (her biri ~0,5 ms 38 kHz + ~0,5 ms sessiz), sonra 33 ms sessiz.
// Robot her gozde cerceve basina dusen kenar sayar. Iki gozun sayim farki yonu verir, sayim yoksa robot doner ve arar.
//
// Baglanti (docs/ISTASYON_IR.md):
//   D3 -> 1 kOhm -> NPN (BC337 / 2N2222) baz. Emetor -> GND.
//   Her IR LED icin: 5V -> 68 Ohm -> LED anot, LED katot -> NPN kollektor. Iki LED, +-20 derece disa bakar.
// D13 (karttaki LED) her cercevede bir kez yanar: kart calisiyor mu diye bakmak icin.
// IR LED'i gozle goremezsin; telefon on kamerasindan bakinca mor yanip soner.

const uint8_t PIN_IR = 3;            // OC2B: Timer2 donanim PWM cikisi
const uint8_t PIN_DURUM = 13;
const uint8_t PATLAMA_SAYISI = 44;
const uint16_t PATLAMA_US = 506;     // 38 kHz acik (~19 periyot)
const uint16_t ARA_US = 506;         // sessiz; VS1838B patlamalar arasi en az ~14 periyot ister
const uint32_t CERCEVE_US = 78000;

static void tasiyiciAc() { TCCR2A |= _BV(COM2B1); }
static void tasiyiciKapa() { TCCR2A &= ~_BV(COM2B1); digitalWrite(PIN_IR, LOW); }

void setup() {
  pinMode(PIN_IR, OUTPUT);
  digitalWrite(PIN_IR, LOW);
  pinMode(PIN_DURUM, OUTPUT);
  // Timer2, faz dogru PWM (mod 5, TOP = OCR2A), on bolucu 1: f = 16 MHz / (2 * 210) = 38,1 kHz
  TCCR2A = _BV(WGM20);
  TCCR2B = _BV(WGM22) | _BV(CS20);
  OCR2A = 210;
  OCR2B = 70;  // %33 doluluk: LED daha az isinir, alici icin yeterli
  tasiyiciKapa();
}

void loop() {
  const uint32_t t0 = micros();
  digitalWrite(PIN_DURUM, HIGH);
  for (uint8_t i = 0; i < PATLAMA_SAYISI; ++i) {
    tasiyiciAc();
    delayMicroseconds(PATLAMA_US);
    tasiyiciKapa();
    delayMicroseconds(ARA_US);
  }
  digitalWrite(PIN_DURUM, LOW);
  while (micros() - t0 < CERCEVE_US) {
  }
}
