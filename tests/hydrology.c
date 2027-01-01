#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static World a,b,*src,*dst;
static Frontier f;
static Survival game;
static uint16_t rgb[MAX_W*VIEW_H],depth[MAX_W*VIEW_H],copy[MAX_W*VIEW_H];

static void capture(int times)
{
#ifdef PREVIEW
    static int frame;
    while (times--) {
        char path[64];
        snprintf(path,sizeof(path),"frame-%03d.ppm",frame);
        water_tick(frame++);
        render(src,(Camera){16.5f,12.4f,4.5f,0,-.34f},160,rgb,depth);
        FILE *fp=fopen(path,"wb");
        assert(fp);
        fprintf(fp,"P6\n320 240\n255\n");
        for (int y=0;y<240;y++) for (int x=0;x<320;x++) {
            int v=rgb[y/2*160+x/2];
            fputc((v>>11)*255/31,fp); fputc(((v>>5)&63)*255/63,fp); fputc((v&31)*255/31,fp);
        }
        assert(!fclose(fp));
    }
#else
    (void)times;
#endif
}

static void tick(void)
{
    int n=flow_step(&f,NULL,src,dst,NULL,flow_pending(&f));
    assert(n>=0 && n<=SPONGE_LIMIT+1);
    if (n) { World *tmp=src;src=dst;dst=tmp; }
}

static void animate(void)
{
    capture(3);
    for (int i=0;i<100 && flow_pending(&f);i++) { tick(); capture(1); }
    assert(!flow_pending(&f) && !f.flow.stopped);
    capture(4);
}

static void settle(void)
{
    for (int i=0;flow_pending(&f) && i<100;i++) tick();
    assert(!flow_pending(&f) && !f.flow.stopped);
}

static void flat(void)
{
    memset(&a,0,sizeof(a));
    assert(frontier_open(&f,950,NULL));
    src=&a;dst=&b;
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        a.block[z][x][8]=GRASS;
        a.block[z][x][5]=ROCK;
    }
    a.block[16][14][9]=WATER;
}

static void start(void)
{
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
}

static void routes(void)
{
    flat();
    a.block[16][17][8]=AIR;
    start(); tick();
    assert(src->block[16][15][9]==WATER && !src->block[16][13][9] && !src->block[17][14][9]);
    settle();
    assert(src->block[16][17][6]==WATER && !src->block[15][14][9]);
    // Refill the hole by placing against its bottom, with a supported exit.
    flat(); a.block[16][17][8]=AIR; a.block[16][17][7]=ROCK;
    start();animate();
    Player p={.pos={17.5f,10,16.5f},.pitch=-1.56f};
    assert(frontier_edit(&f,src,dst,0,0,&p,true,BRICK));
    World *tmp=src;src=dst;dst=tmp;
    animate();
    assert(src->block[16][17][8]==BRICK && src->block[16][7][9]==WATER);
    // Reopen a drain in an already settled sheet, three blocks from its source.
    assert(frontier_edit(&f,src,dst,0,0,&p,false,AIR));
    tmp=src;src=dst;dst=tmp;
    animate();
    assert(src->block[16][17][8]==WATER && src->block[16][15][9]==WATER);
    assert(!src->block[16][13][9] && !src->block[17][14][9]);

    flat(); a.block[16][12][8]=a.block[16][16][8]=AIR;
    start();tick();
    assert(src->block[16][13][9]==WATER && src->block[16][15][9]==WATER && !src->block[17][14][9]);
    // A wall prevents the straight route. Two equal detours should survive.
    flat(); a.block[16][15][9]=ROCK;a.block[16][16][8]=AIR;
    start();tick();
    assert(src->block[15][14][9]==WATER && src->block[17][14][9]==WATER && !src->block[16][13][9]);
}

