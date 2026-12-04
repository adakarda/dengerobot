// CDTP iki tekerlekli hasta destek robotu: robot ESP32 firmware'i.
// Cekirdek 1: 200 Hz denge dongusu (MPU6050 veri-hazir kesmesiyle tetiklenir).
// Cekirdek 0: ESP-NOW (eldiven), Wi-Fi WebSocket (telefon, 192.168.4.1:81), seri konsol.
// Tum karar mantigi common/cdtp_core/RobotLogic'tedir; PC simulasyonu ayni kodu test eder.
#include <Arduino.h>
#include <Preferences.h>

#include "hw.h"
#include "links.h"
#include "robot_logic.h"

using namespace cdtp;

// ---- Finalde true yapin: seri uzerinden ayar degisikligi kapanir (sartname: finalde parametre degismez) ----
static bool FREEZE = false;

static Mpu6050 imu;
static PcntCounter encL, encR, irL, irR;
static Motors motors;
static RobotLogic logic;
static Preferences prefs;

static SemaphoreHandle_t imuSem;
static portMUX_TYPE telemMux = portMUX_INITIALIZER_UNLOCKED;
static char telemJson[2][240];
static volatile int telemIdx = 0;
static volatile uint32_t loopMaxUs = 0, imuErrors = 0, overruns = 0, imuWakes = 0;
static volatile int pendingTask = -1, pendingGlove = -1;
static volatile float pendingOffset = NAN;
static RobotLogic::Calm pendingCalm;
static volatile bool calmFresh = false;
static volatile int pendingNn = -1;
static volatile int motorTestTicks = 0;  // mtest: once sol, sonra sag teker 1'er s ileri
static float vbatScale = 1.0f;
// Motor kilidi: yon ve eksen kontrolleri bitmeden denge motor surmez. "kur=1" ile acilir (NVS'te kalir).
static volatile bool motorOk = false;
static ImuSample lastImu{};
static volatile int32_t lastEncL = 0, lastEncR = 0;
// Titreme olcusu toplamlari (kontrol gorevi yazar, stat okur; kucuk yaris hatasi olcuyu bozmaz)
static struct { volatile uint32_t n, on, hTh, hOm, hV; volatile float om2, th, th2, du2; } jit = {};
static RobotLogic::Gate pendingGate;
static RobotLogic::Calm pendingMove;
static volatile bool moveFresh = false;
static volatile bool gateFresh = false;

static void IRAM_ATTR onImuInt() {
  BaseType_t woke = pdFALSE;
  xSemaphoreGiveFromISR(imuSem, &woke);
  if (woke) portYIELD_FROM_ISR();
}

