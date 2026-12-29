#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Frontier f;
static World a,b;
int main(void)
{
    for (int y=-64;y<=288;y+=32) {
        assert(frontier_open(&f,723,".") && f.count==4);
        assert(frontier_window(&f,&a,-32,y,-32));
        assert(frontier_open(&f,723,"export") && f.count==3);
        assert(frontier_window(&f,&b,-32,y,-32));
        assert(!memcmp(a.block,b.block,sizeof(a.block)));
        assert(!memcmp(a.above,b.above,sizeof(a.above)));
        assert(!memcmp(a.local,b.local,sizeof(a.local)));
    }
    assert(frontier_append(&f,(Change){-1,0,319,AIR}));
    assert(frontier_open(&f,723,"export") && f.count==4);
    assert(frontier_window(&f,&b,-32,288,-32) && b.block[32][31][31]==AIR);
    puts("Export replay over all 384 layers and append OK");
}
