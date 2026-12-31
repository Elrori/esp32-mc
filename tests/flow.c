#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Frontier f;
static Survival game;
static World a,b,full;
static Player faraway={.pos={32,22,32}};

static void compare(const World *w)
{
    memcpy(full.block,w->block,sizeof(full.block));
    memcpy(full.above,w->above,sizeof(full.above));
    assert(mesh_window(&full));
    assert(w->count==full.count && w->exposed==full.exposed);
    assert(!memcmp(w->faces,full.faces,w->count*sizeof(Quad)));
    assert(!memcmp(w->shade,full.shade,w->count));
}

static void spread(void)
{
    assert(frontier_open(&f,301,NULL));
    memset(&a,0,sizeof(a));
    a.block[15][15][16]=WATER;
    a.block[15][14][16]=TORCH;
    a.block[45][44][16]=LAVA;
    assert(mesh_build(&a));
    flow_scan(&f,&a,-32,-32);
    assert(flow_pending(&f)==3 && f.flow.count[0]==4 && f.flow.count[1]==5);
    assert(flow_step(&f,NULL,&a,&b,&faraway,FLOW_WATER)==4);
    assert(b.block[15][15][15]==WATER && b.block[15][16][16]==WATER &&
           !b.block[15][15][17] && !b.block[15][17][16] && !b.block[45][45][16]);
    compare(&b);
    assert(flow_step(&f,NULL,&b,&a,&faraway,FLOW_LAVA)==5);
    compare(&a);
    World *src=&a,*dst=&b;
    for (int i=0;i<10;i++) {
        int n=flow_step(&f,NULL,src,dst,&faraway,3);
        assert(n>0 && n<=FLOW_BATCH);
        compare(dst);
        World *tmp=src;src=dst;dst=tmp;
    }
    f.count=MAX_CHANGES-FLOW_RESERVE;
    assert(flow_step(&f,NULL,src,dst,&faraway,3)<0 && !flow_pending(&f) && !f.failed);
}

static void contact(void)
{
    assert(frontier_open(&f,302,NULL));
    memset(a.block,ROCK,sizeof(a.block));
    a.block[10][15][4]=WATER;
    a.block[10][16][4]=LAVA;
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
    Player p={.pos={16.5f,4,10.5f}};
    assert(player_wet(&a,&p) && player_hot(&a,&p));
    assert(!flow_step(&f,NULL,&a,&b,&p,FLOW_WATER));
    assert(flow_step(&f,NULL,&a,&b,&faraway,FLOW_WATER)==1);
    assert(b.block[10][16][4]==OBSIDIAN && b.block[10][15][4]==WATER);
    assert(!flow_step(&f,NULL,&b,&a,&faraway,3) && !flow_pending(&f));
    a.block[10][16][4]=LAVA;
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
    assert(!flow_step(&f,NULL,&a,&b,&faraway,FLOW_LAVA));
    assert(flow_step(&f,NULL,&a,&b,&faraway,3)==1);
    assert(b.block[10][16][4]==OBSIDIAN && b.block[10][15][4]==WATER);
    compare(&b);
}

static void replay(int survival)
{
    unsigned seed=910+survival;
    Survival *s=survival?&game:NULL;
    assert(s?survival_open(&f,s,seed,"."):frontier_open(&f,seed,"."));
    assert(frontier_window(&f,&a,-32,32,-32));
    Player p={.pos={32.5f,14,30.5f}};
    a.block[34][32][15]=LOG;
    assert(mesh_window(&a));
    // Test both journal encoders. Survival has no bucket; use a test spring.
    if (s) {
        s->pack.qty[LOG]=7;
        a.block[33][32][15]=WATER;
        assert(mesh_window(&a));
        flow_scan(&f,&a,-32,-32);
    } else {
        assert(frontier_edit(&f,&a,&b,-32,-32,&p,true,LAVA));
        a=b;
    }
    int mat=s?WATER:LAVA;
    assert(flow_step(&f,s,&a,&b,&faraway,3)==4);
    assert(b.block[33][32][14]==mat);
    assert(s?survival_open(&f,s,seed,"."):frontier_open(&f,seed,"."));
    assert(frontier_window(&f,&a,-16,16,-32));
    assert(a.block[33][16][30]==mat && a.block[33][17][31]==mat);
    assert(flow_pending(&f));
    if (s) {
        assert(s->pack.qty[LOG]==7 && s->seq==4);
        assert(f.flow.level[33][16][30]==8 && f.flow.level[33][17][31]==1);
    }
    else assert(f.count==5 && a.block[33][16][31]==LAVA);
}