static void controlTask(void*) {
  RobotInputs in;
  uint32_t tick = 0, seq = 0;
  float vbat = 12.0f, vchg = 0;  // pil olcumu yokken 12 V adaptor varsayilir
  int failStreak = 0, deadStreak = 0;
  const uint32_t t0 = micros();
  for (;;) {
    // veri-hazir kesmesi 5 ms'de bir gelir; 10 ms'de gelmezse yine de oku
    const bool late = xSemaphoreTake(imuSem, pdMS_TO_TICKS(10)) != pdTRUE;
    if (late) overruns = overruns + 1;
    const uint32_t ts = micros();

    if (imu.read(in.imu)) {
      failStreak = 0;
      // MPU uykuya dustuyse ivme tam 0 okunur ve kesme gelmez: 0,2 s surerse motorlari kes, cipi uyandir
      const bool zero = in.imu.acc[0] == 0 && in.imu.acc[1] == 0 && in.imu.acc[2] == 0;
      deadStreak = (zero || late) ? deadStreak + 1 : 0;
      if (deadStreak >= 20) {
        motors.set(false, 0, 0);
        imu.wake();
        imuWakes = imuWakes + 1;
        deadStreak = 0;
        continue;
      }
    } else {
      imuErrors = imuErrors + 1;
      if (++failStreak >= 3) {  // IMU yok: guvenli taraf
        motors.set(false, 0, 0);
        continue;
      }
    }
    in.t = (ts - t0) * 1e-6f;
    in.encL = encL.read();
    in.encR = encR.read();
    in.irL = irL.read();
    in.irR = irR.read();
    if (tick % 4 == 0) {  // ADC 50 Hz
      if (HAS_VBAT) vbat = readVolts(PIN_VBAT, DIVIDER_VBAT * vbatScale);  // yoksa 11,1 V varsayilir
      if (HAS_VCHG) vchg = readVolts(PIN_VCHG, DIVIDER_VCHG * vbatScale);
    }
    in.vbat = vbat;
    in.vcharge = vchg;
    in.motorPower = !HAS_MOTOR_SENSE || digitalRead(PIN_MOTOR_SENSE);
    in.gloveNew = gloverx::poll(in.glove);
    // Telefon komutu (gelistirme): eldiven son 1 s icinde konustuysa eldivenin onceligi var
    static uint32_t lastGloveMs = 0;
    static uint16_t appSeq = 0;
    if (in.gloveNew) {
      lastGloveMs = millis();
    } else if (ws::appCmdFresh && millis() - lastGloveMs > 1000) {
      GlovePacket p{};
      p.cmd = ws::appCmd;
      p.seq = appSeq++;
      in.glove = p;
      in.gloveNew = true;
    }
    ws::appCmdFresh = false;

    if (pendingTask >= 0) { logic.setTask((Task)pendingTask); pendingTask = -1; }
    if (pendingGlove >= 0) { logic.setGloveMode((GloveMode)pendingGlove); pendingGlove = -1; }
    if (calmFresh) { logic.setCalm(pendingCalm); calmFresh = false; }
    if (gateFresh) { logic.setGate(pendingGate); gateFresh = false; }
    if (moveFresh) { logic.setMove(pendingMove); moveFresh = false; }
    if (pendingNn >= 0) { logic.setNn(pendingNn == 1); pendingNn = -1; }
    if (!isnan(pendingOffset)) { logic.setPitchOffset(pendingOffset); pendingOffset = NAN; }

    lastImu = in.imu;
    lastEncL = in.encL;
    lastEncR = in.encR;
    RobotOutputs out = logic.step(in);
    if (!motorOk) out.motorEnable = false;
    if (motorTestTicks > 0) {
      // yalniz BEKLE modunda ve tekerler havadayken; %15 ileri, ters takilma bayraklari uygulanmis
      if (logic.mode() == Mode::STANDBY || !motorOk) {  // kilitliyken denge motor surmez, test her modda
        const float d = 0.15f;
        const bool left = motorTestTicks > 200;
        out.motorEnable = true;
        out.dutyL = left ? (cfg::MOTOR_LEFT_INVERT ? -d : d) : 0;
        out.dutyR = left ? 0 : (cfg::MOTOR_RIGHT_INVERT ? -d : d);
      }
      motorTestTicks = motorTestTicks - 1;
    }
    motors.set(out.motorEnable, out.dutyL, out.dutyR);

    // Titreme olcusu (yalniz dengede): stat okur ve sifirlar
    if (logic.mode() == Mode::BALANCE && out.motorEnable) {
      const float u = logic.uLast(), om = logic.pitchRateRad() * 57.2958f, th = logic.thetaDeg();
      static float uPrev = 0;
      jit.n++;
      if (logic.calmOn()) jit.on++;
      { const uint8_t g = logic.gateHit(); if (g & 1) jit.hTh++; if (g & 2) jit.hOm++; if (g & 4) jit.hV++; }
      jit.om2 += om * om;
      jit.th += th;
      jit.th2 += th * th;
      jit.du2 += (u - uPrev) * (u - uPrev);
      uPrev = u;
    }

    // 5 Hz telemetri (sartname en az 1 Hz): JSON'u burada uret, radyo gorevi kopyalar
    if (++tick % 40 == 0) {
      int w = telemIdx ^ 1;
      logic.telemetryJsonWs(telemJson[w], sizeof(telemJson[w]), seq++);
      portENTER_CRITICAL(&telemMux);
      telemIdx = w;
      portEXIT_CRITICAL(&telemMux);
    }
    digitalWrite(PIN_LED, logic.mode() == Mode::BALANCE || logic.mode() == Mode::DOCK ? HIGH : ((tick / 50) & 1));
    uint32_t dt = micros() - ts;
    if (dt > loopMaxUs) loopMaxUs = dt;
  }
}

