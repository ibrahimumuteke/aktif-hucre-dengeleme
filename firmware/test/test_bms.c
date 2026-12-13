/* test_bms.c - Karar ve koruma mantiginin PC testi (kart gerekmez)
 * Derleme: gcc -Wall -Wextra -I../Core/Inc test_bms.c ../Core/Src/bms.c -lm -o test_bms */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "bms.h"

static int gecen, kalan;
#define BEKLE(k) do { if (k) gecen++; else { kalan++; printf("KALDI satir %d: %s\n", __LINE__, #k); } } while (0)

static olcum_t olc(double ust, double alt)
{
  olcum_t o = {0};
  o.v_ust = (int32_t)lround(ust * 10000); o.v_alt = (int32_t)lround(alt * 10000);
  o.sicaklik = 250; o.ntc_gecerli = 1;
  return o;
}
static int kapali(const bms_t *b) { cikis_t c = bms_cikis(b); return !c.kopru && !c.pas_ust && !c.pas_alt; }
static bms_t dengelemede(mod_t m)
{
  bms_t b; olcum_t o = olc(4.10, 3.90);
  bms_baslat(&b); bms_mod_sec(&b, m); bms_komut_basla(&b); bms_olcum_isle(&b, &o, 1000);
  return b;
}

static void durumlar(void)
{
  bms_t b; olcum_t o = olc(4.10, 3.90);
  bms_baslat(&b);
  BEKLE(b.durum == DURUM_BEKLEME && kapali(&b));
  bms_olcum_isle(&b, &o, 10);                       /* izin yokken baslamaz */
  BEKLE(b.durum == DURUM_BEKLEME && kapali(&b));
  BEKLE(bms_komut_basla(&b) && kapali(&b));
  bms_olcum_isle(&b, &o, 1000);
  BEKLE(b.durum == DURUM_DENGELEME && bms_cikis(&b).kopru);
  BEKLE(!bms_mod_sec(&b, MOD_PASIF) && b.mod == MOD_AKTIF);   /* dengelemede mod degismez */
  o = olc(4.0151, 3.9850); bms_olcum_isle(&b, &o, 2000);      /* 30,1 mV: surer */
  BEKLE(b.durum == DURUM_DENGELEME);
  o = olc(4.0150, 3.9850); bms_olcum_isle(&b, &o, 3500);      /* 30,0 mV: durur */
  BEKLE(b.durum == DURUM_DURDURMA && kapali(&b) && bms_sure(&b, 9999) == 2500);
  o = olc(4.05, 3.95); bms_olcum_isle(&b, &o, 5000);          /* gevseme sonrasi kendiliginden baslamaz */
  BEKLE(b.durum == DURUM_DURDURMA && kapali(&b));
  BEKLE(bms_komut_basla(&b)); bms_olcum_isle(&b, &o, 6000);
  BEKLE(b.durum == DURUM_DENGELEME);
  bms_komut_dur(&b, 7000);
  BEKLE(b.durum == DURUM_DURDURMA && kapali(&b) && bms_sure(&b, 9999) == 1000);
  /* fark zaten kucukse hic baslamaz */
  bms_baslat(&b); bms_komut_basla(&b); o = olc(4.00, 3.98); bms_olcum_isle(&b, &o, 10);
  BEKLE(b.durum == DURUM_BEKLEME && kapali(&b));
}

static void pasif(void)
{
  bms_t b = dengelemede(MOD_PASIF); cikis_t c = bms_cikis(&b); olcum_t o;
  BEKLE(c.pas_ust && !c.pas_alt && !c.kopru);
  bms_baslat(&b); bms_mod_sec(&b, MOD_PASIF); bms_komut_basla(&b);
  o = olc(3.90, 4.10); bms_olcum_isle(&b, &o, 1); c = bms_cikis(&b);
  BEKLE(!c.pas_ust && c.pas_alt && !c.kopru);
}

