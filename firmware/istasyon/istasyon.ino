// Sarj istasyonu IR isareti: Arduino Uno.
// Robotun bekledigi cerceve (common/cdtp_core/src/ir_frame.h, sim/harness.h ile ayni):
//   78 ms'de bir cerceve: 45 ms boyunca 44 patlama (her biri ~0,5 ms 38 kHz + ~0,5 ms sessiz), sonra 33 ms sessiz.
// Robot her gozde cerceve basina dusen kenar sayar. Iki gozun sayim farki yonu verir, sayim yoksa robot doner ve arar.
//
// Iki baglanti da ayni anda calisir (docs/ISTASYON_IR.md):
//   A) IR-08H / KY-032 modulu (uzerinde NE555 ile 38 kHz uretir):
//        modul +  -> Uno 5V,  modul GND -> Uno GND,  modul EN -> Uno D4.  EN jumper'ini CIKARIN.
//        D4 HIGH = modul isik yollar, LOW = susar. OUT pini kullanilmaz.
//   B) Ayri IR LED: D3 -> 1 kOhm -> NPN baz; LED'ler 5V -> 68 Ohm -> LED -> kollektor (38 kHz'i Uno uretir).
// D13 (karttaki L LED'i) her cercevede bir kez yanar: kart calisiyor mu diye bakmak icin.
// IR isigini gozle goremezsin; telefonun on kamerasindan bakinca mor yanip soner.

const uint8_t PIN_IR = 3;            // B) OC2B: Timer2 donanim PWM cikisi
const uint8_t PIN_EN = 4;            // A) IR-08H EN
const uint8_t PIN_DURUM = 13;
const uint8_t PATLAMA_SAYISI = 44;
const uint16_t PATLAMA_US = 506;     // 38 kHz acik (~19 periyot)
const uint16_t ARA_US = 506;         // sessiz; VS1838B patlamalar arasi en az ~14 periyot ister
const uint32_t CERCEVE_US = 78000;

static void isikAc() {
  TCCR2A |= _BV(COM2B1);
  digitalWrite(PIN_EN, HIGH);
}
static void isikKapa() {
  TCCR2A &= ~_BV(COM2B1);
  digitalWrite(PIN_IR, LOW);
  digitalWrite(PIN_EN, LOW);
}

void setup() {
  pinMode(PIN_IR, OUTPUT);
  pinMode(PIN_EN, OUTPUT);
  pinMode(PIN_DURUM, OUTPUT);
  // Timer2, faz dogru PWM (mod 5, TOP = OCR2A), on bolucu 1: f = 16 MHz / (2 * 210) = 38,1 kHz
  TCCR2A = _BV(WGM20);
  TCCR2B = _BV(WGM22) | _BV(CS20);
  OCR2A = 210;
  OCR2B = 70;  // %33 doluluk: LED daha az isinir, alici icin yeterli
  isikKapa();
}

void loop() {
  const uint32_t t0 = micros();
  digitalWrite(PIN_DURUM, HIGH);
  for (uint8_t i = 0; i < PATLAMA_SAYISI; ++i) {
    isikAc();
    delayMicroseconds(PATLAMA_US);
    isikKapa();
    delayMicroseconds(ARA_US);
  }
  digitalWrite(PIN_DURUM, LOW);
  while (micros() - t0 < CERCEVE_US) {
  }
}
