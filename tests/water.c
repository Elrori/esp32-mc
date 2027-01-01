#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static World a,b;
static Frontier f;
static Player p;
static World *src,*dst;

static void capture(void)
{
#ifdef PREVIEW
    if (f.seed!=920) return;
    static uint16_t color[MAX_W*VIEW_H],depth[MAX_W*VIEW_H];
    static int frame;
    char path[48];
    snprintf(path,sizeof(path),"frame-%03d.ppm",frame);
    water_tick(frame++);
    render(src,(Camera){.5f-f.flow.ox,23.5f,28.5f,0,-1.30f},160,color,depth);
    FILE *fp=fopen(path,"wb");
    assert(fp);
    fprintf(fp,"P6\n320 240\n255\n");
    for (int y=0;y<240;y++) for (int x=0;x<320;x++) {
        int v=color[y/2*160+x/2];
        fputc((v>>11)*255/31,fp); fputc(((v>>5)&63)*255/63,fp); fputc((v&31)*255/31,fp);
    }
    assert(!fclose(fp));
#endif
}

static void settle(void)
{
    for (int i=0;flow_pending(&f) && i<128;i++) {
        capture();
        int n=flow_step(&f,NULL,src,dst,NULL,FLOW_WATER);
        assert(n>=0 && n<=FLOW_BATCH);
        if (n) { World *tmp=src;src=dst;dst=tmp; }
    }
    assert(!flow_pending(&f));
    for (int i=0;i<4;i++) capture();
}

static void spawn(void)
{
    // No valid spawn on the old central line.
    memset(&a,0,sizeof(a));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        a.block[z][x][8]=ROCK;
        a.block[z][x][9]=WATER;
    }
    assert(spawn_player(&a,&p) && player_wet(&a,&p) && !player_blocked(&a,&p));
    a.block[35][32][9]=GRASS;
    assert(spawn_player(&a,&p) && p.pos[2]==35.5f && p.grounded);
    memset(a.block,ROCK,sizeof(a.block));
    assert(!spawn_player(&a,&p));
    // A dense creative build exhausts MAX_QUADS in the initial window.
    assert(frontier_open(&f,731,NULL));
    for (int z=-24;z<24;z++) for (int x=-24;x<24;x++)
        for (int y=20;y<29;y++) if ((x+y+z)%2)
            assert(frontier_append(&f,(Change){x,z,y,BRICK}));
    assert(!frontier_load(&f,&a,-32,-32));
    int x,z;
    unsigned before=f.count;
    assert(frontier_start(&f,&a,&p,&x,&z) && (x!=-32 || z!=-32));
    assert(!player_blocked(&a,&p) && f.count==before);
}

static void flat(void)
{
    assert(frontier_open(&f,920,"."));
    for (int x=-10;x<=10;x++) for (int z=-10;z<=10;z++)
        assert(frontier_append(&f,(Change){x,z,40,ROCK}));
    assert(frontier_append(&f,(Change){0,0,41,WATER}));
    assert(frontier_window(&f,&a,-32,32,-32));
    src=&a; dst=&b;
    settle();
    for (int x=-10;x<=10;x++) for (int z=-10;z<=10;z++) {
        int d=abs(x)+abs(z);
        assert((src->block[32+z][32+x][9]==WATER)==(d<=7));
        if (d<=7) assert(f.flow.level[32+z][32+x][9]==d);
    }
    assert(frontier_open(&f,920,".") && frontier_window(&f,&a,-16,32,-32));
    assert(!flow_pending(&f) && f.flow.level[32][23][9]==7);
    assert(water_corner(&a,24,9,32)==1);
    // Replace the source by placing a block against the floor.
    p=(Player){.pos={16.5f,11,32.5f},.pitch=-1.56f};
    assert(frontier_edit(&f,&a,&b,-16,-32,&p,true,BRICK));
    assert(b.block[32][16][9]==BRICK);
    src=&b; dst=&a;
    settle();
    assert(!memchr(src->block,WATER,sizeof(src->block)));
    assert(frontier_open(&f,920,".") && frontier_window(&f,&a,-32,32,-32));
    assert(!memchr(a.block,WATER,sizeof(a.block)));
}

static void two_springs(void)
{
    memset(&a,0,sizeof(a));
    assert(frontier_open(&f,922,NULL));
    for (int x=0;x<SX;x++) for (int z=0;z<SZ;z++) a.block[z][x][5]=ROCK;
    a.block[32][27][6]=a.block[32][37][6]=WATER;
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
    src=&a; dst=&b; settle();
    assert(f.flow.level[32][32][6]==5);
    src->block[32][27][6]=BRICK;
    assert(mesh_build(src));
    flow_scan(&f,src,0,0);
    settle();
    assert(!src->block[32][29][6] && f.flow.level[32][30][6]==7);
    assert(src->block[32][37][6]==WATER && !f.flow.level[32][37][6]);
}

static void waterfall(void)
{
    memset(&a,0,sizeof(a));
    assert(frontier_open(&f,921,NULL));
    for (int x=0;x<SX;x++) for (int z=0;z<SZ;z++) a.block[z][x][5]=ROCK;
    for (int x=31;x<=33;x++) for (int z=31;z<=33;z++)
        if (x!=32 || z!=32) a.block[z][x][13]=BRICK;
    a.block[32][32][13]=WATER;
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
    src=&a; dst=&b; settle();
    assert(src->block[32][39][6]==WATER && !src->block[32][40][6]);
    assert(src->block[32][32][9]==WATER && !src->block[32][33][9]);
    src->block[32][32][13]=AIR;
    assert(mesh_build(src));
    flow_scan(&f,src,0,0);
    settle();
    assert(!memchr(src->block,WATER,sizeof(src->block)));
}

int main(void)
{
#ifdef PREVIEW
    textures_init();
#endif
    spawn(); flat(); waterfall(); two_springs();
    puts("Flooded and over-budget creative spawn, seven-step water, reload, waterfall and retreat OK");
}
