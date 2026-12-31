#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static World a,b,ref;
static Frontier f;
static Survival game;
static Player p;
static const unsigned char layers[]={GRAVEL,SAND,GRAVEL,GRAVEL,SAND};

static void verify_mesh(World *w)
{
    memcpy(ref.block,w->block,sizeof(ref.block));
    memcpy(ref.above,w->above,sizeof(ref.above));
    assert(mesh_window(&ref));
    assert(w->count==ref.count && w->exposed==ref.exposed);
    assert(!memcmp(w->faces,ref.faces,w->count*sizeof(Quad)));
    assert(!memcmp(w->shade,ref.shade,w->count));
}

static void capture(World *w,Camera c)
{
#ifdef PREVIEW
    static uint16_t color[MAX_W*VIEW_H],depth[MAX_W*VIEW_H];
    static int frame;
    char name[64];
    snprintf(name,sizeof(name),"frame-%03d.ppm",frame++);
    render(w,c,160,color,depth);
    FILE *fp=fopen(name,"wb");
    assert(fp);
    fprintf(fp,"P6\n320 240\n255\n");
    for (int y=0;y<240;y++) for (int x=0;x<320;x++) {
        int v=color[y/2*160+x/2];
        fputc((v>>11)*255/31,fp); fputc(((v>>5)&63)*255/63,fp); fputc((v&31)*255/31,fp);
    }
    assert(!fclose(fp));
#else
    (void)w; (void)c;
#endif
}

static void columns(void)
{
    memset(&a,0,sizeof(a));
    for (int x=0;x<SX;x++) for (int z=0;z<SZ;z++) a.block[z][x][8]=GRASS;
    for (int x=28;x<=36;x+=2) {
        a.block[34][x][15]=LOG;
        memcpy(a.block[34][x]+16,layers,sizeof(layers));
    }
    assert(mesh_build(&a));
    assert(frontier_open(&f,911,"."));
    World *src=&a,*dst=&b;
    p=(Player){.pos={28.5f,14,30.5f}};
    Camera c={32.5f,15,21,0,-.02f};
    for (int i=0;i<8;i++) capture(src,c);
    for (int x=28;x<=36;x+=2) {
        p.pos[0]=x+.5f;
        assert(frontier_edit(&f,src,dst,-32,-32,&p,false,AIR));
        assert(falling_at(dst,x,34) && !memcmp(dst->block[34][x]+9,layers,sizeof(layers)));
        assert(dst->slide_count==(x==36?4u:(unsigned)(x-28)/2+1));
        assert(!dst->block[34][x][15] && !dst->block[34][x][20]);
        World *tmp=src;src=dst;dst=tmp;
        for (int t=0;t<3;t++) {
            capture(src,c);
            for (unsigned j=0;j<src->slide_count;j++) src->slides[j].age+=.04f;
        }
    }
    assert(!falling_at(src,28,34));
    for (int i=0;i<28;i++) {
        capture(src,c);
        for (unsigned j=0;j<src->slide_count;j++) src->slides[j].age+=.04f;
    }
    memcpy(dst->block,src->block,sizeof(dst->block));
    dst->block[1][1][20]=BRICK;
    assert(mesh_update(dst,src,(int[]){1,20,1}) && !dst->slide_count);
    verify_mesh(dst);
    assert(frontier_open(&f,911,".") && f.records==5 && f.count==60);
    assert(frontier_load(&f,&a,-32,-32));
    for (int x=28;x<=36;x+=2) assert(!memcmp(a.block[34][x]+9,layers,5));
}

