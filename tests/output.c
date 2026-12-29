#include "output.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    static uint16_t src[160*120], row[322];
    for (int w=240;w<=320;w+=80) {
        row[0]=row[w+1]=0xcafe;
        for (int i=0;i<w*60;i++) src[i]=(uint16_t)(i*17);
        for (int y=0;y<240;y++) {
            output_row(row+1,src,w,y,0,0);
            for (int x=0;x<w;x++) {
                if (x>=w/2-5 && x<=w/2+5 && y>=115 && y<=125) continue;
                assert(row[x+1]==__builtin_bswap16(src[(y/2)*(w/2)+x/2]));
            }
            for (int mode=1;mode<=2;mode++) {
                output_row(row+1,NULL,w,y,mode,0);
                assert(row[0]==0xcafe && row[w+1]==0xcafe);
                assert(row[1]==65535 && row[w]==65535);
            }
        }
        output_row(row+1,NULL,w,50,1,0);
        assert(row[11]==0x00f8 && row[w/8+11]==0xe007 && row[w/4+11]==0x1f00);
    }
    puts("RGB565 / 2x / bounds OK");
}
