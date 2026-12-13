# 2S Li-İyon Bataryalar İçin Aktif Hücre Dengeleme

> 🚧 **Geliştirme aşamasında.** Bu repo, **TÜBİTAK 2209-A** programına başvurusu yapılan *"İki Hücreli Lityum-İyon Bataryalar İçin Gerilim Tabanlı Aktif Dengeleme Yönetim Algoritmasının Geliştirilmesi ve Deneysel Doğrulanması"* araştırma önerisinin benzetim, donanım ve gömülü yazılım çalışmalarını içerir.

İki seri bağlı (2S) lityum-iyon hücre arasındaki gerilim farkını, fazla enerjiyi dirençte ısıya çevirmek yerine **bir bobin üzerinden yüksek gerilimli hücreden düşük gerilimli hücreye aktararak** gideren, STM32 kontrollü bir aktif dengeleme sistemi.

<p align="center">
  <img src="docs/images/2S_aktif_dengeleme_sema.png" width="100%" alt="2S aktif dengeleme LTspice şeması" />
</p>

---

## Çalışma İlkesi

İki hücrenin birleşim noktası ile bir yarım köprünün orta noktası arasına tek bir bobin yerleştirilir. Üst ve alt MOSFET'ler **25 kHz, %50 doluluk oranında tamamlayıcı** olarak anahtarlanır:

- Anahtarlama düğümünün ortalama gerilimi paket geriliminin yarısına eşittir.
- Bu nedenle bobin üzerindeki ortalama gerilim **(V₁ − V₂) / 2** olur.
- Ortalama bobin akımı kendiliğinden yüksek gerilimli hücreden düşük gerilimli hücreye akar.

Sonuç olarak **enerji aktarım yönü için ayrı bir karar gerekmez**, yönü hücre gerilimleri belirler. Gerilimler eşitlendiğinde ortalama akım sıfıra iner.

---

## Donanım

| Blok | Seçim |
|---|---|
| Denetleyici | STM32F103C8T6 (72 MHz) |
| Güç katı | 2 × IRLZ44N lojik seviyeli N-MOSFET, 1N5822 Schottky diyotlar |
| Gate sürücü | IR2104 yarım köprü sürücü (bootstrap, dahili ölü zaman) |
| Bobin | 100 µH, DCR ≤ 0,12 Ω, I_sat ≥ 3 A (karta göre: Bourns 2200LL-101-H-RC) |
| Gerilim ölçümü | Gerilim bölücüler (33k/20k paket, 10k/33k orta uç) + RC süzgeç → ADC |
| Akım ve sıcaklık | 2 × INA219 (üst ve alt hücre hattında), NTC termistör |
| Koruma | Hücre sigortaları, TVS, RC snubber, gate zener ve dirençleri |
| Karşılaştırma | Aynı kart üzerinde 33 Ω (1 W) şönt dirençli pasif dengeleme |

Şematik: [docs/sematik.pdf](docs/sematik.pdf) · KiCad projesi ve üretim dosyaları: [`hardware/`](hardware/)

Kart v1.2: 130 × 100 mm, çift katmanlı, tamamı delikli (elle lehimlenebilir) parçalar. ERC ve DRC hatasızdır; kart henüz üretilmemiştir.

<p align="center">
  <img src="docs/images/kart_3d_ust.png" width="80%" alt="Kart v1.2 3D görünümü" />
</p>

---

## Gömülü Yazılım (`firmware/`)

STM32CubeIDE projesi (HAL). STM32F103C8T6 için hatasız derlenir; gerçek kart üzerinde henüz denenmemiştir.

| Dosya | Görev |
|---|---|
| `bms.c` | Dört durumlu yönetim algoritması, koruma sınırları, kalibrasyon ve NTC dönüşümleri (donanımdan bağımsız) |
| `uygulama.c` | Ölçüm, köprü ve pasif anahtar sürme, komutlar, veri kaydı |
| `ina219.c` | Hücre akımı ölçümü (0x40 üst, 0x41 alt) |
| `test/test_bms.c` | Karar ve koruma mantığının PC testi |

| Çevre birimi | Kullanım |
|---|---|
| **TIM1 CH1 (PA8)** | 25 / 50 kHz, %50 doluluk → IR2104 IN |
| **PB0** | IR2104 SD girişi: köprüyü açma / kapatma |
| **PB12, PB13** | Alt / üst hücre pasif dengeleme anahtarı |
| **ADC1 + DMA** | PA0 orta uç, PA1 paket, PA2 NTC, dahili referans (V<sub>REFINT</sub>) |
| **I2C1 (PB6, PB7)** | 2 × INA219 |
| **USART1 (PA9, PA10)** | 115200 baud: komut ve CSV veri kaydı |

**Durumlar:** `BEKLEME` → fark > 30 mV ise `DENGELEME` → fark ≤ 30 mV olunca `DURDURMA`. Sınır aşımında `HATA`: çıkışlar kapanır, neden kaydedilir ve komutla silinene kadar kapalı kalır.

**Ölçüm:** Dengeleme sürerken saniyede bir anahtarlama durdurulur, 20 ms beklenir ve hücrelerin yüksüz gerilimi ölçülür. Akım 10 ms'de bir okunur; enerji E = ∑ v·i·Δt ile toplanır.

| Koruma | Sınır |
|---|---|
| Hücre gerilimi | 3,00 – 4,23 V |
| Ortalama hücre akımı | 1 A |
| Kart sıcaklığı (NTC) | 60 °C |
| Sensör arızası | NTC kopuk / kısa devre, INA219 yanıt vermiyor |
| Yazılım takılması | Bağımsız gözetleyici (2 s) |

