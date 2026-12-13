/* uygulama.c - Olcum, cikis surme, komut ve veri kaydi (donanim katmani)
 *
 * Komutlar (115200 baud, satir sonu Enter):
 *   B            basla (fark 30 mV'u asiyorsa dengeleme otomatik baslar)
 *   D            dur
 *   A / P        aktif / pasif dengeleme sec
 *   F25 / F50    anahtarlama frekansi (kHz)
 *   R            hatayi sil
 *   K1 orta paket   1. kalibrasyon noktasi, multimetre degerleri mV (ornek: K1 3200 6400)
 *   K2 orta paket   2. kalibrasyon noktasi; hesaplar ve kalici hafizaya yazar
 *   KS           kalibrasyonu sifirla
 *   ?            ayarlari goster
 */
#include "uygulama.h"
#include "main.h"
#include "adc.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "bms.h"
#include "ina219.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define OLCUM_ARALIGI_MS  1000   /* gerilim olcumu ve kayit araligi */
#define OTURMA_MS           20   /* anahtarlama durduktan sonra bekleme (suzgec: 1,25 ms) */
#define AKIM_ARALIGI_MS     10   /* akim korumasi ve enerji toplama araligi */
#define ORNEK_SAYISI        32

#define KAL_ADRES   0x0800FC00U  /* son 1 KB'lik flash sayfasi; baglayici dosyasinda ayrildi */
#define KAL_IMZA    0x324B414CU

typedef struct { uint32_t imza; kal_t orta, paket; uint32_t toplam; } kal_kayit_t;

static bms_t bms;
static kal_t kal_orta = KAL_BIRIM, kal_paket = KAL_BIRIM;
static volatile uint8_t adc_hazir;
static uint16_t adc[4];                 /* PA0 orta, PA1 paket, PA2 NTC, VREFINT */
static int32_t v0_orta, v0_paket;       /* kalibrasyonsuz son okuma */
static int32_t k1[4]; static uint8_t k1_var;
static uint16_t frekans_khz = 25;
static uint32_t t_olcum, t_akim;
static int32_t i_ust_top, i_alt_top, i_sayi;

static volatile char satir_rx[32]; static volatile uint8_t rx_n, rx_hazir; static uint8_t rx_bayt;

/* ---------------- Cikislar ---------------- */

void cikislari_kapat(void)
{
  HAL_GPIO_WritePin(IR_SD_GPIO_Port, IR_SD_Pin, GPIO_PIN_RESET);      /* IR2104: iki cikis da kapali */
  HAL_GPIO_WritePin(PAS_ALT_GPIO_Port, PAS_ALT_Pin|PAS_UST_Pin, GPIO_PIN_RESET);
}

static void kopru_ac(void)
{
  if (HAL_GPIO_ReadPin(IR_SD_GPIO_Port, IR_SD_Pin) == GPIO_PIN_SET) return;
  /* IN = 0 iken ac: once alt MOSFET iletime girer ve bootstrap kondansatoru dolar */
  __disable_irq();
  while (__HAL_TIM_GET_COUNTER(&htim1) <= __HAL_TIM_GET_COMPARE(&htim1, TIM_CHANNEL_1)) { }
  HAL_GPIO_WritePin(IR_SD_GPIO_Port, IR_SD_Pin, GPIO_PIN_SET);
  __enable_irq();
}

static void cikislari_uygula(void)
{
  cikis_t c = bms_cikis(&bms);
  if (c.kopru)
  {
    HAL_GPIO_WritePin(PAS_ALT_GPIO_Port, PAS_ALT_Pin|PAS_UST_Pin, GPIO_PIN_RESET);
    kopru_ac();
  }
  else
  {
    HAL_GPIO_WritePin(IR_SD_GPIO_Port, IR_SD_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PAS_UST_GPIO_Port, PAS_UST_Pin, c.pas_ust ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PAS_ALT_GPIO_Port, PAS_ALT_Pin, c.pas_alt ? GPIO_PIN_SET : GPIO_PIN_RESET);
  }
}

