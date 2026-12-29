#include "output.h"
#include <stdlib.h>

static uint16_t diagnostic(int x, int y, int w, unsigned mode, unsigned frame)
{
    // A single pixel outline, RGB bars and four different corner labels.
    static const uint16_t bars[] = {0xf800,0x07e0,0x001f,0xffe0,0x07ff,0xf81f,0xffff,0};
    static const uint8_t numbers[4][5] = {
        {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1}
    };
    if (!x || !y || x == w-1 || y == 239) return 0xffff;
    int right = x >= w-32, bottom = y >= 208;
    int u = x - (right ? w-22 : 10), v = y - (bottom ? 210 : 10);
    if ((right || x<32) && (bottom || y<32)) {
        if (u>=0 && u<12 && v>=0 && v<20 &&
            (numbers[2*bottom+right][v/4] & (4 >> (u/4)))) return 0xffff;
        return 0;
    }
    if (mode == 2) return (((x+frame*3)/16) ^ (y/16)) & 1 ? 0xffff : 0x1082;
    int d = abs(x-w/2);
    if ((y>=96 && y<=141 && d<=2) || (y>=86 && y<106 && d<=y-86))
        return 0xffff;
    if (y>=80 && y<160) return 0x1082;
    return bars[x*8/w];
}

void output_row(uint16_t *dst, const uint16_t *src, int width, int y,
                unsigned pattern, unsigned frame)
{
    if (pattern && pattern!=3) {
        for (int x=0; x<width; ++x)
            dst[x]=__builtin_bswap16(diagnostic(x,y,width,pattern,frame));
        return;
    }
    src += (y/2)*(width/2);
    for (int i=0; i<width/2; ++i) {
        uint16_t c=__builtin_bswap16(src[i]);
        dst[i*2]=dst[i*2+1]=c;
    }
    if (pattern==3) return;
    int dy=abs(y-120);
    if (dy<=5) {
        for (int dx=-5; dx<=5; ++dx)
            if ((!dx && dy>=2) || (!dy && abs(dx)>=2))
                dst[width/2+dx]^=0xffff;
    }
}
