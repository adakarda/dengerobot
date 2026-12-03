<div align="center">

# 🤖 Denge Robotu

**İki tekerlekli, kendini dengeleyen hasta destek robotu**
LQR denge · eldiven ve telefonla sürüş · IR ile şarj istasyonuna kendi kendine yanaşma

YTÜ Elektrik-Elektronik Fakültesi · ÇDTP 2026-27 Güz

![ESP32](https://img.shields.io/badge/ESP32-WROOM--32D-E7352C?logo=espressif&logoColor=white)
![PlatformIO](https://img.shields.io/badge/PlatformIO-Arduino-F5822A?logo=platformio&logoColor=white)
![C++](https://img.shields.io/badge/C%2B%2B-14-00599C?logo=cplusplus&logoColor=white)
![Python](https://img.shields.io/badge/Python-3-3776AB?logo=python&logoColor=white)
![Sim](https://img.shields.io/badge/sim%20kabul%20testi-21%2F21-2a9d8f)
![KiCad](https://img.shields.io/badge/KiCad-10-314CB0?logo=kicad&logoColor=white)

<img src="docs/img/cad_montaj.png" alt="Robotun 3B montajı: önden, yandan" width="860">

</div>

---

## Ne yapıyor?

| | |
|---|---|
| ⚖️ **Denge** | 200 Hz LQR. ±10°'den bırakılınca 1,5 s içinde toparlanır, ±12° içinde elden bırakılınca kendiliğinden dengeye girer. |
| 🧘 **Sakin duruş** | Yerinde dururken titremeyi bastıran ayrı bir ayar. Robot itilince hemen tam kazanca geçer, sakinleşince 1 s'de geri döner. |
| 🧤 **Eldiven** | ESP32-C3 eldiven, el hareketini 5 komuta çevirir (ileri, geri, sol, sağ, dur) ve ESP-NOW ile yollar. Adım kipi: 0,5 m ya da 90°. |
| 📱 **Telefon** | Robot kendi Wi-Fi ağını açar (`CDTP-ROBOT`). Tarayıcıdan `http://192.168.4.1` → hazır kontrol paneli. WebSocket ile canlı telemetri. |
| 🔌 **Yanaşma** | İki IR göz istasyonu bulur, hizalanır, V-yuvaya girer. Temas olunca motorları keser, şarjı başlatır. |
| 🛡️ **Güvenlik** | Bağlantı 0,3 s susarsa robot durur. Düşünce motorlar kesilir. Motor kilidi ve kalibrasyon yalnız USB'den açılır. |

## Gerçek robotta sonuç

Titreme, dişli boşluğu yüzünden robotta simülasyondan çok daha büyüktü. Dişli boşluğunu simülasyona ekledim, ayarları önce orada taradım, sonra robotta `stat` komutuyla ölçerek seçtim:

<p align="center"><img src="docs/img/titreme_robot.png" alt="Robotta eğim hızı RMS: 56,2'den 4,8 deg/s'ye" width="720"></p>

Ayar biçimi: `ölü bölge telafisi çarpanı, çıkış süzgeci (Hz), eğim hızı kazancı çarpanı`. Robotta `sakin=0.3,15,0.65` ile değiştirilir ve kalıcı olarak saklanır.

<details>
<summary><b>Denenen ama kullanılmayan: sinir ağı uyarlamalı kontrol</b></summary>

KOM4510 9. hafta (Neural Network Control) yasasıyla 10 nöronlu bir ağ LQR'ın üstüne eklendi (`common/cdtp_core/src/nn_adapt.h`). Robot tam sürülebilir olmadığı için dersteki süzülmüş hata yerine kapalı döngü Lyapunov denkleminden `r = BᵀP·e` kullanıldı.

Simülasyonda titremeyi azaltmadı: fark %3'ün altında. Sebebi, titremenin ~10 Hz'lik hızlı bir salınım olması; ağ yavaş değişen bilinmeyenler için uygun. Kod duruyor, robotta `nn=1` ile açılabilir.
</details>

## Simülasyon

Robotun karar kodu donanımdan bağımsızdır. **Robot, eldiven ve simülasyon aynı C++ çekirdeğini derler**, bu yüzden simülasyonda geçen kod robotta da aynı çalışır.

```bash
bash tools/run_sim.sh     # 21 kabul testi + birim testleri
```

<p align="center"><img src="docs/img/c1_toparlanma.png" alt="±10 dereceden bırakılınca toparlanma" width="720"></p>

| Grup | Testler |
|---|---|
| **C1 Denge** | 30 s statik · 1 m ileri / geri + dur · ±10°'den toparlanma · elden bırakınca dengeye girme |
| **C2 Eldiven** | ileri / geri 0,5 m · sola / sağa 90° · dur komutunda yerinde kalma |
| **C3 Yanaşma** | 63 başlangıç noktasından IR ile bulma ve yerleşme · temastan sonra ≤ 5 s'de şarj |
| **C5 Bütünleşik** | hedefe git → bekle → istasyona dön → şarj (4 tekrar) |
| **GÜV** | acil stop · eldiven susunca durma |
| **SAĞ** | kütle ±%25, kütle merkezi −%25/+%60 belirsizliğinde 40 rastgele robot |

## Mimari

```mermaid
flowchart LR
  subgraph Eldiven [Eldiven ESP32-C3]
    G1[MPU6050] --> G2[jest → komut]
  end
  subgraph Telefon
    T1[Kontrol paneli<br/>tarayıcı]
  end
  subgraph Robot [Robot ESP32-WROOM]
    direction TB
    IMU[MPU6050<br/>eğim + yaw] --> CORE
    ENC[Enkoderler<br/>PCNT] --> CORE
    IR[IR gözler<br/>PCNT] --> CORE
    CORE["cdtp_core<br/>mod makinesi · LQR · hareket · yanaşma"] --> DRV[TB6612<br/>2 × DC motor]
  end
  G2 -- ESP-NOW 10 Hz --> CORE
  T1 <-- "WebSocket :81" --> CORE
  SIM[Simülasyon<br/>ters sarkaç + motor + dişli boşluğu] -. aynı kod .- CORE
```

## Klasörler

| Klasör | İçerik |
|---|---|
| [`common/cdtp_core/`](common/cdtp_core/src) | Donanımdan bağımsız çekirdek: mod makinesi, LQR, hareket, IR yanaşma, eldiven jesti, sinir ağı katmanı |
| [`firmware/robot/`](firmware/robot) | Robot ESP32: MPU6050, PCNT enkoder/IR, TB6612, ESP-NOW, Wi-Fi + gömülü kontrol paneli |
| [`firmware/glove/`](firmware/glove) | Eldiven ESP32-C3 Super Mini: MPU6050 → 5 komut → ESP-NOW |
| [`sim/`](sim) | Fizik simülasyonu ve kabul testleri |
| [`twin/`](twin) | MuJoCo dijital ikizi: aynı firmware mantığı + 3B gövde, V-yuva |
| [`tools/`](tools) | LQR tasarımı (`lqr_design.py`), grafikler, KiCad üreticileri, kontrol paneli |
| [`cad/`](cad) | 3B baskı parçaları (STL), ölçüler, montaj denetimi |
| [`elektronik/`](elektronik) | KiCad 10 şeması, ERC, netlist |
| [`docs/`](docs) | Rehberler ve kitap (aşağıda) |

## Belgeler

- 📘 [Denge kodu rehberi](docs/DENGE_KODU_REHBERI.md): ölçüler, pinler, kazançlar, yükleme, ilk çalıştırma
- 📡 [Kontrol arayüzü](docs/KONTROL_ARAYUZU.md): eldiven ve telefon ekipleri için WebSocket / ESP-NOW sözleşmesi
- 🔧 [Elektrikçi rehberi](docs/ELEKTRIKCI_REHBERI.md): alışveriş listesi, kurulum sırası, güvenlik
- 📐 [Ölçüler ve denge](docs/OLCULER_VE_DENGE.md) · [Kalman filtresi](docs/KALMAN_FILTRE.md)
- 📕 [Robot kitabı (PDF)](docs/CDTP_Denge_Robotu_Kitap.pdf)

## Hızlı başlangıç

```bash
python tools/lqr_design.py        # model değişince kazançları yeniden üret
bash tools/run_sim.sh             # kabul testleri (Git Bash / Linux)
python tools/plot_sim.py          # docs/img/*.png
pio run -d firmware/robot -t upload
```

Yükleme sırasında 12 V kapalı olsun. Kart indirme kipine girmezse BOOT basılıyken EN'e bir kez basın.

### Seri komutlar (115200)

| Komut | İş |
|---|---|
| `stat` | durum, döngü süresi, titreme ölçüsü (eğim std, eğim hızı RMS, gerilim adımı) |
| `task=0..3` | statik · yönlendirme · şarj · bütünleşik görev |
| `glove=step\|cont` | eldiven adım / sürekli kipi |
| `sakin=OLU,LPF,KOM` | sakin duruş ayarı (kalıcı) |
| `nn=0\|1` | sinir ağı katmanı (kalıcı değil) |
| `cal` | denge açısını kaydet (yalnız USB) |
| `mtest` | motor yön testi |

---

<div align="center">
<sub>Donanım: ESP32-WROOM-32D · MPU6050 · TB6612FNG · 2 × 12 V enkoderli DC motor · 3S pil (12,6 V) · Ø65 mm teker</sub>
</div>
