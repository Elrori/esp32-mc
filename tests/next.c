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
    assert(!survival_edit(&f,&s,&w,&stage,-32,-32,&p,true,SLAB));
    assert(stage.block[32][32][8]==SLAB);
    // Replay the first slab placement with the v2 layout and checksum.
    FILE *fp=fopen(f.path,"r+b");
    assert(fp);
    {
        uint8_t b[64];
        assert(!fseek(fp,0,SEEK_SET) && fread(b,1,64,fp)==64);
        b[3]=2;
        b[53]=b[54]=0;
        uint32_t crc=~0u;
        for (int i=0;i<60;i++) {
            crc^=b[i];
            for (int j=0;j<8;j++) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
        }
        for (int i=0;i<4;i++) b[60+i]=(~crc)>>(8*i);
        assert(!fseek(fp,0,SEEK_SET) && fwrite(b,1,64,fp)==64);
    }
    assert(!fclose(fp));
    assert(survival_open(&f,&s,731,".") && s.seq==1 && s.pack.qty[BRICK]==1 && !s.pack.qty[TORCH_ITEM]);
    s.pack.qty[LOG]=s.pack.qty[FRUIT]=1;
    assert(!pack_action(&s.pack,(Menu){MAKE,4}));
    assert(!s.pack.qty[LOG] && !s.pack.qty[FRUIT] && s.pack.qty[TORCH_ITEM]==4);
    assert(!survival_edit(&f,&s,&stage,&w,-32,-32,&p,true,SLAB));
    assert(w.block[32][32][8]==DOUBLE_SLAB && !w.block[32][32][9]);
    assert(survival_open(&f,&s,731,".") && !s.pack.qty[BRICK]);
    assert(s.pack.qty[TORCH_ITEM]==4 && f.log[1].mat==DOUBLE_SLAB);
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
    p.pos[1]=9;
    assert(!survival_edit(&f,&s,&w,&stage,-32,-32,&p,false,AIR));
    assert(survival_open(&f,&s,731,".") && s.pack.qty[TORCH_ITEM]==4);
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

static float coast(int material)
{
    memset(&w,0,sizeof(w));
    for (int z=0;z<SZ;z++) w.block[z][32][0]=material;
    Player p={.pos={32.5f,1,20.5f},.grounded=true,.speed={0,0,4}};
    for (int tick=0;tick<20;tick++) player_step(&w,&p,(Motion){0});
    return p.pos[2]-20.5f;
}

static void effects(void)
{
    float stone=coast(ROCK),sand=coast(SAND),snow=coast(SNOW);
    assert(sand<stone && stone<snow);
    printf("Coast at 4 blocks/s over 20 ticks: sand %.3f stone %.3f snow %.3f\n",sand,stone,snow);
    static uint16_t before[MAX_W*VIEW_H];
    Camera c={32.5f,6.5f,13,0,0};
    for (int width=120;width<=160;width+=40) {
        memset(&w,0,sizeof(w));
        w.block[16][32][6]=PINE;
        w.block[17][32][6]=ROCK;
        assert(mesh_build(&w));
        render(&w,c,width,rgb,depth);
        int front=0,back=0;
        for (int y=50;y<70;y++) for (int x=width/2-10;x<width/2+10;x++) {
            int z=depth[y*width+x];
            front+=abs(z-4000)<=1;
            back+=abs(z-3000)<=1;
        }
        assert(front && back && front+back==400);
        w.block[16][32][6]=WATER;
        assert(mesh_build(&w));
        water_tick(0);
        render(&w,c,width,before,depth);
        water_tick(1);
        render(&w,c,width,rgb,depth);
        assert(memcmp(before,rgb,width*VIEW_H*sizeof(*rgb)));
        water_tick(16);
        render(&w,c,width,rgb,depth);
        assert(!memcmp(before,rgb,width*VIEW_H*sizeof(*rgb)));
    }
}

// Identical geometry for the 0/1/64 light samples except for the torches.
static void light_stress(void)
{
    memset(&w,0,sizeof(w));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++)
        w.block[z][x][14]=w.block[z][x][21]=ROCK;
    for (int n=0;n<=64;n++) {
        if (n) w.block[7+(n-1)/8*8][7+(n-1)%8*8][15]=TORCH;
        if (n!=0 && n!=1 && n!=64) continue;
        assert(mesh_build(&w));
        unsigned peak=0;
        for (int i=0;i<32;i++) {
            Stats stats=render(&w,(Camera){32,16.6f,32,.19635f*i,-.22f},160,rgb,depth);
            if (stats.submitted>peak) peak=stats.submitted;
        }
        printf("Torches=%d quads=%u peak=%u\n",n,w.count,peak);
    }
    unsigned compact=w.count;
    video_set((Video){.light=LIGHT_HIGH});
    assert(mesh_build(&w) && compact<w.count && !w.compact);
    printf("Dense room full=%u compact=%u\n",w.count,compact);
    video_set((Video){.light=LIGHT_AUTO});
    assert(mesh_build(&w) && w.compact);
    // Alternate removal and replacement at section corners with overlapping light.
    for (int i=0;i<16;i++) {
        int x=15+16*((i/2)%3),z=15+16*(i/6);
        memcpy(stage.block,w.block,sizeof(w.block));
        stage.block[z][x][15]=i%2?TORCH:AIR;
        assert(mesh_update(&stage,&w,(int[]){x,15,z}));
        memcpy(w.block,stage.block,sizeof(w.block));
        assert(mesh_build(&w) && w.count==stage.count);
        assert(!memcmp(stage.local,w.local,sizeof(w.local)));
    assert(!memcmp(stage.sky,w.sky,sizeof(w.sky)));
        assert(!memcmp(stage.shade,w.shade,w.count));
        assert(!memcmp(stage.faces,w.faces,w.count*sizeof(Quad)));
    }
}