static void natural(void)
{
    assert(frontier_open(&f,731,NULL));
    unsigned water=0,lava=0;
    for (int i=0;i<4;i++) {
        assert(frontier_window(&f,&a,i*64-32,0,-32));
        assert(frontier_window(&f,&b,i*64-16,0,-32));
        for (int x=16;x<SX;x++) for (int z=0;z<SZ;z++) {
            assert(!memcmp(a.block[z][x],b.block[z][x-16],SY));
            water+=a.block[z][x][6]==WATER;
        }
    }
    assert(frontier_window(&f,&a,-32,-64,-32));
    for (int x=0;x<SX;x++) for (int z=0;z<SZ;z++) {
        assert(a.block[z][x][0]==ROCK);
        lava+=a.block[z][x][4]==LAVA;
    }
    printf("Natural water=%u lava=%u queue=%zu bytes\n",water,lava,sizeof(Flow));
    assert(water && lava);
}

static void sink(void)
{
    memset(&a,0,sizeof(a));
    Player p={.pos={32.5f,14,30.5f}};
    a.block[34][32][15]=LOG;
    a.block[33][32][12]=ROCK;
    a.block[33][32][13]=a.block[33][32][14]=WATER;
    assert(mesh_build(&a) && edit(&a,&b,&p,true,SAND));
    assert(b.block[33][32][13]==SAND && b.block[33][32][14]==WATER);
}

static void shaft(void)
{
    // Cooling seals a skylight through the ceiling across a section seam.
    assert(frontier_open(&f,303,NULL));
    memset(&a,0,sizeof(a));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        a.block[z][x][8]=ROCK;
        a.block[z][x][16]=ROCK;
    }
    a.block[15][15][16]=LAVA;
    a.block[15][15][17]=WATER;
    a.block[15][16][17]=TORCH;
    assert(mesh_build(&a) && a.sky[15][16][9] && a.local[15][15][15]);
    flow_scan(&f,&a,0,0);
    assert(flow_step(&f,NULL,&a,&b,&faraway,FLOW_WATER)==4);
    assert(b.block[15][15][16]==OBSIDIAN && !b.sky[15][16][9] && !b.local[15][15][15]);
    compare(&b);
}

static void basin(void)
{
    assert(frontier_open(&f,731,NULL));
    memset(&a,0,sizeof(a));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        a.block[z][x][7]=SAND;
        if (z<27 || z>35 || x<25 || x>39) a.block[z][x][8]=GRASS;
        if ((z==26 || z==36) && x>=24 && x<=40) a.block[z][x][8]=BRICK;
        if ((x==24 || x==40) && z>=26 && z<=36) a.block[z][x][8]=BRICK;
    }
    a.block[31][28][8]=LAVA;
    a.block[31][37][8]=WATER;
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
    World *src=&a,*dst=&b;
    for (int tick=0;tick<96 && flow_pending(&f);tick++) {
#ifdef PREVIEW
        static uint16_t color[MAX_W*VIEW_H],depth[MAX_W*VIEW_H];
        water_tick(tick);
        render(src,(Camera){32.5f,16,23.5f,0,-.87f},160,color,depth);
        char name[48];
        snprintf(name,sizeof(name),"out/flow-%02d.ppm",tick);
        FILE *fp=fopen(name,"wb");
        assert(fp);
        fprintf(fp,"P6\n320 240\n255\n");
        for (int y=0;y<240;y++) for (int x=0;x<320;x++) {
            unsigned c=color[y/2*160+x/2];
            fputc((c>>11)*255/31,fp);
            fputc(((c>>5)&63)*255/63,fp);
            fputc((c&31)*255/31,fp);
        }
        assert(!fclose(fp));
#endif
        unsigned due=FLOW_WATER|((tick+1)%6?0:FLOW_LAVA);
        int n=flow_step(&f,NULL,src,dst,&faraway,due);
        assert(n>=0 && n<=FLOW_BATCH);
        if (n) { World *tmp=src;src=dst;dst=tmp; }
        if (tick==4) assert(!src->block[31][29][8]);
        if (tick==5) assert(src->block[31][29][8]==LAVA);
    }
    compare(src);
    assert(!flow_pending(&f));
    assert(src->block[31][29][8]==COBBLE && src->block[31][30][8]==WATER && src->block[31][37][8]==WATER);
    assert(!src->block[31][37][9] && src->block[31][40][8]==BRICK);
    printf("Closed basin settled in %u cell changes\n",f.count);
}

int main(void)
{
    textures_init(); shaft(); basin(); spread(); contact(); replay(0); replay(1); natural(); sink();
    puts("Fluid cadence, seams, cooling, mesh, limits, MC2/SV4 and sinking OK");
}
