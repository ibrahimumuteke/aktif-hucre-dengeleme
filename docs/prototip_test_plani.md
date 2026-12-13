# Prototip test planı

Önce delikli kart, sonra PCB. Her adım geçmeden bir sonrakine geçilmez. **Pil en son bağlanır.**

**Enerji sırası:** açarken önce 12 V, sonra USB; kapatırken önce USB, sonra 12 V. 12 V olmadan program yüklenecekse IR2104 sokette olmamalı (R18 ve R19 bu durumda akımı sınırlar, yine de sıraya uyun).

| # | Yapılacak | Geçme ölçütü |
|---|---|---|
| 1 | Enerji vermeden kısa devre kontrolü: +12V–GND, +5V–GND, +3V3–GND, STACK–GND, STACK–MID, MID–GND | Hiçbirinde kısa devre yok |
| 2 | IR2104, Blue Pill ve INA219 takılı değilken 12 V ver (akım sınırı 100 mA) | L7805 çıkışı 4,8–5,2 V; D8 sonrası 4,5–5,0 V |
| 3 | 12 V'u kes, Blue Pill'i tak, programı yükle, seri portu aç (115200) | Saniyede bir satır geliyor, durum `BEKLEME` |
| 4 | 12 V'u kes, INA219'ları tak (J7'deki modülün A0 köprüsü kapalı), `?` ve `B` gönder | `INA219 bulunamadi` yazmıyor (pil olmadığı için sonra `DUSUK_GERILIM` hatası gelir, normaldir) |
| 5 | 12 V'u kes, IR2104'ü tak. J8 **boş**. J1'e pil yerine iki seri güç kaynağı kanalı bağla: 4,10 V + 3,90 V, akım sınırı 200 mA | `B` sonrası `DENGELEME` |
| 6 | Osiloskopla TP4, GH ve GL'ye bak. GH ölçümünde SW referanslı fark ölçümü yap (iki kanal farkı); prob toprağını SW'ye bağlama | 25 kHz, %50; GH–SW ve GL aynı anda yüksek değil, arada boşluk var |
| 7 | Kalibrasyon: `D` gönder. Kaynakları 3,2 V + 3,2 V yap, MID ve STACK'i multimetreyle ölç, `K1 orta paket` gönder. 4,1 V + 4,1 V yap, tekrar ölç, `K2 orta paket` gönder. Değerler mV | 3,0–4,2 V arasında en az 5 noktada hata ≤ ±10 mV |
| 8 | J8'e 4,7 Ω / 5 W seri direnç tak. Pil yerine: her hücreye en az 1000 µF kondansatör ve paralel güç kaynağı kanalı (akım sınırı 300 mA) | Bobin akımı üçgen dalga, MOSFET'ler soğuk |
| 9 | J8'deki direnci tel köprüyle değiştir, tekrarla | Tepe akım yaklaşık 0,8 A; akım yüksek gerilimli taraftan düşüğe |
| 10 | Koruma testi: dengeleme sürerken (a) NTC'nin bir bacağını ayır, (b) bir INA219'u çıkarmadan önce enerjiyi kes, çıkar, tekrar dene, (c) bir kanalı 4,3 V yap, (d) bir kanalı 2,9 V yap | Her birinde `HATA` ve köprü kapalı (SD = 0) |
| 11 | Pasif devre: `P`, `B` | Yalnızca yüksek gerilimli hücrenin 33 Ω direnci ısınıyor, akım yaklaşık 0,12 A |
| 12 | Koruma devreli hücreleri bağla (sıra: B−, ORT, B+). Yanmaz kapta, başında durarak | Fark 30 mV'a inince `DURDURMA` |

Not: Güç kaynağı kanalları çoğunlukla akım **geri alamaz**. 8. ve 9. adımda düşük gerilimli tarafta gerilim yükselirse paralel bir yük direnci (33 Ω, 1 W) bağlayın.

## Deney matrisi

Her satır en az 3 kez tekrarlanır. Dosya adına koşulu yazın (ör. `aktif_200mV_100uH_1.csv`).

| Deney | Mod | Fark | Yön | Frekans / bobin |
|---|---|---|---|---|
| Ana karşılaştırma | Aktif ve pasif | 50, 100, 200 mV | Üst>alt ve alt>üst | 25 kHz, 100 µH |
| Parametre etkisi | Aktif | 200 mV (en az) | Üst>alt | 50 kHz / 100 µH, 25 kHz / 47 µH, 50 kHz / 47 µH |

Her deneyden önce kart oda sıcaklığına dönmeli ve hücre gerilimleri durulmuş olmalıdır.
En yüksek kart sıcaklığı termal kamerayla ayrıca kaydedilir; dosyadaki sıcaklık yalnızca NTC'nin bulunduğu noktaya aittir.

```powershell
.\araclar\kayit.ps1 -Port COM5 -Dosya deneyler\aktif_200mV_100uH_1.csv -Mod A -Frekans 25
.\araclar\analiz.ps1 -Klasor .\deneyler
```
