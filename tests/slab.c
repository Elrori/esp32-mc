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

static Player approach(int obstacle,int ceiling)
{
    memset(w.block,0,sizeof(w.block));
    for (int z=0;z<SZ;z++) w.block[z][32][0]=ROCK;
    w.block[16][32][1]=obstacle;
    w.block[15][32][3]=ceiling;
    Player p={.pos={32.5f,1,15.5f},.grounded=true};
    for (int i=0;i<5;i++) player_step(&w,&p,(Motion){.forward=1});
    return p;
}

int main(void)
{
    Player p=approach(ROCK,AIR);
    assert(p.pos[1]==1 && p.pos[2]<=15.701f);
    p=approach(SLAB,ROCK);
    assert(p.pos[1]==1 && p.pos[2]<=15.701f);
    p=approach(SLAB,AIR);
    assert(p.pos[1]==1.5f && p.pos[2]>16 && p.grounded);
    w.block[17][32][1]=ROCK;
    for (int i=0;i<5;i++) player_step(&w,&p,(Motion){.forward=1});
    assert(p.pos[1]==2 && p.grounded);
    p=(Player){.pos={32.5f,10,16.5f}};
    for (int i=0;i<40;i++) player_step(&w,&p,(Motion){0});
    assert(p.pos[1]==1.5f && p.grounded);

    Hit h;
    Camera c={32.5f,1.75f,14.5f,0,0};
    assert(pick(&w,c,5,&h) && h.material==ROCK && h.distance==2.5f);
    c.y=1.25f;
    assert(pick(&w,c,5,&h) && h.material==SLAB && h.distance==1.5f);
    c=(Camera){32.5f,3,16.5f,0,-1.5707963f};
    assert(!pick(&w,c,1.49f,&h));
    assert(pick(&w,c,1.51f,&h) && h.normal[1]==1 && h.material==SLAB);
    textures_init();
    assert(mesh_build(&w));
    for (int width=120;width<=160;width+=40) {
        render(&w,c,width,rgb,depth);
        assert(abs((int)depth[60*width+width/2]-8000)<=1);
        Camera front={32.5f,1.5f,14.5f,0,0};
        render(&w,front,width,rgb,depth);
        assert(abs((int)depth[55*width+width/2]-4800)<=1);
        assert(abs((int)depth[65*width+width/2]-8000)<=1);
        target_face(c,width,rgb,depth,h.cell,h.normal,5,SLAB);
        held_block(rgb,width,SLAB,1);
        held_block(rgb,width,BRICK,0);
        fragments(front,width,rgb,depth,(Debris){32,1,16,.15f,SLAB});
    }
    // A partial neighbour across the section seam must expose the upper strip.
    int cell[]={32,1,15};
    memcpy(stage.block,w.block,sizeof(w.block));
    stage.block[15][32][1]=BRICK;
    assert(mesh_update(&stage,&w,cell));
    int strips=0;
    for (unsigned i=0;i<stage.count;i++) strips+=stage.faces[i].material==(BRICK|UPPER_STRIP);
    assert(strips==1);
    assert(mesh_build(&stage));
    assert(survival_open(&f,&s,90,"out"));
    s.pack.qty[BRICK]=1;
    p=(Player){.pos={32.5f,1,14.5f},.pitch=-1.1f};
    assert(!survival_edit(&f,&s,&w,&stage,-32,-32,&p,true,SLAB));
    assert(survival_open(&f,&s,90,"out") && s.seq==1 && f.log[0].mat==SLAB);
    assert(!s.pack.qty[BRICK]);
    assert(!survival_edit(&f,&s,&stage,&w,-32,-32,&p,false,AIR));
    assert(survival_open(&f,&s,90,"out") && s.pack.qty[BRICK]==1);
    puts("Slab stepping, headroom, DDA, mesh seams, depth and SV4 OK");
}
