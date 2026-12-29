#pragma once
#include <stdint.h>
#include "sdkconfig.h"

#ifdef CONFIG_MC_LANDSCAPE
#define LCD_W 320
#else
#define LCD_W 240
#endif
#define LCD_H 240

void lcd_init(void);
void lcd_present(const uint16_t *pixels, unsigned pattern, unsigned frame);
