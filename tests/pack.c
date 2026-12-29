#include "voxel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint16_t image[160*120],depth[160*120];
static World w;
static uint16_t sample(void)
{
    w.faces[0]=(Quad){{0,0,4},2,8,8,ROCK,-1};
    w.count=1;
    w.groups=1;
    w.group[0]=(Group){{8,8,8},0,1};
    render(&w,(Camera){4,4,2,0,0},160,image,depth);
    return image[80+160*60];
}
int main(void)
{
    textures_init();
    assert(!textures_load("missing.mcp"));
    assert(textures_load("TERRAIN.MCP")>0);
    uint16_t c=sample();
    assert((c&0xf800) && !(c&0x7ff));
    const char *bad[]={"crc","short","long","version","repeat","index","id"};
    for (unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++) {
        assert(textures_load(bad[i])<0 && sample()==c);
    }
    daylight(80);
    assert(sample()!=c);
    daylight(255);
    assert(sample()==c);
    puts("SD material import, palette, atomic rejection and lighting OK");
}