static void high_id(void)
{
    assert(frontier_open(&f,723,"."));
    assert(frontier_append(&f,(Change){-1,0,319,ROCK}));
    assert(frontier_append(&f,(Change){-1,0,319,ICE}));
    assert(frontier_append(&f,(Change){1,-1,-63,ICE}));
    assert(frontier_append(&f,(Change){0,0,318,TORCH}));
    assert(frontier_open(&f,723,".") && f.count==4);
    assert(frontier_window(&f,&w,-32,288,-32));
    assert(w.block[32][31][31]==ICE && w.block[32][32][30]==TORCH);
    assert(frontier_window(&f,&w,-32,-64,-32) && w.block[31][33][1]==ICE);
    held_block(rgb,120,ICE,0);
    assert(coast(ICE)>coast(SNOW));
}

static void check_edit(int x,int y,int z,int m)
{
    memcpy(stage.block,w.block,sizeof(w.block));
    stage.block[z][x][y]=m;
    assert(mesh_update(&stage,&w,(int[]){x,y,z}));
    w.block[z][x][y]=m;
    assert(mesh_build(&w) && w.count==stage.count && w.has_lights==stage.has_lights);
    assert(!memcmp(stage.local,w.local,sizeof(w.local)));
    assert(!memcmp(stage.sky,w.sky,sizeof(w.sky)));
    assert(!memcmp(stage.shade,w.shade,w.count));
    assert(!memcmp(stage.faces,w.faces,w.count*sizeof(Quad)));
}

static unsigned sample(void)
{
    static uint32_t state=35;
    state=1664525u*state+1013904223u;
    return state>>8;
}

static void stress_edits(void)
{
    static const uint8_t changes[]={AIR,ROCK,TORCH,ICE,SLAB,PINE,AIR};
    memset(&w,0,sizeof(w));
    for (int i=0;i<48;i++) {
        int x=sample()%20,y=sample()%20,z=sample()%20;
        w.block[z][x][y]=TORCH;
    }
    assert(mesh_build(&w));
    for (int i=0;i<500;i++) {
        int x=sample()%20,y=sample()%20,z=sample()%20;
        check_edit(x,y,z,changes[sample()%sizeof(changes)]);
    }
    puts("500 mixed edits match full relighting and remeshing");
}

static void seams(void)
{
    memset(&w,0,sizeof(w));
    for (int i=0;i<31;i++) w.block[0][i][15]=TORCH;
    assert(mesh_build(&w) && !w.compact);
    check_edit(16,16,1,TORCH);
    assert(w.compact);
    check_edit(16,16,1,AIR);
    assert(!w.compact);
    check_edit(15,16,0,ROCK);
    check_edit(15,16,0,AIR);
    check_edit(0,15,0,AIR);
    check_edit(0,15,0,TORCH);
    check_edit(0,15,0,ROCK);
    check_edit(63,31,63,TORCH);
    check_edit(63,31,63,AIR);
}

int main(void)
{
    transactions();
    lights();
    BuildBar bar,restored;
    build_defaults(&bar);
    bar.slot=6;
    assert(build_assign(&bar,DOUBLE_SLAB) && bar.blocks[6]==SLAB);
    assert(build_assign(&bar,ICE));
    assert(build_save(&bar,"BUILD.BAR") && build_load(&restored,"BUILD.BAR"));
    assert(!memcmp(&bar,&restored,sizeof(bar)));
    FILE *fp=fopen("BUILD.BAR","r+b");
    assert(fp && !fseek(fp,6,SEEK_SET) && fputc(255,fp)==255 && !fclose(fp));
    assert(!build_load(&restored,"BUILD.BAR"));
    textures_init();
    effects();
    high_id();
    video_set((Video){.light=LIGHT_AUTO});
    seams();
    stress_edits();
    light_stress();
    for (int width=120;width<=160;width+=40) {
        render(&w,(Camera){32,16,32,0,0},width,rgb,depth);
        for (int i=0;i<build_count();i++) build_ui(rgb,width,&bar,i);
    }
    puts("Double slab replay, pickup limits, torch occlusion, distant roof and creative bar OK");
}