static void korumalar(void)
{
  struct { double u, a; int32_t s; uint8_t ntc, doy; hata_t h; } d[] = {
    {4.24, 4.00, 250, 1, 0, HATA_ASIRI_GERILIM}, {4.00, 4.24, 250, 1, 0, HATA_ASIRI_GERILIM},
    {2.99, 3.50, 250, 1, 0, HATA_DUSUK_GERILIM}, {3.50, 2.99, 250, 1, 0, HATA_DUSUK_GERILIM},
    {4.10, 3.90, 601, 1, 0, HATA_ASIRI_SICAKLIK}, {4.10, 3.90, 0, 0, 0, HATA_NTC},
    {4.10, 3.90, 250, 1, 1, HATA_ASIRI_GERILIM}, {0.0, 0.0, 250, 1, 0, HATA_DUSUK_GERILIM} };
  unsigned i; int m;
  for (m = 0; m < 2; m++)
    for (i = 0; i < sizeof d / sizeof d[0]; i++)
    {
      bms_t b = dengelemede((mod_t)m); olcum_t o = olc(d[i].u, d[i].a), iyi = olc(4.10, 3.90);
      o.sicaklik = d[i].s; o.ntc_gecerli = d[i].ntc; o.adc_doygun = d[i].doy;
      bms_olcum_isle(&b, &o, 2000);
      BEKLE(b.durum == DURUM_HATA && b.hata == d[i].h && kapali(&b));
      bms_olcum_isle(&b, &iyi, 3000);                 /* olcum duzelse de hata kalir */
      BEKLE(b.durum == DURUM_HATA && kapali(&b) && !bms_komut_basla(&b));
      bms_komut_hata_sil(&b); bms_olcum_isle(&b, &iyi, 4000);   /* silinince izinsiz baslamaz */
      BEKLE(b.durum == DURUM_BEKLEME && b.hata == HATA_YOK && kapali(&b));
      BEKLE(bms_komut_basla(&b));
    }
  for (m = 0; m < 4; m++)
  {
    bms_t b = dengelemede(MOD_AKTIF);
    int32_t iu = m == 0 ? 10001 : m == 1 ? -10001 : 0, ia = m == 2 ? 10001 : m == 3 ? -10001 : 0;
    bms_akim_isle(&b, iu, ia, 1, 10, 1500);
    BEKLE(b.durum == DURUM_HATA && b.hata == HATA_ASIRI_AKIM && kapali(&b));
  }
  {
    bms_t b = dengelemede(MOD_AKTIF);
    bms_akim_isle(&b, 0, 0, 0, 10, 1); bms_akim_isle(&b, 0, 0, 0, 10, 2);
    BEKLE(b.durum == DURUM_DENGELEME);
    bms_akim_isle(&b, 0, 0, 1, 10, 3);                /* duzelince sayac sifirlanir */
    bms_akim_isle(&b, 0, 0, 0, 10, 4); bms_akim_isle(&b, 0, 0, 0, 10, 5);
    BEKLE(b.durum == DURUM_DENGELEME);
    bms_akim_isle(&b, 0, 0, 0, 10, 6);
    BEKLE(b.durum == DURUM_HATA && b.hata == HATA_INA219 && kapali(&b));
  }
}

