#include "survival.h"
#include <stdlib.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static World w,stage;
static Frontier f;
static Survival s;
static uint16_t rgb[MAX_W*VIEW_H], depth[MAX_W*VIEW_H];

static void transactions(void)
{
    assert(survival_open(&f,&s,731,"."));
    Player p={.pos={32.5f,10,32.5f},.pitch=-1.5707963f};
    w.block[32][32][7]=ROCK;
    assert(mesh_build(&w));
    s.pack.qty[BRICK]=2;
    s.pack.qty[TORCH_ITEM]=4;
    assert(!survival_edit(&f,&s,&w,&stage,-32,-32,&p,true,SLAB));
    assert(stage.block[32][32][8]==SLAB);
    assert(!survival_edit(&f,&s,&stage,&w,-32,-32,&p,true,SLAB));
    assert(w.block[32][32][8]==DOUBLE_SLAB && !w.block[32][32][9]);
    assert(survival_open(&f,&s,731,".") && !s.pack.qty[BRICK]);
    assert(s.pack.qty[TORCH_ITEM]==4 && f.log[1].mat==DOUBLE_SLAB);
    // Replay the same two placements with the v2 layout and checksum.
    FILE *fp=fopen(f.path,"r+b");
    assert(fp);
    for (int record=0;record<2;record++) {
        uint8_t b[64];
        assert(!fseek(fp,record*64,SEEK_SET) && fread(b,1,64,fp)==64);
        b[3]=2;
        b[53]=b[54]=0;
        uint32_t crc=~0u;
        for (int i=0;i<60;i++) {
            crc^=b[i];
            for (int j=0;j<8;j++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
        }
        for (int i=0;i<4;i++) b[60+i]=(~crc)>>(8*i);
        assert(!fseek(fp,record*64,SEEK_SET) && fwrite(b,1,64,fp)==64);
    }
    assert(!fclose(fp));
    assert(survival_open(&f,&s,731,".") && s.seq==2 && !s.pack.qty[TORCH_ITEM]);
    s.pack.qty[TORCH_ITEM]=4;
    p.pos[1]=11;
    assert(!survival_edit(&f,&s,&w,&stage,-32,-32,&p,false,AIR));
    assert(survival_open(&f,&s,731,".") && s.amounts[0]==2);
    s.pack.qty[BRICK]=STACK-1;
    assert(survival_action(&f,&s,(Menu){PICKUP,0})==FULL);
    s.pack.qty[BRICK]=0;
    assert(!survival_action(&f,&s,(Menu){PICKUP,0}));
    assert(survival_open(&f,&s,731,".") && s.pack.qty[BRICK]==2);
    assert(!survival_edit(&f,&s,&stage,&w,-32,-32,&p,true,TORCH));
    assert(survival_open(&f,&s,731,".") && s.pack.qty[TORCH_ITEM]==3);
}

static void lights(void)
{
    memset(&w,0,sizeof(w));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) w.block[z][x][10]=ROCK;
    w.block[15][15][6]=TORCH;
    assert(mesh_build(&w) && w.roof[15][15]==11 && w.local[16][16][6]==6);
    Hit h;
    Camera c={15.5f,6.5f,13,0,0};
    assert(pick(&w,c,5,&h) && h.material==TORCH);
    c.x=15.1f;
    assert(!pick(&w,c,5,&h));
    for (int z=0;z<SZ;z++) for (int y=0;y<SY;y++) w.block[z][16][y]=ROCK;
    assert(mesh_build(&w) && !w.local[15][17][6]);
    memcpy(stage.block,w.block,sizeof(w.block));
    stage.block[15][15][6]=AIR;
    assert(mesh_update(&stage,&w,(int[]){15,6,15}) && !stage.has_lights);
    memcpy(w.block,stage.block,sizeof(w.block));
    assert(mesh_build(&w) && w.count==stage.count);
    assert(!memcmp(w.shade,stage.shade,w.count));
    assert(frontier_open(&f,23,NULL));
    assert(frontier_append(&f,(Change){0,0,45,ROCK}));
    assert(frontier_window(&f,&w,-32,0,-32) && w.above[32][32]);
    assert(frontier_append(&f,(Change){0,0,45,AIR}));
    assert(frontier_window(&f,&w,-32,0,-32) && !w.above[32][32]);
}

int main(void)
{
    transactions();
    lights();
    BuildBar bar,restored;
    build_defaults(&bar);
    bar.slot=6;
    assert(build_assign(&bar,DOUBLE_SLAB) && bar.blocks[6]==SLAB);
    assert(build_save(&bar,"BUILD.BAR") && build_load(&restored,"BUILD.BAR"));
    assert(!memcmp(&bar,&restored,sizeof(bar)));
    FILE *fp=fopen("BUILD.BAR","r+b");
    assert(fp && !fseek(fp,6,SEEK_SET) && fputc(255,fp)==255 && !fclose(fp));
    assert(!build_load(&restored,"BUILD.BAR"));
    textures_init();
    for (int width=120;width<=160;width+=40) {
        render(&w,(Camera){32,16,32,0,0},width,rgb,depth);
        for (int i=0;i<build_count();i++) build_ui(rgb,width,&bar,i);
    }
    puts("Double slab replay, pickup limits, torch occlusion, distant roof and creative bar OK");
}
