#pragma once
#include <stdint.h>

// One physical row in SPI byte order. Source is half-sized, native RGB565.
void output_row(uint16_t *dst, const uint16_t *src, int width, int y,
                unsigned pattern, unsigned frame);