static void donusumler(void)
{
  double vdda, v, t; kal_t k = KAL_BIRIM; int32_t x; int i;
  /* Besleme 3,20-3,40 V arasinda degisse de sonuc ayni kalmali */
  for (vdda = 3.20; vdda < 3.41; vdda += 0.05)
    for (v = 3.0; v < 4.15; v += 0.1)
    {
      uint32_t N = 64, ref = 0, mid = 0, stk = 0;
      ref = (uint32_t)lround(1.2 / vdda * 4095 * N);
      mid = (uint32_t)lround(v * 33 / 43 / vdda * 4095 * N);
      stk = (uint32_t)lround(2 * v * 20 / 53 / vdda * 4095 * N);
      BEKLE(fabs(adc_gerilim(mid, ref, MID_UST_K, MID_ALT_K) / 10000.0 - v) < 0.0005);
      BEKLE(fabs(adc_gerilim(stk, ref, STK_UST_K, STK_ALT_K) / 10000.0 - 2 * v) < 0.001);
    }
  BEKLE(adc_gerilim(100, 0, 10, 33) == 0);
  /* %1,3 kazanc ve 8 mV ofset hatasi iki noktayla duzelmeli */
  #define BOZ(g) ((int32_t)lround(((g) - 80) / 1.013))
  BEKLE(kal_hesapla(&k, BOZ(32000), 32000, BOZ(41000), 41000));
  for (i = 30000; i <= 42000; i += 500) BEKLE(abs(kal_uygula(&k, BOZ(i)) - i) <= 3);
  BEKLE(!kal_hesapla(&k, 40000, 40000, 41000, 41000));      /* noktalar cok yakin */
  BEKLE(!kal_hesapla(&k, 30000, 30000, 40000, 45000));      /* sacma kazanc */
  /* NTC: 0-90 C arasinda en fazla 1 C hata */
  for (t = 0; t <= 90; t += 1)
  {
    double r = 10000 * exp(3950 * (1 / (t + 273.15) - 1 / 298.15));
    BEKLE(ntc_sicaklik((uint32_t)lround(4095 * 10000 / (r + 10000)), &x) && fabs(x / 10.0 - t) < 1.0);
  }
  BEKLE(!ntc_sicaklik(0, &x) && !ntc_sicaklik(4095, &x));
}

/* Basit hucre modeli ile bastan sona dengeleme ve enerji hesabi */
static void uctan_uca(void)
{
  int yon, m;
  for (m = 0; m < 2; m++) for (yon = 0; yon < 2; yon++)
  {
    const double C = 50, R = 0.163;           /* 50 F'lik olceklenmis hucre */
    double v1 = yon ? 3.9 : 4.1, v2 = yon ? 4.1 : 3.9, e0 = .5 * C * (v1 * v1 + v2 * v2), net;
    bms_t b; uint32_t t = 0; int n = 0;
    bms_baslat(&b); bms_mod_sec(&b, (mod_t)m); bms_komut_basla(&b);
    while (n++ < 2000)
    {
      olcum_t o = olc(v1, v2); cikis_t c; int i;
      bms_olcum_isle(&b, &o, t); c = bms_cikis(&b);
      if (b.durum != DURUM_DENGELEME) break;
      BEKLE(c.kopru + c.pas_ust + c.pas_alt == 1);
      for (i = 0; i < 100; i++)
      {
        double i1, i2;
        if (c.kopru) { double il = (v1 - v2) / 2 / R; i1 = il / 2; i2 = -il / 2; if (il > 0) i2 *= .95; else i1 *= .95; }
        else { i1 = c.pas_ust ? v1 / 33 : 0; i2 = c.pas_alt ? v2 / 33 : 0; }
        bms_akim_isle(&b, (int32_t)lround(i1 * 10000), (int32_t)lround(i2 * 10000), 1, 10, t);
        v1 -= i1 * .01 / C; v2 -= i2 * .01 / C; t += 10;
      }
    }
    net = e0 - .5 * C * (v1 * v1 + v2 * v2);
    BEKLE(b.durum == DURUM_DURDURMA && kapali(&b) && fabs(v1 - v2) <= .0301);
    BEKLE(fabs((b.e_ust + b.e_alt) * 1e-11 - net) < .05 * net + .05);
    printf("  %s %s: %.0f s, kayip %.2f J (model %.2f J)\n", m ? "pasif" : "aktif", yon ? "alt->ust" : "ust->alt",
           bms_sure(&b, t) / 1000.0, (b.e_ust + b.e_alt) * 1e-11, net);
  }
}

int main(void)
{
  durumlar(); pasif(); korumalar(); donusumler(); uctan_uca();
  printf("gecen %d, kalan %d\n", gecen, kalan);
  return kalan != 0;
}