static void surface(void)
{
    flat(); start();
    animate();
    // Shared vertices either side of both x=16 and z=16.
    for (int x=15;x<=22;x++) assert(water_corner(src,x,9,16)==(unsigned)(23-x));
    assert(!water_corner(src,23,9,16));
    for (int width=120;width<=160;width+=40) for (int i=0;i<6;i++) {
        Camera c={16.5f,9.25f+i*.48f,14.75f,i*.4f,-.4f};
        render(src,c,width,rgb,depth);
        memcpy(copy,rgb,sizeof(rgb));
        src->batched=false;
        render(src,c,width,rgb,depth);
        assert(!memcmp(copy,rgb,width*VIEW_H*sizeof(*rgb)));
        src->batched=true;
    }
    Player p={.pos={14.5f,11,16.5f},.pitch=-1.56f};
    assert(frontier_edit(&f,src,dst,0,0,&p,true,BRICK));
    World *tmp=src;src=dst;dst=tmp;
    for (int i=0;i<80 && flow_pending(&f);i++) { tick();capture(1); }
    capture(3);
    assert(!flow_pending(&f) && !memchr(src->block,WATER,sizeof(a.block)));
    for (int i=0;i<MAX_GROUPS;i++) assert(!src->streams[i]);
}

static void sponge(void)
{
    assert(survival_open(&f,&game,951,"."));
    memset(a.block,ROCK,sizeof(a.block));
    a.block[16][15][9]=SPONGE;
    for (int x=16;x<24;x++) a.block[16][x][9]=WATER;
    a.block[18][15][9]=WATER;
    a.block[15][15][9]=LAVA;
    start();
    assert(flow_step(&f,&game,&a,&b,NULL,FLOW_DRAIN)==SPONGE_DEPTH+1);
    assert(b.block[16][15][9]==WET_SPONGE && b.block[16][21][9]==AIR);
    assert(b.block[16][22][9]==WATER && b.block[18][15][9]==WATER && b.block[15][15][9]==LAVA);
    assert(survival_open(&f,&game,951,".") && frontier_load(&f,&a,0,0));
    assert(a.block[16][15][9]==WET_SPONGE);
    // Clear the sightline above the reloaded block and actually mine it.
    memset(&a.block[16][15][10],0,SY-10);
    start();
    Player miner={.pos={15.5f,10,16.5f},.pitch=-1.56f};
    assert(!survival_edit(&f,&game,&a,&b,0,0,&miner,false,0));
    assert(!b.block[16][15][9] && game.pack.qty[WET_SPONGE]==1);
    assert(survival_open(&f,&game,951,".") && frontier_load(&f,&a,0,0));
    assert(!a.block[16][15][9] && game.pack.qty[WET_SPONGE]==1);
    game.pack.qty[KILN]=1;
    assert(survival_action(&f,&game,(Menu){FIRE,3})==NEED);
    game.pack.qty[LOG]=2;
    assert(!survival_action(&f,&game,(Menu){CHECKPOINT,0}));
    assert(survival_open(&f,&game,951,".") && game.pack.qty[WET_SPONGE]==1);
    assert(!survival_action(&f,&game,(Menu){FIRE,3}));
    assert(survival_open(&f,&game,951,".") && game.pack.product==SPONGE);
    assert(!game.pack.qty[WET_SPONGE] && game.pack.qty[LOG]==1);
    assert(survival_action(&f,&game,(Menu){FINISH,0})==WAIT);
    game.pack.ticks=0;
    assert(!survival_action(&f,&game,(Menu){FINISH,0}) && game.pack.qty[SPONGE]==1);

    assert(frontier_open(&f,952,"."));
    assert(frontier_append(&f,(Change){2,3,9,WET_SPONGE}));
    assert(frontier_open(&f,952,".") && frontier_load(&f,&a,0,0));
    assert(a.block[3][2][9]==WET_SPONGE);

    // Contact after placement and an isolated water block replaced directly.
    flat();a.block[16][15][9]=SPONGE;start();
    assert(flow_pending(&f)==FLOW_DRAIN);
    tick();assert(src->block[16][15][9]==WET_SPONGE && !src->block[16][14][9]);
    flat();start();
    Player p={.pos={14.5f,11,16.5f},.pitch=-1.56f};
    assert(frontier_edit(&f,&a,&b,0,0,&p,true,SPONGE) && b.block[16][14][9]==WET_SPONGE);
}

int main(void)
{
    textures_init();
    routes(); surface(); sponge();
    puts("Nearest drops, detours, water corners, removal, six-connected sponge and drying OK");
}
