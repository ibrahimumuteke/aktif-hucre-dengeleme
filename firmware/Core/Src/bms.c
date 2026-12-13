/* bms.c - Dengeleme yonetim algoritmasi (donanimdan bagimsiz, PC'de test edilebilir) */
#include "bms.h"

static int32_t mutlak(int32_t x) { return x < 0 ? -x : x; }

static void hataya_gec(bms_t *b, hata_t h, uint32_t simdi)
{
  if (b->durum == DURUM_DENGELEME) b->t_bitis = simdi;
  b->durum = DURUM_HATA;
  b->hata = h;
  b->izin = 0;
}

void bms_baslat(bms_t *b)
{
  static const bms_t sifir;
  *b = sifir;                /* BEKLEME, MOD_AKTIF, izin yok: cikislar kapali */
}

int bms_mod_sec(bms_t *b, mod_t m)
{
  if (b->durum == DURUM_DENGELEME) return 0;   /* iki devre ayni deneyde karismaz */
  b->mod = m;
  return 1;
}

int bms_komut_basla(bms_t *b)
{
  if (b->durum == DURUM_HATA || b->durum == DURUM_DENGELEME) return 0;
  b->durum = DURUM_BEKLEME;  /* karar bir sonraki olcumde otomatik verilir */
  b->izin = 1;
  b->ina_hata_sayisi = 0;
  b->e_ust = b->e_alt = 0;
  b->t_baslangic = b->t_bitis = 0;
  return 1;
}

void bms_komut_dur(bms_t *b, uint32_t simdi)
{
  if (b->durum == DURUM_DENGELEME) { b->t_bitis = simdi; b->durum = DURUM_DURDURMA; }
  b->izin = 0;
}

void bms_komut_hata_sil(bms_t *b)
{
  if (b->durum != DURUM_HATA) return;
  b->durum = DURUM_BEKLEME;
  b->hata = HATA_YOK;
  b->ina_hata_sayisi = 0;
}

static hata_t olcum_denetle(const olcum_t *o)
{
  if (o->adc_doygun || o->v_ust > MAKS_HUCRE_01MV || o->v_alt > MAKS_HUCRE_01MV) return HATA_ASIRI_GERILIM;
  if (o->v_ust < MIN_HUCRE_01MV || o->v_alt < MIN_HUCRE_01MV) return HATA_DUSUK_GERILIM;
  if (!o->ntc_gecerli) return HATA_NTC;
  if (o->sicaklik > MAKS_SICAKLIK_01C) return HATA_ASIRI_SICAKLIK;
  return HATA_YOK;
}

/* Anahtarlama durdurulup gerilim oturduktan sonra cagrilir */
void bms_olcum_isle(bms_t *b, const olcum_t *o, uint32_t simdi)
{
  hata_t h;
  int32_t fark;

  b->son = *o;
  if (!b->izin || b->durum == DURUM_HATA) return;

  h = olcum_denetle(o);
  if (h != HATA_YOK) { hataya_gec(b, h, simdi); return; }

  fark = mutlak(o->v_ust - o->v_alt);
  switch (b->durum)
  {
    case DURUM_BEKLEME:
      if (fark > ESIK_01MV) { b->durum = DURUM_DENGELEME; b->t_baslangic = simdi; }
      break;
    case DURUM_DENGELEME:
      if (fark <= ESIK_01MV) { b->durum = DURUM_DURDURMA; b->t_bitis = simdi; b->izin = 0; }
      break;
    default:
      break;
  }
  b->pas_ust_secili = (uint8_t)(o->v_ust > o->v_alt);
}

/* Dengeleme surerken sik cagrilir: akim korumasi ve enerji toplami (E = toplam v*i*dt) */
void bms_akim_isle(bms_t *b, int32_t i_ust, int32_t i_alt, uint8_t ok, uint32_t dt_ms, uint32_t simdi)
{
  if (b->durum != DURUM_DENGELEME) return;
  if (!ok)
  {
    if (++b->ina_hata_sayisi >= INA_HATA_SINIRI) hataya_gec(b, HATA_INA219, simdi);
    return;
  }
  b->ina_hata_sayisi = 0;
  b->e_ust += (int64_t)b->son.v_ust * i_ust * (int32_t)dt_ms;
  b->e_alt += (int64_t)b->son.v_alt * i_alt * (int32_t)dt_ms;
  if (mutlak(i_ust) > MAKS_AKIM_01MA || mutlak(i_alt) > MAKS_AKIM_01MA) hataya_gec(b, HATA_ASIRI_AKIM, simdi);
}

