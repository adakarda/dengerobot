# Robota komut gönderme: eldiven ve mobil uygulama

Bu belge, robota komut gönderen arkadaşlar içindir: eldiven (ESP-NOW) ve mobil uygulama (Wi-Fi WebSocket).
Robot tarafı hazırdır. Sizin tarafınızda yalnız bu belgedeki mesajları göndermeniz yeterli.

Kaynak kod: [links.h](../firmware/robot/src/links.h), [protocol.h](../common/cdtp_core/src/protocol.h),
[robot_logic.cpp](../common/cdtp_core/src/robot_logic.cpp).

## 1. Ortak kurallar

| Konu | Değer |
|---|---|
| Komutlar | `F` ileri, `B` geri, `L` sola dön, `R` sağa dön, `S` dur |
| Adım modu (ödev, varsayılan) | Bir komut = 0,5 m yol ya da 90° dönüş. Hız 0,25 m/s |
| Sürekli mod | Komut sürdükçe 0,20 m/s ya da 60°/s; `S` gelince durur |
| Bağlantı kesildi sayılır | 0,3 s komut yoksa. Robot süren adımı yumuşakça keser |
| **Gönderme hızı** | **Bağlıyken her 100 ms bir komut gönderin (10 Hz). Hareket yoksa `S` gönderin.** |
| Öncelik | Eldiven son 1 s içinde paket gönderdiyse uygulama komutları yok sayılır |
| Görev | Hareket için görev `task=1` (yönlendirme) ya da `task=3` (bütünleşik) olmalı. `task=0` statik: robot komutları dinlemez |

Adım modunda robot yeni bir hareketi, komut **değiştiğinde** başlatır. Örnek: `S S F F F F S S`
gönderilirse robot bir kez 0,5 m gider. `F`'yi tutmaya devam etmek ikinci adımı başlatmaz.
İkinci adım için araya `S` koyun. Adım sürerken farklı bir hareket komutu (`F`'den sonra `L` gibi) adımı keser.
`S` adımı kesmez; robot adımı bitirip durur.

## 2. Mobil uygulama (Wi-Fi WebSocket)

1. Telefonu **CDTP-ROBOT** Wi-Fi ağına bağlayın (şifresiz). Robotun adresi `192.168.4.1`.
2. `ws://192.168.4.1:81/` adresine WebSocket açın. Her mesaj bir JSON metnidir.

### Uygulamadan robota

```json
{"type":"cmd","cmd":"F"}
{"type":"ping","id":7}
{"type":"set","line":"glove=step"}
{"type":"set","line":"glove=cont"}
{"type":"set","line":"task=1"}
```

- `cmd`: F, B, L, R ya da S. 100 ms'de bir gönderin (bkz. 1. bölüm).
- `ping`: robot `{"type":"pong","id":7,"t":123456}` ile hemen yanıt verir. Gecikmeyi ölçmek için kullanın.
- `set`: yalnız `task=0..3` ve `glove=step|cont` kabul edilir. Ayar robotta kalıcıdır (yeniden başlatınca da kalır).
  Motor kilidi ve denge kalibrasyonu güvenlik için yalnız USB'den yapılır.
- Mesaj en fazla 120 bayt olmalı.

### Robottan uygulamaya (saniyede 5 kez)

```json
{"type":"telemetry","t":51234,"seq":256,"tilt":1.4,"charging":false,"battery":100,
 "voltage":12.00,"state":"BALANCING","cmd":"-","docked":false}
```

| Alan | Anlamı |
|---|---|
| `t` | Robotun açılıştan beri süresi, ms |
| `seq` | Sıra numarası, 0..65535, sonra başa döner |
| `tilt` | Eğim, derece (ileri artı) |
| `state` | `IDLE` bekliyor, `BALANCING` dengede, `MANUAL` hareket ediyor, `DOCKING` istasyona gidiyor, `CHARGING` şarjda, `FAULT` düştü |
| `cmd` | Şu anki hareket: F, B, L, R ya da `-` |
| `battery`, `voltage` | Pil yüzdesi ve gerilim. Pil ölçüm bölücüsü takılı değil: şimdilik hep 12,00 V / %100 |
| `charging`, `docked` | Şarj oluyor mu, istasyonda mı |

Telemetri yalnız bir istemci bağlıyken gönderilir.

### Hazır örnek

Robotun içinde çalışan bir örnek panel var. Telefonla CDTP-ROBOT ağına bağlanıp tarayıcıda
**http://192.168.4.1** adresini açın. Kaynağı: [tools/kontrol_paneli.html](../tools/kontrol_paneli.html).
Uygulamanızın davranışı bu panelle aynı olmalı. Özellikle 100 ms'lik gönderme döngüsüne bakın (`setInterval`).

### Bilgisayarda test

```
pip install websockets
python tools/ws_sozlesme_testi.py ws://192.168.4.1:81/
```

Bu betik, robotun telemetrisini ve ping/pong'u denetler. Çıkış kodu 0 ise her şey yolundadır.

## 3. Eldiven (ESP-NOW)

Eldiven firmware'inin örneği: [firmware/glove/src/main.cpp](../firmware/glove/src/main.cpp).

| Ayar | Değer |
|---|---|
| Kanal | 1 (robotun Wi-Fi ağıyla aynı, değiştirmeyin) |
| Robot MAC | `C8:85:41:2C:2D:98`. Tümü `FF` (yayın) da çalışır |
| Takım anahtarı | `TEAM_KEY = 0xCD7B0001` |
| Paket | 12 bayt `GlovePacket` ([protocol.h](../common/cdtp_core/src/protocol.h)) |

Paket yapısı (küçük uçlu, dolgu yok):

| Bayt | Alan | Değer |
|---|---|---|
| 0–3 | `key` | `0xCD7B0001` |
| 4 | `version` | 1 |
| 5 | `cmd` | 0 yok, 1 ileri, 2 geri, 3 sol, 4 sağ, 5 dur |
| 6–7 | `seq` | Her pakette 1 artar |
| 8 | `pitchDeg` | Elin eğimi (yalnız hata ayıklama) |
| 9 | `rollDeg` | Elin yana eğimi (yalnız hata ayıklama) |
| 10 | `batPct` | Eldiven pili, % |
| 11 | `crc` | İlk 11 baytın CRC-8'i (polinom 0x07, başlangıç 0) |

`protocol.h` dosyasını eldiven projenize aynen ekleyin ve paketi `sealPacket(p)` ile kapatın.
Anahtar, CRC ya da boyut yanlışsa robot paketi sessizce atar. Eldiven paketlerini de 100 ms'de bir gönderin.

Robot paketleri alıyor mu diye görmek için robotu USB ile bağlayın, seri monitörde (115200) `stat` yazın.
Çıktıdaki `eldiven paket` sayısı artıyorsa paketler geliyor. `bozuk` artıyorsa anahtar ya da CRC yanlıştır,
`kayip` artıyorsa paket kaybı vardır.

## 4. Güvenlik

- İlk denemeyi robot yerdeyken, önünde 1 m boş alan varken yapın. Bir kişi robotu tutmaya hazır olsun.
- Uygulamada her zaman görünür bir **DUR** düğmesi olsun. Uygulama arka plana geçerse ya da bağlantı koparsa
  göndermeyi bırakın: robot 0,3 s sonra kendisi durur.
- Robot düşerse (`state` = `FAULT`) motorlar kapanır. Robotu elle dikleştirin: 0,5 s sonra yeniden dengeye girer.