static void frekans_ayarla(uint16_t khz)
{
  uint32_t periyot = 72000U / khz;
  __HAL_TIM_SET_AUTORELOAD(&htim1, periyot - 1);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, periyot / 2);          /* %50 doluluk */
  frekans_khz = khz;
}

/* ---------------- Yazdirma ---------------- */

static void yaz(const char *s) { HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 50); }

/* Onda bir birimli tamsayiyi "12.3" bicimine cevirir */
static char *ondalik(char *p, int32_t x)
{
  uint32_t a = (uint32_t)(x < 0 ? -x : x);
  sprintf(p, "%s%lu.%lu", x < 0 ? "-" : "", (unsigned long)(a / 10), (unsigned long)(a % 10));
  return p;
}

static void baslik_yaz(void)
{
  yaz("zaman_ms,durum,mod,frekans_kHz,V_ust_mV,V_alt_mV,fark_mV,I_ust_mA,I_alt_mA,sicaklik_C,E_ust_mJ,E_alt_mJ,sure_ms,hata\r\n");
}

static void kayit_yaz(uint32_t simdi)
{
  char s[176], a[6][14];
  int32_t n = i_sayi ? i_sayi : 1;
  snprintf(s, sizeof s, "%lu,%s,%s,%u,%s,%s,%s,%s,%s,%s,%ld,%ld,%lu,%s\r\n",
           (unsigned long)simdi, bms_durum_adi(bms.durum), bms.mod == MOD_AKTIF ? "AKTIF" : "PASIF", frekans_khz,
           ondalik(a[0], bms.son.v_ust), ondalik(a[1], bms.son.v_alt), ondalik(a[2], bms.son.v_ust - bms.son.v_alt),
           ondalik(a[3], i_ust_top / n), ondalik(a[4], i_alt_top / n), ondalik(a[5], bms.son.sicaklik),
           (long)(bms.e_ust / 100000000), (long)(bms.e_alt / 100000000),
           (unsigned long)bms_sure(&bms, simdi), bms_hata_adi(bms.hata));
  yaz(s);
}

/* ---------------- Kalibrasyon kaydi ---------------- */

static uint32_t kal_toplam(const kal_kayit_t *k)
{
  return k->imza ^ (uint32_t)k->orta.kazanc ^ ((uint32_t)k->orta.ofset << 1) ^ ((uint32_t)k->paket.kazanc << 2) ^ ((uint32_t)k->paket.ofset << 3) ^ 0xA5A5A5A5U;
}

static void kal_oku(void)
{
  const kal_kayit_t *k = (const kal_kayit_t *)KAL_ADRES;
  if (k->imza == KAL_IMZA && k->toplam == kal_toplam(k)) { kal_orta = k->orta; kal_paket = k->paket; }
}

static uint8_t kal_yaz(void)
{
  kal_kayit_t k = { KAL_IMZA, kal_orta, kal_paket, 0 };
  FLASH_EraseInitTypeDef e = {0};
  uint32_t hata = 0, i, w[sizeof k / 4];
  HAL_StatusTypeDef r;
  k.toplam = kal_toplam(&k);
  memcpy(w, &k, sizeof k);
  e.TypeErase = FLASH_TYPEERASE_PAGES; e.PageAddress = KAL_ADRES; e.NbPages = 1;
  HAL_FLASH_Unlock();
  r = HAL_FLASHEx_Erase(&e, &hata);
  for (i = 0; i < sizeof k / 4 && r == HAL_OK; i++) r = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, KAL_ADRES + 4 * i, w[i]);
  HAL_FLASH_Lock();
  return r == HAL_OK && memcmp((const void *)KAL_ADRES, &k, sizeof k) == 0;
}

/* ---------------- Olcum ---------------- */

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) { if (hadc->Instance == ADC1) adc_hazir = 1; }