/* Cikislar yalnizca DENGELEME durumunda acilir; aktif ve pasif devre asla birlikte acilmaz */
cikis_t bms_cikis(const bms_t *b)
{
  cikis_t c = {0, 0, 0};
  if (b->durum != DURUM_DENGELEME) return c;
  if (b->mod == MOD_AKTIF) c.kopru = 1;
  else if (b->pas_ust_secili) c.pas_ust = 1;
  else c.pas_alt = 1;
  return c;
}

uint32_t bms_sure(const bms_t *b, uint32_t simdi)
{
  if (b->durum == DURUM_DENGELEME) return simdi - b->t_baslangic;
  return b->t_bitis - b->t_baslangic;
}

const char *bms_durum_adi(durum_t d)
{
  static const char *ad[] = {"BEKLEME", "DENGELEME", "DURDURMA", "HATA"};
  return ad[d];
}

const char *bms_hata_adi(hata_t h)
{
  static const char *ad[] = {"YOK", "ASIRI_GERILIM", "DUSUK_GERILIM", "ASIRI_AKIM", "ASIRI_SICAKLIK", "NTC", "INA219"};
  return ad[h];
}

/* ---- Olcum donusumleri ---- */

/* ham ve ham_ref ayni sayida ornegin toplami. Besleme gerilimi sadelesir. Sonuc 0.1 mV */
int32_t adc_gerilim(uint32_t ham, uint32_t ham_ref, int32_t r_ust, int32_t r_alt)
{
  int64_t pay;
  int64_t payda = (int64_t)ham_ref * r_alt;
  if (payda == 0) return 0;
  pay = (int64_t)ham * VREFINT_01MV * (r_ust + r_alt);
  return (int32_t)((pay + payda / 2) / payda);
}

int32_t kal_uygula(const kal_t *k, int32_t v0)
{
  return (int32_t)(((int64_t)v0 * k->kazanc) / 65536) + k->ofset;
}

/* (v01,g1) ve (v02,g2): kalibrasyonsuz okuma ve multimetre degeri */
int kal_hesapla(kal_t *k, int32_t v01, int32_t g1, int32_t v02, int32_t g2)
{
  int32_t dv = v02 - v01;
  int64_t kz;
  if (mutlak(dv) < 3000) return 0;             /* noktalar en az 0,3 V ayri olmali */
  kz = ((int64_t)(g2 - g1) * 65536) / dv;
  if (kz < 58982 || kz > 72090) return 0;      /* %10'dan buyuk duzeltme: olcum hatali */
  k->kazanc = (int32_t)kz;
  k->ofset = g1 - (int32_t)(((int64_t)v01 * kz) / 65536);
  return 1;
}

/* 10k NTC (3,3 V tarafinda) + 10k (GND tarafinda), B = 3950.
 * Tablo: -10 C'den baslayarak 10 C aralikla 12 bit ADC sayisi. */
int ntc_sicaklik(uint32_t ham, int32_t *t)
{
  static const uint16_t tab[] = { 600, 939, 1357, 1817, 2270, 2676, 3014, 3280, 3482, 3633, 3745, 3828, 3889 };
  const int n = (int)(sizeof tab / sizeof tab[0]);
  int i;
  if (ham < 40 || ham > 4055) return 0;        /* kopuk veya kisa devre */
  if (ham <= tab[0]) { *t = -100; return 1; }
  for (i = 1; i < n; i++)
    if (ham <= tab[i])
    {
      *t = -100 + 100 * (i - 1) + (int32_t)(100 * (ham - tab[i - 1])) / (tab[i] - tab[i - 1]);
      return 1;
    }
  *t = -100 + 100 * (n - 1);
  return 1;
}