// Seri ve BLE icin ortak metin komutlari
static void handleCommand(const char* c, Print& out) {
  if (!strncmp(c, "task=", 5)) {
    int t = atoi(c + 5);
    if (t >= 0 && t <= 3) {
      pendingTask = t;
      prefs.putUChar("task", t);
      out.printf("ok gorev=%s\n", taskName((Task)t));
    }
    return;
  }
  if (!strcmp(c, "mtest")) {
    motorTestTicks = 400;
    out.println("motor testi: sol 1 s, sag 1 s ileri (tekerler havada olsun)");
    return;
  }
  if (!strcmp(c, "stat")) {
    out.printf("dongu max %lu us, IMU hata %lu (uyandirma %lu), gecikme %lu, eldiven paket %lu (kayip %lu, bozuk %lu), MPU=0x%02X\n",
               (unsigned long)loopMaxUs, (unsigned long)imuErrors, (unsigned long)imuWakes, (unsigned long)overruns,
               (unsigned long)gloverx::count, (unsigned long)gloverx::lost, (unsigned long)gloverx::bad, imu.whoAmI);
    loopMaxUs = 0;
    if (jit.n > 0) {
      const float n = jit.n, m = jit.th / n;
      out.printf("titreme %.1f s: egim ort %.2f std %.2f deg, egim hizi RMS %.1f deg/s, gerilim adimi RMS %.3f V\n",
                 n * cfg::DT, m, sqrtf(fmaxf(0, jit.th2 / n - m * m)), sqrtf(jit.om2 / n), sqrtf(jit.du2 / n));
    }
    const auto k = logic.calm();
    out.printf("sakin=%.2f,%.0f,%.2f\n", k.db, k.uLpfHz, k.kom);
    out.printf("sakin devrede %%%.0f, esik asimi: egim %%%.0f, egim hizi %%%.0f, hiz %%%.0f (kapi=%.1f,%.0f,%.2f)\n",
               100.0f * jit.on / fmaxf(1, jit.n), 100.0f * jit.hTh / fmaxf(1, jit.n), 100.0f * jit.hOm / fmaxf(1, jit.n),
               100.0f * jit.hV / fmaxf(1, jit.n), logic.gate().deg, logic.gate().dps, logic.gate().mps);
    jit.n = jit.on = jit.hTh = jit.hOm = jit.hV = 0; jit.om2 = jit.th = jit.th2 = jit.du2 = 0;
    return;
  }
  if (!strncmp(c, "git=", 4)) {  // USB panelinden hareket; yanit yazilmaz (100 ms'de bir gelir)
    const char* k = "FBLRS";
    const char* p = c[4] ? strchr(k, c[4]) : nullptr;
    if (p) {
      ws::appCmd = (uint8_t)(p - k + 1);  // Cmd::FWD..STOP
      ws::appCmdFresh = true;
    }
    return;
  }
  if (!strcmp(c, "pin")) {  // enkoder pin seviyeleri (sayac disinda, dogrudan)
    out.printf("pin solA%d solB%d sagA%d sagB%d\n", digitalRead(PIN_ENC_L_A), digitalRead(PIN_ENC_L_B),
               digitalRead(PIN_ENC_R_A), digitalRead(PIN_ENC_R_B));
    return;
  }
  if (!strcmp(c, "ham")) {
    out.printf("acc %.2f %.2f %.2f | gyro %.2f %.2f %.2f | enc %ld %ld | egim %.1f | motor %s\n", lastImu.acc[0],
               lastImu.acc[1], lastImu.acc[2], lastImu.gyro[0], lastImu.gyro[1], lastImu.gyro[2], (long)lastEncL,
               (long)lastEncR, logic.thetaDeg(), motorOk ? "ACIK" : "KILITLI");
    return;
  }
  if (FREEZE) {
    out.println("FREEZE: ayar degisikligi kapali");
    return;
  }
  if (!strncmp(c, "kur=", 4)) {
    const bool ac = !strcmp(c + 4, "1");
    prefs.putBool("kur", ac);
    if (!ac) motorOk = false;  // kilitleme hemen; acma yeniden baslatinca (motorlar aniden donmesin)
    out.println(ac ? "ok kilit acilacak: EN tusuna basip yeniden baslatin" : "ok motorlar KILITLI");
  } else if (!strncmp(c, "glove=", 6)) {
    int m = !strcmp(c + 6, "cont") ? 1 : 0;
    pendingGlove = m;
    prefs.putUChar("glove", m);
    out.printf("ok eldiven modu=%s\n", m ? "surekli" : "adim");
  } else if (!strncmp(c, "nn=", 3)) {
    // Sinir agi katmani (nn_adapt.h, deneysel). Kalici degil: yeniden baslatinca kapanir.
    pendingNn = !strcmp(c + 3, "1") ? 1 : 0;
    out.printf("ok sinir agi=%s\n", pendingNn ? "ACIK" : "kapali");
  } else if (!strncmp(c, "hareket=", 8)) {
    // hareket=OLU,LPF,KOM: duz ileri-geri ve itme toparlanmasindaki ayar (donus ve yanasma hep tam kazanc)
    RobotLogic::Calm k = logic.move();
    float a = k.db, b = k.uLpfHz, d = k.kom;
    if (sscanf(c + 8, "%f,%f,%f", &a, &b, &d) >= 1 && a >= 0 && a <= 1.5f && (b == 0 || (b >= 10 && b <= 60)) &&
        d >= 0.5f && d <= 1.5f) {
      k.db = a; k.uLpfHz = b; k.kom = d;
      pendingMove = k;
      moveFresh = true;
      prefs.putBytes("hareket", &k, sizeof k);
      out.printf("ok hareket=%.2f,%.0f,%.2f\n", a, b, d);
    } else {
      out.println("hata: hareket=OLU(0..1.5),LPF(0|10..60),KOM(0.5..1.5)");
    }
  } else if (!strncmp(c, "kapi=", 5)) {
    // kapi=DEG,DPS,MPS: sakin ayardan cikis esikleri (egim hatasi deg, suzulmus egim hizi deg/s, hiz hatasi m/s)
    RobotLogic::Gate g = logic.gate();
    float a = g.deg, b = g.dps, d = g.mps;
    if (sscanf(c + 5, "%f,%f,%f", &a, &b, &d) >= 1 && a >= 0.5f && a <= 10 && b >= 5 && b <= 200 && d >= 0.02f && d <= 1) {
      g.deg = a; g.dps = b; g.mps = d;
      pendingGate = g;
      gateFresh = true;
      prefs.putBytes("kapi", &g, sizeof g);
      out.printf("ok kapi=%.1f,%.0f,%.2f\n", a, b, d);
    } else {
      out.println("hata: kapi=DEG(0.5..10),DPS(5..200),MPS(0.02..1)");
    }
  } else if (!strncmp(c, "sakin=", 6)) {
    // sakin=OLU,LPF,KOM: olu bolge carpani 0..1.5, cikis alcak geciren Hz (0 kapali, 10..60), egim hizi kazanci 0.5..1.5
    RobotLogic::Calm k = logic.calm();
    float a = k.db, b = k.uLpfHz, d = k.kom;
    if (sscanf(c + 6, "%f,%f,%f", &a, &b, &d) >= 1 && a >= 0 && a <= 1.5f && (b == 0 || (b >= 10 && b <= 60)) &&
        d >= 0.5f && d <= 1.5f) {
      k.db = a; k.uLpfHz = b; k.kom = d;
      pendingCalm = k;
      calmFresh = true;
      prefs.putBytes("sakin", &k, sizeof k);
      out.printf("ok sakin=%.2f,%.0f,%.2f\n", a, b, d);
    } else {
      out.println("hata: sakin=OLU(0..1.5),LPF(0|10..60),KOM(0.5..1.5)");
    }
  } else if (!strcmp(c, "cal")) {
    // Robotu elle denge noktasinda (en az caba ile durdugu acida) tutun, sonra "cal" yazin.
    float raw = logic.thetaDeg() + prefs.getFloat("ofs", 0);
    pendingOffset = raw * DEG;
    prefs.putFloat("ofs", raw);
    out.printf("ok egim ofseti=%.2f deg\n", raw);
  } else if (!strncmp(c, "vscale=", 7)) {
    vbatScale = atof(c + 7);
    prefs.putFloat("vscale", vbatScale);
    out.printf("ok pil olcek=%.4f\n", vbatScale);
  } else {
    out.println("komutlar: git=F|B|L|R|S | stat | ham | kur=0|1 | mtest | task=0..3 | glove=step|cont | cal | vscale=1.000 | sakin=OLU,LPF,KOM | kapi=DEG,DPS,MPS | hareket=OLU,LPF,KOM | nn=0|1");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  if (HAS_MOTOR_SENSE) pinMode(PIN_MOTOR_SENSE, INPUT);
  motors.begin();  // once motorlari kapali konuma al
  analogSetPinAttenuation(PIN_VBAT, ADC_11db);
  analogSetPinAttenuation(PIN_VCHG, ADC_11db);

  prefs.begin("cdtp", false);
  logic.setTask((Task)prefs.getUChar("task", (uint8_t)Task::INTEGRATED));
  logic.setGloveMode((GloveMode)prefs.getUChar("glove", 0));
  {
    RobotLogic::Calm k;
    if (prefs.getBytes("sakin", &k, sizeof k) == sizeof k) logic.setCalm(k);
    RobotLogic::Gate g;
    if (prefs.getBytes("kapi", &g, sizeof g) == sizeof g) logic.setGate(g);
    RobotLogic::Calm mv;
    if (prefs.getBytes("hareket", &mv, sizeof mv) == sizeof mv) logic.setMove(mv);
  }
  {
    // MPU montaji (2026-12-03 egme testiyle olculdu): yukari = -Z, ileri = -X, one egilme = +gyro Y, sola donus = -gyro Z
    AxisMap m;
    m.fwdIdx = 0;   m.fwdSign = -1;
    m.upIdx = 2;    m.upSign = -1;
    m.pitchIdx = 1; m.pitchSign = 1;
    m.yawIdx = 2;   m.yawSign = -1;
    logic.setAxisMap(m);
  }
  logic.setPitchOffset(prefs.getFloat("ofs", cfg::PITCH_OFFSET_DEG_DEFAULT) * DEG);
  vbatScale = prefs.getFloat("vscale", 1.0f);
  motorOk = prefs.getBool("kur", false);

  if (!imu.begin()) {
    Serial.println("HATA: MPU6050 bulunamadi (SDA=21, SCL=22, AD0=GND?)");
    for (;;) { digitalWrite(PIN_LED, !digitalRead(PIN_LED)); delay(100); }
  }
  Serial.println("Jiroskop kalibrasyonu: robotu kipirdatmayin...");
  while (!imu.calibrateGyro()) Serial.println("  hareket algilandi, tekrar");
  Serial.printf("  bias: %.4f %.4f %.4f rad/s\n", imu.bias[0], imu.bias[1], imu.bias[2]);

  encL.beginQuadrature(PCNT_UNIT_0, PIN_ENC_L_A, PIN_ENC_L_B, 100);
  encR.beginQuadrature(PCNT_UNIT_1, PIN_ENC_R_A, PIN_ENC_R_B, 100);
  irL.beginFallingEdges(PCNT_UNIT_2, PIN_IR_L, 1023);
  irR.beginFallingEdges(PCNT_UNIT_3, PIN_IR_R, 1023);

  if (!gloverx::begin()) Serial.println("HATA: ESP-NOW baslatilamadi");
  Serial.printf("Robot MAC (eldiven firmware'ine yazin): %s, kanal %d\n", WiFi.macAddress().c_str(), ESPNOW_CHANNEL);
  ws::begin();

  snprintf(telemJson[0], sizeof telemJson[0], "{}");
  imuSem = xSemaphoreCreateBinary();
  pinMode(PIN_IMU_INT, INPUT);
  attachInterrupt(PIN_IMU_INT, onImuInt, RISING);
  xTaskCreatePinnedToCore(controlTask, "ctl", 6144, nullptr, configMAX_PRIORITIES - 1, nullptr, 1);
  Serial.println("Hazir. Robotu elle dik tutun: 0,5 s sonra dengeye girer.");
}

void loop() {
  static uint32_t lastTel = 0;
  static char line[64];
  static int n = 0;
  ws::loop();
  if (ws::setLine[0]) {
    handleCommand(ws::setLine, Serial);
    ws::setLine[0] = 0;
  }
  // 5 Hz: WebSocket yayini, 1 Hz: seri kopya
  if (millis() - lastTel >= 200) {
    lastTel = millis();
    static int n5 = 0;
    char buf[240];
    portENTER_CRITICAL(&telemMux);
    memcpy(buf, telemJson[telemIdx], sizeof buf);
    portEXIT_CRITICAL(&telemMux);
    ws::publish(buf);
    if (++n5 % 5 == 0) Serial.println(buf);
  }
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (n) { line[n] = 0; handleCommand(line, Serial); n = 0; }
    } else if (n < (int)sizeof(line) - 1) {
      line[n++] = ch;
    }
  }
  delay(5);
}