/* Cikislar kapaliyken cagrilir. 1: basarili */
static uint8_t adc_topla(uint32_t t[4])
{
  int i, k;
  t[0] = t[1] = t[2] = t[3] = 0;
  for (i = 0; i < ORNEK_SAYISI; i++)
  {
    uint32_t t0 = HAL_GetTick();
    adc_hazir = 0;
    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc, 4) != HAL_OK) return 0;
    while (!adc_hazir) if (HAL_GetTick() - t0 > 5) { HAL_ADC_Stop_DMA(&hadc1); return 0; }
    HAL_ADC_Stop_DMA(&hadc1);
    for (k = 0; k < 4; k++) t[k] += adc[k];
  }
  return 1;
}

static void akim_oku(uint32_t simdi);

static void olcum_yap(void)
{
  uint32_t t[4], simdi;
  olcum_t o = {0};

  if (bms.durum == DURUM_DENGELEME) akim_oku(HAL_GetTick());   /* kapanmadan onceki son aralik */
  cikislari_kapat();
  HAL_Delay(OTURMA_MS);
  if (adc_topla(t))
  {
    v0_orta  = adc_gerilim(t[0], t[3], MID_UST_K, MID_ALT_K);
    v0_paket = adc_gerilim(t[1], t[3], STK_UST_K, STK_ALT_K);
    o.v_alt = kal_uygula(&kal_orta, v0_orta);
    o.v_ust = kal_uygula(&kal_paket, v0_paket) - o.v_alt;
    o.adc_doygun = t[0] / ORNEK_SAYISI > ADC_DOYGUN || t[1] / ORNEK_SAYISI > ADC_DOYGUN;
    o.ntc_gecerli = (uint8_t)ntc_sicaklik(t[2] / ORNEK_SAYISI, &o.sicaklik);
  }                                     /* ADC okunamazsa gerilim 0 kalir: DUSUK_GERILIM hatasi */
  simdi = HAL_GetTick();
  bms_olcum_isle(&bms, &o, simdi);
  cikislari_uygula();
  t_akim = HAL_GetTick();
}

static void akim_oku(uint32_t simdi)
{
  int32_t iu = 0, ia = 0;
  uint8_t ok = ina219_akim(INA219_UST, &iu) && ina219_akim(INA219_ALT, &ia);
  if (ok) { i_ust_top += iu; i_alt_top += ia; i_sayi++; }
  bms_akim_isle(&bms, iu, ia, ok, simdi - t_akim, simdi);
  if (bms.durum == DURUM_HATA) cikislari_kapat();
  t_akim = simdi;
}

/* ---------------- Komutlar ---------------- */

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h)
{
  if (h->Instance != USART1) return;
  if (!rx_hazir)
  {
    if (rx_bayt == '\r' || rx_bayt == '\n') { if (rx_n) { satir_rx[rx_n] = 0; rx_hazir = 1; } }
    else if (rx_n < sizeof satir_rx - 1) satir_rx[rx_n++] = (char)rx_bayt;
  }
  HAL_UART_Receive_IT(&huart1, &rx_bayt, 1);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *h)
{
  if (h->Instance == USART1) HAL_UART_Receive_IT(&huart1, &rx_bayt, 1);
}

static uint8_t kal_komutu(const char *s)
{
  char *son; long orta, paket; kal_t a, b;
  if (bms.durum == DURUM_DENGELEME) return 0;
  if (s[1] == 'S') { const kal_t u = KAL_BIRIM; kal_orta = kal_paket = u; k1_var = 0; return kal_yaz(); }
  orta = strtol(s + 2, &son, 10); paket = strtol(son, NULL, 10);
  if (orta < 2500 || orta > 4300 || paket < 5000 || paket > 8600) return 0;
  if (s[1] == '1') { k1[0] = v0_orta; k1[1] = orta * 10; k1[2] = v0_paket; k1[3] = paket * 10; k1_var = 1; return 1; }
  if (s[1] != '2' || !k1_var) return 0;
  if (!kal_hesapla(&a, k1[0], k1[1], v0_orta, orta * 10) || !kal_hesapla(&b, k1[2], k1[3], v0_paket, paket * 10)) return 0;
  kal_orta = a; kal_paket = b;
  return kal_yaz();
}

