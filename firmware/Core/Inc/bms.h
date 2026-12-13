/* bms.h - Dengeleme yonetim algoritmasi (donanimdan bagimsiz)
 *
 * Dort durum: BEKLEME, DENGELEME, DURDURMA, HATA
 * Birimler: gerilim 0.1 mV, akim 0.1 mA (desarj +, sarj -), sicaklik 0.1 C, zaman ms
 */
#ifndef BMS_H
#define BMS_H

#include <stdint.h>

/* ---- Ayarlar (TUBITAK 2209-A formu, Tablo 4) ---- */
#define ESIK_01MV            300    /* 30 mV: baslatma ve durdurma esigi */
#define MAKS_HUCRE_01MV    42300    /* 4,23 V: asiri gerilim (hucre en fazla 4,2 V) */
#define MIN_HUCRE_01MV     30000    /* 3,00 V: dusuk gerilim */
#define MAKS_AKIM_01MA     10000    /* 1 A: ortalama hucre akimi siniri (3 A sigortadan once) */
#define MAKS_SICAKLIK_01C    600    /* 60 C: kart sicakligi siniri */
#define INA_HATA_SINIRI        3    /* arka arkaya okunamama sayisi */

/* Gerilim boluculeri (kohm) */
#define MID_UST_K   10   /* R8 */
#define MID_ALT_K   33   /* R9 */
#define STK_UST_K   33   /* R6 */
#define STK_ALT_K   20   /* R7 */
#define VREFINT_01MV  12000   /* STM32 dahili referansi, tipik 1,20 V */
#define ADC_DOYGUN     4090   /* bu sayinin ustu olcum tavani kabul edilir */

typedef enum { DURUM_BEKLEME = 0, DURUM_DENGELEME, DURUM_DURDURMA, DURUM_HATA } durum_t;
typedef enum { MOD_AKTIF = 0, MOD_PASIF } mod_t;
typedef enum {
  HATA_YOK = 0, HATA_ASIRI_GERILIM, HATA_DUSUK_GERILIM, HATA_ASIRI_AKIM,
  HATA_ASIRI_SICAKLIK, HATA_NTC, HATA_INA219
} hata_t;

/* Anahtarlama kapaliyken alinan olcum */
typedef struct {
  int32_t v_ust, v_alt;     /* 0.1 mV */
  int32_t sicaklik;         /* 0.1 C */
  uint8_t ntc_gecerli;
  uint8_t adc_doygun;       /* ADC tavanda: gercek gerilim bilinmiyor, yuksek */
} olcum_t;

typedef struct { uint8_t kopru, pas_ust, pas_alt; } cikis_t;

typedef struct {
  durum_t durum;
  mod_t   mod;
  hata_t  hata;
  uint8_t izin;             /* 'B' komutu verildi mi */
  uint8_t pas_ust_secili;   /* pasif modda desarj edilecek hucre */
  uint8_t ina_hata_sayisi;
  olcum_t son;
  uint32_t t_baslangic, t_bitis;
  int64_t e_ust, e_alt;     /* 1e-11 J; hucreden cikan enerji + */
} bms_t;

/* Iki noktali kalibrasyon: V = V0 * kazanc / 65536 + ofset */
typedef struct { int32_t kazanc, ofset; } kal_t;
#define KAL_BIRIM  { 65536, 0 }

void    bms_baslat(bms_t *b);
int     bms_mod_sec(bms_t *b, mod_t m);              /* 1: kabul edildi */
int     bms_komut_basla(bms_t *b);
void    bms_komut_dur(bms_t *b, uint32_t simdi);
void    bms_komut_hata_sil(bms_t *b);
void    bms_olcum_isle(bms_t *b, const olcum_t *o, uint32_t simdi);
void    bms_akim_isle(bms_t *b, int32_t i_ust, int32_t i_alt, uint8_t ok,
                      uint32_t dt_ms, uint32_t simdi);
cikis_t bms_cikis(const bms_t *b);
uint32_t bms_sure(const bms_t *b, uint32_t simdi);
const char *bms_durum_adi(durum_t d);
const char *bms_hata_adi(hata_t h);

int32_t adc_gerilim(uint32_t ham, uint32_t ham_ref, int32_t r_ust, int32_t r_alt);
int32_t kal_uygula(const kal_t *k, int32_t v0);
int     kal_hesapla(kal_t *k, int32_t v01, int32_t g1, int32_t v02, int32_t g2);
int     ntc_sicaklik(uint32_t ham_12bit, int32_t *sicaklik_01c);   /* 1: gecerli */

#endif /* BMS_H */
