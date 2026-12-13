/* ina219.c - INA219 sont gerilimi okuma
 * Yapilandirma: PGA /8 (+-320 mV = +-3,2 A), 16 ornek ortalama (8,51 ms), yalniz sont, surekli.
 * Sont yazmaci 10 uV/adim; 0,1 ohm ile bir adim = 0,1 mA. Kalibrasyon yazmaci gerekmez. */
#include "ina219.h"
#include "i2c.h"

#define YAZMAC_AYAR  0x00
#define YAZMAC_SONT  0x01
#define AYAR         0x19E5
#define ZAMAN_ASIMI  3   /* ms */

uint8_t ina219_kur(uint16_t adres)
{
  uint8_t d[2] = { AYAR >> 8, AYAR & 0xFF };
  return HAL_I2C_Mem_Write(&hi2c1, adres, YAZMAC_AYAR, I2C_MEMADD_SIZE_8BIT, d, 2, ZAMAN_ASIMI) == HAL_OK;
}

uint8_t ina219_akim(uint16_t adres, int32_t *i_01ma)
{
  uint8_t d[2];
  if (HAL_I2C_Mem_Read(&hi2c1, adres, YAZMAC_SONT, I2C_MEMADD_SIZE_8BIT, d, 2, ZAMAN_ASIMI) != HAL_OK) return 0;
  *i_01ma = (int16_t)(((uint16_t)d[0] << 8) | d[1]);
  return 1;
}