static void komut_isle(void)
{
  char s[32], m[96]; uint8_t i, ok = 1;
  if (!rx_hazir) return;
  for (i = 0; i < sizeof s - 1 && satir_rx[i]; i++) s[i] = satir_rx[i] >= 'a' && satir_rx[i] <= 'z' ? satir_rx[i] - 32 : satir_rx[i];
  s[i] = 0; rx_n = 0; rx_hazir = 0;

  switch (s[0])
  {
    case 'B':
      if (bms.durum == DURUM_DENGELEME) { ok = 0; break; }
      HAL_I2C_DeInit(&hi2c1); MX_I2C1_Init();          /* takilmis I2C hattini temizle */
      ok = ina219_kur(INA219_UST) && ina219_kur(INA219_ALT);
      if (ok) ok = (uint8_t)bms_komut_basla(&bms);
      else yaz("# INA219 bulunamadi\r\n");
      if (ok) baslik_yaz();
      break;
    case 'D': bms_komut_dur(&bms, HAL_GetTick()); cikislari_uygula(); break;
    case 'A': ok = (uint8_t)bms_mod_sec(&bms, MOD_AKTIF); break;
    case 'P': ok = (uint8_t)bms_mod_sec(&bms, MOD_PASIF); break;
    case 'R': bms_komut_hata_sil(&bms); break;
    case 'F':
      ok = bms.durum != DURUM_DENGELEME && (!strcmp(s, "F25") || !strcmp(s, "F50"));
      if (ok) frekans_ayarla(s[1] == '2' ? 25 : 50);
      break;
    case 'K': ok = kal_komutu(s); break;
    case '?':
      snprintf(m, sizeof m, "# esik 30 mV, %u kHz, kalibrasyon orta %ld/%ld paket %ld/%ld\r\n", frekans_khz,
               (long)kal_orta.kazanc, (long)kal_orta.ofset, (long)kal_paket.kazanc, (long)kal_paket.ofset);
      yaz(m); break;
    default: ok = 0; break;
  }
  snprintf(m, sizeof m, "# %s %s\r\n", s, ok ? "TAMAM" : "REDDEDILDI");
  yaz(m);
}

/* ---------------- Ana akis ---------------- */

void uygulama_baslat(void)
{
  cikislari_kapat();
  bms_baslat(&bms);
  kal_oku();
  HAL_ADCEx_Calibration_Start(&hadc1);
  frekans_ayarla(25);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);   /* PWM surekli uretilir; kopruyu SD acar/kapatir */
  ina219_kur(INA219_UST); ina219_kur(INA219_ALT);
  HAL_UART_Receive_IT(&huart1, &rx_bayt, 1);
  yaz("# 2S hucre dengeleme v1.1 - komutlar: B D A P F25 F50 R K1 K2 KS ?\r\n");
  baslik_yaz();

  /* Yazilim takilirsa 2 sn icinde sifirla (sifirlamada R10 direnci kopruyu kapali tutar) */
  __HAL_DBGMCU_FREEZE_IWDG();
  IWDG->KR = 0x5555; IWDG->PR = IWDG_PR_PR_2; IWDG->RLR = 1250; IWDG->KR = 0xCCCC;
  t_olcum = HAL_GetTick() - OLCUM_ARALIGI_MS;
}

void uygulama_dongu(void)
{
  uint32_t simdi = HAL_GetTick();
  IWDG->KR = 0xAAAA;
  komut_isle();

  if (simdi - t_olcum >= OLCUM_ARALIGI_MS)
  {
    t_olcum = simdi;
    olcum_yap();
    kayit_yaz(simdi);
    i_ust_top = i_alt_top = i_sayi = 0;
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
  }
  else if (simdi - t_akim >= AKIM_ARALIGI_MS)
  {
    akim_oku(simdi);
    if (bms.durum == DURUM_HATA && simdi / 100 != (simdi - AKIM_ARALIGI_MS) / 100) HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
  }
}
