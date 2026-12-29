#include "player.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static World world;
static uint16_t color[19202],depth[19200];
static int count(int w)
{
    int n=0;
    for (int i=1;i<=w*VIEW_H;i++) n+=color[i]!=0;
    return n;
}

static void outline(int w)
{
    Camera c={.5f,.5f,0,0,0};
    int cell[]={0,0,3},normal[]={0,0,-1};
    memset(color,0,sizeof(color));
    color[0]=color[w*VIEW_H+1]=0xbeef;
    for (int i=0;i<w*VIEW_H;i++) depth[i]=4000;
    target_face(c,w,color+1,depth,cell,normal,0,ROCK);
    int edge=count(w);
    assert(edge>=100 && edge<=140);
    target_face(c,w,color+1,depth,cell,normal,10,ROCK);
    assert(count(w)>edge);
    memset(color+1,0,w*VIEW_H*sizeof(*color));
    for (int i=0;i<w*VIEW_H;i++) depth[i]=6000;
    target_face(c,w,color+1,depth,cell,normal,10,ROCK);
    assert(!count(w));
    for (int j=0;j<100;j++) {
        c.z=2.5f+j*.01f;
        c.yaw=j*.05f;
        c.pitch=1.48f-j*.03f;
        target_face(c,w,color+1,depth,cell,normal,99,ROCK);
    }
    assert(color[0]==0xbeef && color[w*VIEW_H+1]==0xbeef);
    for (int i=0;i<w*VIEW_H;i++) assert(depth[i]==6000);
}

int main(void)
{
    outline(120);
    outline(160);
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        world.block[z][x][0]=ROCK;
        for (int y=1;y<8;y++) world.block[z][x][y]=WATER;
    }
    Player p={.pos={10,6,10}};
    assert(player_wet(&world,&p));
    for (int i=0;i<20;i++) player_step(&world,&p,(Motion){.forward=1});
    assert(p.pos[1]<6 && p.speed[1]>-2 && p.speed[2]<2.2f);
    for (int i=0;i<60 && player_wet(&world,&p);i++)
        player_step(&world,&p,(Motion){.jump=true});
    assert(!player_wet(&world,&p));
    p.pos[1]=4;
    player_hover(&world,&p,(Motion){0},-1);
    assert(p.speed[1]==-6.f);
    puts("Depth-tested selection, cracks, near clipping, swimming and hover OK");
}
