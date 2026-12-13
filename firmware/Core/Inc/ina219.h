/* ina219.h - Hucre akimi olcumu (0,1 ohm sont) */
#ifndef INA219_H
#define INA219_H

#include "main.h"

#define INA219_UST  (0x40 << 1)   /* J6: ust hucre hatti */
#define INA219_ALT  (0x41 << 1)   /* J7: alt hucre hatti (A0 koprusu kapali) */

uint8_t ina219_kur(uint16_t adres);                      /* 1: basarili */
uint8_t ina219_akim(uint16_t adres, int32_t *i_01ma);    /* 0,1 mA; desarj + */

#endif /* INA219_H */
