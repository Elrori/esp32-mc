#include "frontier.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static World pair[2];
static Frontier f;
int main(void) {
    int peak=0,low=MAX_QUADS;
    for (int j=0;j<4;j++) {
        assert(frontier_open(&f,(unsigned[]){0,731,2147483647,42}[j],NULL));
        int x=-32,z=-32;
        for (int i=0;i<=64;i++) {
            int dx=0,dz=0;
            if (i) {
                int side=(i-1)/16;
                dx=side==0?16:side==2?-16:0;
                dz=side==1?16:side==3?-16:0;
            }
            x+=dx; z+=dz;
            World *w=&pair[i%2],*p=&pair[1-i%2];
            assert(frontier_load(&f,w,x,z));
            if (w->count>peak) peak=w->count;
            if (w->count<low) low=w->count;
            if (!i) continue;
            for(int u=0;u<SX;u++) for(int v=0;v<SZ;v++) {
                if ((unsigned)(u+dx)>=SX || (unsigned)(v+dz)>=SZ) continue;
                assert(!memcmp(p->block[v+dz][u+dx],w->block[v][u],SY));
            }
        }
    }
    printf("256 transitions, min=%d peak=%d\n",low,peak);
}