**Komutlar:** `B` başla, `D` dur, `A` aktif, `P` pasif, `F25` / `F50` frekans, `R` hatayı sil, `K1 orta paket` ve `K2 orta paket` iki noktalı kalibrasyon (mV), `KS` kalibrasyonu sıfırla, `?` ayarlar.

> Köprü her zaman **SD** girişiyle kapatılır. SD açıkken PWM'in sıfırda kalması alt MOSFET'i sürekli iletimde bırakır.

## Veri kaydı ve analiz (`araclar/`)

`kayit.ps1` deneyi başlatır ve veriyi CSV dosyasına yazar. `analiz.ps1` süre, enerji kaybı, aktarım verimi, ısınma ve kazancı ortalama ± standart sapma olarak özetler. Adım adım prototip ve deney planı: [docs/prototip_test_plani.md](docs/prototip_test_plani.md)

---

## Benzetim (`simulation/`)

LTspice modeli (`2S_aktif_dengeleme.asc`), gerçek eleman modelleriyle (IRLZ44N, SS34, zener, TVS) hazırlanmıştır. Hücreler, benzetim süresini kısaltmak için 0,5 F kapasitör ve 30 mΩ iç dirençle ölçeklenmiştir. `.meas` komutları dengeleme süresini, bobin akımlarını, verimi ve gate gerilimlerini otomatik olarak hesaplar.

**Ön sonuçlar** (200 mV başlangıç farkı, 30 mV durdurma eşiği, ölçekli model):

| Büyüklük | Aktif | Pasif (33 Ω) |
|---|---|---|
| Dengeleme süresi | 0,43 s | 0,70 s |
| Ortalama / tepe bobin akımı | 0,33 A / 0,74 A | — |
| Güç katı aktarım verimi | %94,4 | — |
| Toplam enerji kaybı | 0,021 J | 0,341 J |

<p align="center">
  <img src="docs/images/2S_test_sonuclari.png" width="100%" alt="Ön çalışma sonuçları" />
  <br><sub>İlk ön çalışmada ideal anahtarlı sayısal modelle elde edilen hücre gerilimleri ve bobin akımı</sub>
</p>

**Güncel devre sonuçları** (`simulation/v1.1/`): INA219 şöntleri (0,1 Ω), kondansatör dirençleri ve seçilen bobinin sargı direnci (0,027 Ω) eklenmiştir.

| Başlangıç farkı | Aktif süre | Pasif süre | Aktif kayıp | Pasif kayıp | Aktif verim |
|---|---|---|---|---|---|
| 200 mV | 0,39 s | 0,70 s | 0,008 J | 0,343 J | %95,7 |
| 100 mV | 0,22 s | 0,29 s | 0,003 J | 0,141 J | %95,3 |
| 50 mV | 0,09 s | 0,08 s | 0,001 J | 0,040 J | %94,3 |

> Bu değerler ön tasarım sonuçlarıdır. Deneysel doğrulama prototip üzerinde yapılacaktır.

---

## Yol Haritası

- [x] Tasarım hesapları ve topoloji seçimi
- [x] LTspice benzetimi
- [x] Şematik tasarım
- [x] Temel gömülü yazılım (ölçüm, eşik kararı, UART kaydı)
- [x] Durum makinesi, INA219, NTC, pasif mod ve kalibrasyon yazılımı (PC testi ve derleme tamam)
- [x] Çift katmanlı PCB tasarımı
- [ ] Delikli kart prototipi ve ±10 mV kalibrasyon doğrulaması
- [ ] PCB üretimi ve montajı
- [ ] Karşılaştırma deneyleri: 50 / 100 / 200 mV × 2 yön × en az 3 tekrar
- [ ] Sonuçların analizi ve raporlanması

---

## Repo Yapısı

```
aktif-hucre-dengeleme/
├── firmware/     STM32CubeIDE projesi (STM32F103C8T6, HAL) ve PC testi
├── simulation/   LTspice modelleri
├── hardware/     KiCad şematik, PCB ve üretim dosyaları
├── araclar/      Veri kaydı ve analiz betikleri
└── docs/         Şematik PDF, test planı ve görseller
```

---

<details>
<summary><b>English</b></summary>

<br>

**Active cell balancing for 2S Li-ion batteries** (work in progress, part of a research proposal submitted to the TÜBİTAK 2209-A undergraduate program).

A single-inductor half-bridge buck-boost balancer driven by an STM32F103 at 25 kHz with 50% complementary PWM. Because the average inductor voltage equals half the cell-voltage difference, energy flows from the higher cell to the lower one with no separate direction decision. It uses an IR2104 gate driver and IRLZ44N MOSFETs, and an on-board resistive passive balancer is included for experimental comparison.

Preliminary LTspice results (scaled model, 200 mV initial imbalance): ~1.6× faster balancing than passive, 94.4% power-stage efficiency, and 0.021 J vs 0.341 J total energy loss.

The firmware implements a four-state balancing algorithm (idle, balancing, stopped, fault) with rest-voltage measurement, a 30 mV threshold, INA219 current and NTC temperature protection, a passive mode, two-point calibration and UART CSV logging. It builds cleanly and its logic is unit-tested on a PC; it has not been run on hardware yet. The two-layer PCB design is complete but not manufactured.

</details>

---

**Geliştiren:** [İbrahim Umut Eke](https://github.com/ibrahimumuteke) · Sakarya Üniversitesi Elektrik-Elektronik Mühendisliği
