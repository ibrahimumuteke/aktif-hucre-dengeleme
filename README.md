# 2S Li-İyon Bataryalar İçin Aktif Hücre Dengeleme

> 🚧 **Geliştirme aşamasında.** Bu repo, **TÜBİTAK 2209-A** kapsamında sunulan *"İki Hücreli Lityum-İyon Bataryalar İçin Gerilim Tabanlı Aktif Dengeleme Yönetim Algoritmasının Geliştirilmesi ve Deneysel Doğrulanması"* araştırma önerisinin benzetim, donanım ve gömülü yazılım çalışmalarını içerir.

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
| Güç katı | 2 × IRLZ44N lojik seviyeli N-MOSFET, SS34 Schottky diyotlar |
| Gate sürücü | IR2104 yarım köprü sürücü (bootstrap, dahili ölü zaman) |
| Bobin | 100 µH, DCR ≤ 0,12 Ω, I_sat ≥ 3 A |
| Gerilim ölçümü | Gerilim bölücüler (33k/20k paket, 10k/33k orta uç) + RC süzgeç → ADC |
| Akım ve sıcaklık | 2 × INA219, NTC termistör |
| Koruma | Hücre sigortaları, TVS, RC snubber, gate zener ve dirençleri |
| Karşılaştırma | Aynı kart üzerinde 33 Ω (1 W) şönt dirençli pasif dengeleme |

Şematik: [docs/sematik.pdf](docs/sematik.pdf) · KiCad projesi: [`hardware/`](hardware/)

---

## Gömülü Yazılım (`firmware/`)

STM32CubeIDE projesi (HAL). Mevcut sürüm temel ölçüm ve karar döngüsünü içerir:

| Çevre birimi | Kullanım |
|---|---|
| **ADC1 + DMA** | PA0: orta uç gerilimi, PA1: paket gerilimi (2 kanal tarama, 239,5 döngü örnekleme, açılışta kalibrasyon) |
| **TIM1 CH1 (PA8)** | 25 kHz PWM (72 MHz / 2880), %50 doluluk → IR2104 IN |
| **PB0** | IR2104 SD girişi: köprüyü açma / kapatma |
| **USART1** | CSV formatında veri kaydı: `zaman, V_alt, V_üst, fark, dengeleme, hata` |
| **PC13** | Durum LED'i (hata durumunda hızlı yanıp söner) |

**Döngü:**
1. Ölçümden önce köprü kapatılır ve gerilimin oturması beklenir. Böylece hücrelerin **dinlenme gerilimi** ölçülür.
2. ADC sonuçları bölücü oranlarıyla milivolta çevrilir: alt hücre = orta uç, üst hücre = paket − orta uç.
3. Hücre gerilimleri 3,00 – 4,25 V dışındaysa **hata** durumuna geçilir ve köprü bir daha açılmaz.
4. Hücreler arası fark **30 mV**'u aşıyorsa köprü açılır ve dengeleme yapılır.
5. Ölçümler UART üzerinden bilgisayara gönderilir.

**Planlanan:** Dört durumlu durum makinesi (bekleme, dengeleme, durdurma, hata), INA219 ile akım ve enerji ölçümü, NTC ile sıcaklık koruması, pasif dengeleme modu.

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

> Bu değerler ön tasarım sonuçlarıdır. Deneysel doğrulama prototip üzerinde yapılacaktır.

---

## Yol Haritası

- [x] Tasarım hesapları ve topoloji seçimi
- [x] LTspice benzetimi
- [x] Şematik tasarım
- [x] Temel gömülü yazılım (ölçüm, eşik kararı, UART kaydı)
- [ ] Durum makinesi, INA219 ve NTC entegrasyonu, ±10 mV kalibrasyon
- [ ] Çift katmanlı PCB
- [ ] Karşılaştırma deneyleri: 50 / 100 / 200 mV × 2 yön × en az 3 tekrar
- [ ] Sonuçların analizi ve raporlanması

---

## Repo Yapısı

```
aktif-hucre-dengeleme/
├── firmware/     STM32CubeIDE projesi (STM32F103C8T6, HAL)
├── simulation/   LTspice modeli
├── hardware/     KiCad şematik
└── docs/         Şematik PDF ve görseller
```

---

<details>
<summary><b>English</b></summary>

<br>

**Active cell balancing for 2S Li-ion batteries** (work in progress, part of a TÜBİTAK 2209-A undergraduate research proposal).

A single-inductor half-bridge buck-boost balancer driven by an STM32F103 at 25 kHz with 50% complementary PWM. Because the average inductor voltage equals half the cell-voltage difference, energy flows from the higher cell to the lower one with no separate direction decision. It uses an IR2104 gate driver and IRLZ44N MOSFETs, and an on-board resistive passive balancer is included for experimental comparison.

Preliminary LTspice results (scaled model, 200 mV initial imbalance): ~1.6× faster balancing than passive, 94.4% power-stage efficiency, and 0.021 J vs 0.341 J total energy loss.

The firmware currently implements rest-voltage measurement with ADC + DMA, a 30 mV threshold decision, over/under-voltage lockout and UART CSV logging.

</details>

---

**Geliştiren:** [İbrahim Umut Eke](https://github.com/ibrahimumuteke) · Sakarya Üniversitesi Elektrik-Elektronik Mühendisliği
