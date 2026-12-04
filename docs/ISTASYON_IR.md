# İstasyon IR işareti (Arduino Uno) ve robot gözleri

Robot şarj istasyonunu IR ile bulur. İstasyondaki Arduino Uno, IR LED'lerle sürekli bir işaret yollar. Robotun önünde iki IR alıcı ("göz") vardır. Robot işareti nasıl kullanır:

1. **Ara:** işareti görmüyorsa yerinde döner (30°/s). İstasyon arkasında kalsa da en çok ~10 s içinde onu önüne alır.
2. **Hizalan:** sol göz daha çok görüyorsa sola, sağ göz daha çok görüyorsa sağa döner. İki göz eşit görünce istasyon tam önündedir.
3. **Yaklaş:** 8 cm/s ile ilerler ve yürürken yönünü düzeltir. Çok yakında gözler işareti kaybederse düz devam eder.
4. **Yerleş:** V-yuva direğe oturur, şarj plakasında gerilim görülünce robot geriye yaslanır ve motorları keser.

Robot kodunda değişiklik gerekmez. Bu davranış `common/cdtp_core/src/dock_fsm.h` içinde hazır ve simülasyonda test ediliyor (C3.1–C3.3, C3.x "görüş dışındayken arayıp bulma"). Arduino, robotun beklediği işaretin aynısını yollar.

## 1. Arduino Uno

Kod: [`firmware/istasyon/istasyon.ino`](../firmware/istasyon/istasyon.ino). Arduino IDE ile aç, kart **Arduino Uno**, Upload.

İşaret: 78 ms'de bir çerçeve gider. Çerçevenin ilk 45 ms'sinde 44 kısa 38 kHz patlama (her biri ~0,5 ms) olur, kalan 33 ms sessizdir. Robot çerçeve başına düşen darbeleri sayar. Bu yüzden zayıf işaret az, güçlü işaret çok darbe verir.

### Bağlantı (lehim gerekmez: breadboard + jumper)

```
Uno D3 ──[1 kΩ]──► B   NPN (BC337 / 2N2222 / BC547)
                   E ──► GND
                   C ◄── LED1 katot, LED2 katot

Uno 5V ──[68 Ω]──► LED1 anot      (LED1: +20° sola bakar)
Uno 5V ──[68 Ω]──► LED2 anot      (LED2: −20° sağa bakar)
```

- IR LED: 940 nm, 5 mm (ör. TSAL6200 ya da sıradan IR LED). Uzun bacak anottur.
- Tepe akım LED başına ~50 mA. Doluluk %33 ve çerçeve %58 dolu olduğu için ortalama akım ~10 mA'dır, LED ısınmaz.
- Transistör yoksa geçici çözüm: `D3 ──[150 Ω]──► LED anot, katot ──► GND` (tek LED, ~20 mA). Menzil kısalır, ancak masa testi için yeter.
- Besleme: USB ya da Uno'nun DC jakı (7–12 V). İstasyondaki 12 V varsa jaka verilebilir.

### Çalışıyor mu?

- Karttaki **L** LED'i hızlı yanıp söner. Bu, kodun çalıştığını gösterir.
- IR LED'e **telefonun ön kamerasıyla** bak. Mor/beyaz titreyen bir ışık görmelisin. Arka kameralarda çoğu zaman IR süzgeci olduğu için görünmez.
- Robotta telemetrideki `"ir":[sol,sag]` alanını izle. İşaret görülünce sayılar 6'dan büyük olur (en çok ~44).

## 2. Yükseklik ve yerleşim

Robot boyu ~25 cm + teker. Gözler tasarımda **yerden 147 mm** yüksekte (kat 2'nin ön kenarında). **İstasyondaki IR LED'ler de yerden 147 mm'de olmalı.** Bu yükseklikte LED ve göz birbirine düz bakar. Yükseklik farkı büyürse göz tüpü işareti keser.

- Arduino yerde durabilir. Yalnız LED'leri jumper kabloyla 147 mm'ye kaldır: direğe bantla ya da bir çubuğa tuttur.
- LED'ler robotun geleceği bölgeye bakmalı. İki LED ±20° açıyla toplam ~140° genişliğinde bir yelpaze verir. Robot bu yelpazenin içinde ve **en çok ~1,2 m uzakta** olmalı.
- LED'ler şarj halkalarıyla aynı tarafa, direğin robota bakan yüzüne konmalı.
- Odada güneş ışığı ve TV kumandası işareti bozabilir. Ölçümleri perdeler kapalıyken yap.

## 3. Robotun gözleri (VS1838B)

| | Değer |
|---|---|
| Yükseklik | yerden 147 mm |
| Konum | robotun ön yüzü, ortanın 14 mm solu ve 14 mm sağı (aralarında 28 mm) |
| Açı | her göz **15° dışa** bakar: sol göz sola, sağ göz sağa |
| Tüp | her göz 15 mm uzunluğunda siyah bir tüpün içinde (3B baskı parçası, yoksa siyah pipet ya da siyah bant). **Tüp şart:** tüp yoksa iki göz de her yeri eşit görür ve robot yönü bulamaz. |
| Besleme | 3,3 V (5 V değil). VS1838B 3,3 V'ta çalışır, TSOP1838 çalışmaz. |
| Pin | robotun **solundaki** göz → GPIO39 (VN), **sağındaki** göz → GPIO36 (VP). Sol ve sağ, robotun arkasından önüne bakınca. |

Gözleri yerleştirdikten sonra kontrol et: robotu istasyona düz bakacak şekilde koy. İki göz yakın sayılar vermeli. Robotu sola çevirince **sağ göz** daha çok görmeli. Tersi oluyorsa göz kablolarını yer değiştir.

## 4. Robotta deneme

1. Arduino'yu çalıştır. Robotu istasyondan 0,5–1 m uzağa, dengede bırak.
2. Panelden ya da seriden `task=2` (şarj görevi) gönder.
3. Robot 1 s sonra aramaya başlar: döner, hizalanır, yaklaşır, direğe oturur.
4. Şarj kablolaması yoksa robot direğe dayanır ve 60 s sonra "BAŞARISIZ" olup dengede kalır. Bu davranış normaldir. Şarj plakası bağlanınca robot işi tamamlar.
