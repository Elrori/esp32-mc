#include "player.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static World w,stage;

int main(void)
{
    Player p;
    for (int s=0;s<SCENES;s++) {
        assert(world_generate(&w,s));
        assert(spawn_player(&w,&p));
        player_step(&w,&p,(Motion){0});
        assert(p.grounded);
    }
    float base=p.pos[1],peak=base;
    for (int t=0;t<30;t++) {
        player_step(&w,&p,(Motion){.jump=t==0 || t==5});
        peak=fmaxf(peak,p.pos[1]);
    }
    assert(peak>base+1 && peak<base+1.5f && p.grounded && p.pos[1]==base);
    p.pos[1]=30;
    p.speed[1]=-25;
    for (int t=0;t<25;t++) player_step(&w,&p,(Motion){0});
    assert(p.grounded && p.pos[1]==base);
    for (int x=0;x<SX;x++) for (int y=8;y<12;y++) w.block[35][x][y]=ROCK;
    assert(mesh_build(&w));
    p.pitch=0;
    Hit h;
    assert(!pick(&w,eyes(&p),2.49f,&h));
    assert(pick(&w,eyes(&p),2.5f,&h));
    assert(h.cell[2]==35 && h.normal[2]==-1 && h.material==ROCK);
    assert(edit(&w,&stage,&p,true,BRICK) && stage.block[34][32][9]==BRICK);
    assert(edit(&stage,&w,&p,false,0) && w.block[34][32][9]==AIR);
    for (int t=0;t<20;t++) player_step(&w,&p,(Motion){1,1,0,0,false});
    assert(fabsf(p.pos[2]-34.7f)<.001f && p.pos[0]>34 && !p.speed[2]);
    assert(!edit(&w,&stage,&p,true,BRICK));
    p.pos[2]=37;
    p.yaw=3.14159265f;
    assert(pick(&w,eyes(&p),5,&h) && h.normal[2]==1);
    p.pos[2]=30.5f;
    p.yaw=0;
    int x=(int)p.pos[0];
    w.block[32][x][9]=LOG;
    assert(mesh_build(&w));
    assert(edit(&w,&stage,&p,true,ROCK) && stage.block[31][x][9]==ROCK);
    assert(edit(&stage,&w,&p,false,0) && w.block[31][x][9]==AIR);
    static World reference;
    for (int s=0;s<SCENES;s++) {
        assert(world_generate(&w,s));
        for (int i=0;i<10;i++) {
            int cell[]={15+(i&1),15+((i>>1)&1),31+((i>>2)&1)};
            memcpy(stage.block,w.block,sizeof(w.block));
            uint8_t *m=&stage.block[cell[2]][cell[0]][cell[1]];
            *m=*m?AIR:ROCK;
            memcpy(reference.block,stage.block,sizeof(reference.block));
            assert(mesh_update(&stage,&w,cell) && mesh_build(&reference));
            assert(stage.count==reference.count && stage.exposed==reference.exposed);
            assert(stage.groups==reference.groups);
            assert(!memcmp(stage.faces,reference.faces,stage.count*sizeof(Quad)));
            w=stage;
        }
    }
    puts("Spawn, jump, gravity, slide, reach, placement and seam edits OK");
}
