#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Frontier f;
static World a,b,*src,*dst;
static Survival game;

static void settle(Survival *s,unsigned kind)
{
    for (int i=0;i<128 && flow_pending(&f);i++) {
        assert(flow_pending(&f)==kind);
        int n=flow_step(&f,s,src,dst,NULL,kind);
        assert(n>=0 && n<=FLOW_BATCH);
        if (n) { World *swap=src;src=dst;dst=swap; }
    }
    assert(!flow_pending(&f));
}

static void renewal(void)
{
    // Two diagonal springs fill the other corners of a supported 2x2.
    assert(frontier_open(&f,930,"."));
    for (int x=-1;x<=2;x++) for (int z=-1;z<=2;z++) {
        assert(frontier_append(&f,(Change){x,z,40,ROCK}));
        if (x==-1 || z==-1 || x==2 || z==2)
            assert(frontier_append(&f,(Change){x,z,41,ROCK}));
    }
    assert(frontier_append(&f,(Change){0,0,41,WATER}));
    assert(frontier_append(&f,(Change){1,1,41,WATER}));
    assert(frontier_window(&f,&a,-16,32,-16));
    src=&a; dst=&b; settle(NULL,FLOW_WATER);
    assert(frontier_open(&f,930,".") && frontier_window(&f,&a,-32,32,-32));
    for (int x=32;x<=33;x++) for (int z=32;z<=33;z++)
        assert(a.block[z][x][9]==WATER && !f.flow.level[z][x][9]);
    // Removing one spring leaves two horizontal suppliers, so it returns.
    assert(frontier_append(&f,(Change){0,0,41,AIR}));
    assert(frontier_window(&f,&a,-32,32,-32));
    src=&a; dst=&b; settle(NULL,FLOW_WATER);
    assert(src->block[32][32][9]==WATER && !f.flow.level[32][32][9]);
}

static void floor_cases(void)
{
    const int floors[]={AIR,TORCH,SLAB,ROCK,WATER};
    for (int k=0;k<5;k++) {
        assert(frontier_open(&f,931,NULL));
        memset(&a,0,sizeof(a));
        a.block[31][30][10]=a.block[31][32][10]=WATER;
        a.block[31][31][9]=floors[k];
        assert(mesh_build(&a));
        flow_scan(&f,&a,0,0);
        assert(flow_step(&f,NULL,&a,&b,NULL,FLOW_WATER)>0);
        assert(b.block[31][31][10]==WATER);
        assert(f.flow.level[31][31][10]==(k<3?1:0));
    }
}

static void lava(void)
{
    assert(frontier_open(&f,932,"."));
    for (int x=-5;x<=5;x++) for (int z=-5;z<=5;z++)
        assert(frontier_append(&f,(Change){x,z,40,ROCK}));
    assert(frontier_append(&f,(Change){0,0,41,LAVA}));
    assert(frontier_window(&f,&a,-16,32,-16));
    src=&a; dst=&b;
    assert(!flow_step(&f,NULL,src,dst,NULL,FLOW_WATER));
    settle(NULL,FLOW_LAVA);
    assert(frontier_open(&f,932,".") && frontier_window(&f,&a,-32,32,-32));
    assert(!flow_pending(&f));
    int n=0;
    for (int x=-5;x<=5;x++) for (int z=-5;z<=5;z++) {
        int d=(x<0?-x:x)+(z<0?-z:z);
        assert((a.block[z+32][x+32][9]==LAVA)==(d<=3));
        if (d<=3) { assert(f.flow.level[z+32][x+32][9]==d); n++; }
    }
    assert(n==25);
    // Cover the source through a normal creative edit.
    Player p={.pos={32.5f,11,32.5f},.pitch=-1.56f};
    assert(frontier_edit(&f,&a,&b,-32,-32,&p,true,BRICK));
    src=&b; dst=&a; settle(NULL,FLOW_LAVA);
    assert(!memchr(src->block,LAVA,sizeof(src->block)));
    memset(&a,0,sizeof(a));
    assert(frontier_open(&f,933,NULL));
    for (int x=0;x<SX;x++) for (int z=0;z<SZ;z++) a.block[z][x][5]=ROCK;
    a.block[32][31][6]=a.block[32][33][6]=LAVA;
    assert(mesh_build(&a)); flow_scan(&f,&a,0,0);
    src=&a; dst=&b; settle(NULL,FLOW_LAVA);
    assert(src->block[32][32][6]==LAVA && f.flow.level[32][32][6]==1);
}

static void cascade(void)
{
    assert(survival_open(&f,&game,934,"."));
    assert(frontier_window(&f,&a,-32,32,-32));
    for (int x=0;x<SX;x++) for (int z=0;z<SZ;z++) a.block[z][x][5]=ROCK;
    for (int x=31;x<=33;x++) for (int z=31;z<=33;z++) a.block[z][x][12]=ROCK;
    a.block[32][32][12]=LAVA;
    assert(mesh_build(&a)); flow_scan(&f,&a,-32,-32);
    src=&a; dst=&b; settle(&game,FLOW_LAVA);
    assert(src->block[32][35][6]==LAVA && !src->block[32][36][6]);
    assert(!src->block[32][33][9]);
    // Only the simulated flow is logged. The injected test spring disappears.
    assert(survival_open(&f,&game,934,".") && frontier_window(&f,&a,-16,32,-32));
    assert(f.flow.level[32][16][9]==8 && f.flow.level[32][19][6]==3);
    src=&a; dst=&b; settle(&game,FLOW_LAVA);
    assert(!memchr(src->block,LAVA,sizeof(src->block)));
}

int main(void)
{
    renewal(); floor_cases(); lava(); cascade();
    puts("Renewal, floor checks, finite lava, cascade, retreat, MC2 and SV4 OK");
}
