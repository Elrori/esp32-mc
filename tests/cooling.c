#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Frontier f;
static World a,b;
static Survival game;

static void contacts(bool survival)
{
    Survival *s=survival?&game:NULL;
    unsigned seed=survival?941:940;
    assert(s?survival_open(&f,s,seed,"."):frontier_open(&f,seed,"."));
    memset(&a,0,sizeof(a));
    memset(a.block,ROCK,sizeof(a.block));
    // Three separate contact geometries, including a section seam.
    a.block[15][15][15]=WATER; a.block[15][16][15]=LAVA;
    a.block[24][16][15]=WATER; a.block[24][16][16]=LAVA;
    a.block[30][16][15]=LAVA; a.block[30][16][16]=WATER;
    // Corner contact does nothing.
    a.block[40][15][15]=WATER; a.block[41][16][15]=LAVA;
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
    assert(f.flow.count[0]==2 && f.flow.count[1]==1);
    unsigned first=survival?FLOW_LAVA:FLOW_WATER;
    assert(flow_step(&f,s,&a,&b,NULL,first)==(survival?1:2));
    assert(flow_step(&f,s,&b,&a,NULL,3)==(survival?2:1));
    assert(!flow_pending(&f));
    assert(a.block[15][16][15]==OBSIDIAN && a.block[15][15][15]==WATER);
    assert(a.block[24][16][15]==ROCK && a.block[24][16][16]==LAVA);
    assert(a.block[30][16][15]==OBSIDIAN && a.block[30][16][16]==WATER);
    assert(a.block[41][16][15]==LAVA && a.block[40][15][15]==WATER);
    // Let real flowing lava enter a one-cell gap before the next water tick.
    a.block[20][14][15]=LAVA;
    a.block[20][15][15]=AIR;
    a.block[20][16][15]=WATER;
    assert(mesh_build(&a));
    flow_scan(&f,&a,0,0);
    assert(flow_step(&f,s,&a,&b,NULL,FLOW_LAVA)==1);
    assert(f.flow.level[20][15][15]==1);
    Player p={.pos={15.5f,15,20.5f}};
    assert(!flow_step(&f,s,&b,&a,&p,3));
    assert(flow_step(&f,s,&b,&a,NULL,3)==1);
    assert(a.block[20][15][15]==COBBLE && a.block[20][16][15]==WATER);
    assert(s?survival_open(&f,s,seed,"."):frontier_open(&f,seed,"."));
    assert(frontier_load(&f,&b,0,0));
    assert(b.block[20][15][15]==COBBLE && b.block[15][16][15]==OBSIDIAN);
    assert(b.block[24][16][15]==ROCK && b.block[30][16][15]==OBSIDIAN);
}

static void mining(void)
{
    assert(survival_open(&f,&game,942,"."));
    Pack *pack=&game.pack;
    pack->qty[WOOD_PICK]=10;
    pack->qty[STONE_PICK]=10;
    assert(pack_edit(pack,OBSIDIAN,false)==TOOL);
    pack->qty[METAL_PICK]=10;
    assert(pack_edit(pack,OBSIDIAN,false)==OKAY);
    assert(pack_edit(pack,COBBLE,false)==OKAY);
    assert(pack->qty[METAL_PICK]==9 && pack->qty[WOOD_PICK]==9);
    assert(!survival_action(&f,&game,(Menu){CHECKPOINT,0}));
    assert(survival_open(&f,&game,942,"."));
    assert(pack->qty[COBBLE]==1 && pack->qty[OBSIDIAN]==1 && !pack->qty[AIR] && !pack->qty[GRASS]);
    assert(!pack_edit(pack,COBBLE,true) && !pack_edit(pack,OBSIDIAN,true));
    assert(!pack->qty[COBBLE] && !pack->qty[OBSIDIAN]);
    Mining mining={0};
    Hit hit={.material=OBSIDIAN};
    assert(!mine_tick(&mining,pack,&hit,4499));
    assert(mine_tick(&mining,pack,&hit,1));
    // Break beyond pickup range. The drop must survive reload, pickup
    // and a subsequent placement without minting another block.
    Player p={.pos={32.5f,14,30.5f}};
    memset(&a,0,sizeof(a));
    a.block[34][32][15]=OBSIDIAN;
    a.block[35][32][15]=BRICK;
    assert(mesh_build(&a));
    assert(!survival_edit(&f,&game,&a,&b,-32,-32,&p,false,AIR));
    assert(survival_open(&f,&game,942,".") && game.drops[0].mat==OBSIDIAN);
    assert(!pack->qty[OBSIDIAN] && pack->qty[METAL_PICK]==8);
    assert(!survival_action(&f,&game,(Menu){PICKUP,0}));
    assert(pack->qty[OBSIDIAN]==1);
    assert(!survival_edit(&f,&game,&b,&a,-32,-32,&p,true,OBSIDIAN));
    assert(survival_open(&f,&game,942,".") && !pack->qty[OBSIDIAN] && !game.drops[0].mat);
    assert(frontier_load(&f,&a,-32,-32) && a.block[34][32][15]==OBSIDIAN);
    BuildBar bar;
    build_defaults(&bar);
    assert(build_assign(&bar,COBBLE) && build_assign(&bar,OBSIDIAN));
}

static void upgrade(void)
{
    // A v5 checkpoint with two gravel and one sponge. Its CRC covers
    // the first 60 bytes and is independent of the current writer.
    const unsigned char v5[64]={
        'S','V','4',5,0xaf,3,[43]=12,[47]=20,[50]=2,[55]=1,
        [60]=0x9d,0x83,0x60,0xf4
    };
    FILE *fp=fopen("000003af.SV4","wb");
    assert(fp && fwrite(v5,1,64,fp)==64 && !fclose(fp));
    assert(survival_open(&f,&game,943,".") && game.seq==1);
    assert(!game.pack.qty[OBSIDIAN] && !game.pack.qty[COBBLE]);
    game.pack.qty[OBSIDIAN]=3;
    game.pack.qty[COBBLE]=7;
    assert(!survival_action(&f,&game,(Menu){CHECKPOINT,0}));
    assert(survival_open(&f,&game,943,".") && game.seq==2);
    assert(game.pack.qty[GRAVEL]==2 && game.pack.qty[SPONGE]==1);
    assert(game.pack.qty[OBSIDIAN]==3 && game.pack.qty[COBBLE]==7);
}

int main(void)
{
    contacts(false);
    contacts(true);
    mining();
    upgrade();
    puts("Contact directions, both tick orders, player safety, mining and replay OK");
}