static void inventory(void)
{
    assert(survival_open(&f,&game,912,"."));
    p=(Player){.pos={32.5f,14,30.5f}};
    memset(&a,0,sizeof(a));
    a.block[34][32][8]=ROCK;
    a.block[34][32][15]=LOG;
    memcpy(a.block[34][32]+16,layers,sizeof(layers));
    assert(mesh_build(&a));
    game.pack.qty[FRUIT]=3;
    game.pack.qty[GRAVEL]=6;
    assert(!survival_action(&f,&game,(Menu){MAKE,5}));
    assert(!survival_edit(&f,&game,&a,&b,-32,-32,&p,false,AIR));
    assert(survival_open(&f,&game,912,".") && game.seq==2);
    assert(game.pack.qty[SPONGE]==1 && game.pack.qty[GRAVEL]==5 && game.drops[0].mat==LOG);
    assert(frontier_load(&f,&a,-32,-32) && !memcmp(a.block[34][32]+9,layers,5));
    assert(pack_edit(&game.pack,GRAVEL,true)==OKAY && game.pack.qty[GRAVEL]==4);
    assert(pack_edit(&game.pack,GRAVEL,false)==OKAY && game.pack.qty[GRAVEL]==5);
    assert(pack_edit(&game.pack,SPONGE,true)==OKAY && !game.pack.qty[SPONGE]);
    assert(pack_edit(&game.pack,SPONGE,false)==OKAY && game.pack.qty[SPONGE]==1);
}

static void drain(World **src,World **dst,unsigned allowed)
{
    for (int i=0;i<100 && (flow_pending(&f)&allowed);i++) {
        int n=flow_step(&f,NULL,*src,*dst,&p,allowed);
        assert(n>=0 && n<=FLOW_BATCH);
        if (n) {
            World *tmp=*src;*src=*dst;*dst=tmp;
            verify_mesh(*src);
        }
    }
    assert(!(flow_pending(&f)&allowed));
}

static void sponges(void)
{
    assert(frontier_open(&f,913,NULL));
    p=(Player){.pos={16.5f,14,15.5f}};
    memset(&a,0,sizeof(a));
    for (int x=11;x<=23;x++) for (int z=14;z<=24;z++) {
        a.block[z][x][12]=BRICK;
        for (int y=13;y<=17;y++) a.block[z][x][y]=
            x==11 || x==23 || z==14 || z==24?ROCK:WATER;
    }
    a.block[20][16][15]=LOG;
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
    assert(frontier_edit(&f,&a,&b,0,0,&p,true,SPONGE));
    assert(b.block[19][16][15]==SPONGE && f.flow.count[2]==123);
    World *src=&b,*dst=&a;
    drain(&src,&dst,FLOW_DRAIN);
    assert(!flow_pending(&f));
    for (int x=14;x<=18;x++) for (int z=17;z<=21;z++)
        for (int y=13;y<=17;y++) assert(src->block[z][x][y]!=WATER);
    assert(src->block[19][13][15]==WATER);
    assert(!frontier_edit(&f,src,dst,0,0,&p,true,WATER));
    src->block[19][19][15]=SPONGE;
    assert(mesh_build(src));
    flow_scan(&f,src,0,0);
    drain(&src,&dst,FLOW_DRAIN);
    assert(frontier_edit(&f,src,dst,0,0,&p,false,AIR));
    World *tmp=src;src=dst;dst=tmp;
    drain(&src,&dst,FLOW_WATER);
    assert(src->block[19][16][15]==WATER && src->block[19][17][15]==AIR);
    assert(src->block[19][19][15]==SPONGE);
    src->block[19][18][15]=LAVA;
    flow_scan(&f,src,0,0);
    assert(!f.flow.count[2] && (flow_pending(&f)&FLOW_LAVA));
    // A neighbouring window must respect a sponge just outside its edge.
    assert(frontier_open(&f,914,NULL));
    assert(frontier_append(&f,(Change){-1,4,45,SPONGE}));
    assert(frontier_append(&f,(Change){0,4,45,WATER}));
    assert(frontier_window(&f,&a,0,32,0) && flow_pending(&f)==FLOW_DRAIN);
    assert(flow_step(&f,NULL,&a,&b,&p,FLOW_DRAIN)==1 && !b.block[4][0][13]);
    assert(frontier_append(&f,(Change){-1,4,45,AIR}));
    assert(frontier_append(&f,(Change){0,4,45,WATER}));
    assert(frontier_window(&f,&a,0,32,0) && flow_pending(&f)==FLOW_WATER);
}

int main(void)
{
    textures_init();
    assert(frontier_open(&f,731,NULL) && frontier_load(&f,&a,-32,-32));
    assert(memchr(a.block,GRAVEL,sizeof(a.block)));
    columns(); inventory(); sponges();
    puts("Mixed columns, animation pool, inventory, sponge overlap, refill and halo OK");
}
