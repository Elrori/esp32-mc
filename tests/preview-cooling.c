// Three close-ups, rendered by the game's own camera and software renderer.
#include "survival.h"
#include <assert.h>
#include <stdio.h>
static World a,b;
static Frontier f;
static uint16_t color[MAX_W*VIEW_H],depth[MAX_W*VIEW_H];
static int frame;

static void capture(World *w,int count)
{
    while (count--) {
        char path[40];
        snprintf(path,sizeof(path),"frame-%03d.ppm",frame);
        water_tick(frame++);
        Camera camera=frame>25?(Camera){32.5f,9.9f,27.8f,0,-.05f}:
                                (Camera){32.5f,12.3f,27.8f,0,-.57f};
        render(w,camera,160,color,depth);
        FILE *fp=fopen(path,"wb");
        assert(fp);
        fprintf(fp,"P6\n320 240\n255\n");
        for (int y=0;y<240;y++) for (int x=0;x<320;x++) {
            int v=color[y/2*160+x/2];
            fputc((v>>11)*255/31,fp);
            fputc(((v>>5)&63)*255/63,fp);
            fputc((v&31)*255/31,fp);
        }
        assert(!fclose(fp));
    }
}

int main(void)
{
    textures_init();
    for (int x=0;x<SX;x++) for (int z=0;z<SZ;z++) {
        a.block[z][x][7]=GRASS;
        if (x>=29 && x<=35 && z>=31 && z<=33) a.block[z][x][8]=BRICK;
    }
    for (int mode=0;mode<3;mode++) {
        assert(frontier_open(&f,731,NULL));
        // Reset the demonstration platform between cases.
        for (int x=29;x<=35;x++) for (int z=31;z<=33;z++)
            a.block[z][x][9]=a.block[z][x][10]=AIR;
        a.block[32][32][9]=mode==0?LAVA:mode==1?AIR:WATER;
        if (mode==1) a.block[32][31][9]=LAVA;
        if (mode==2) a.block[32][32][10]=LAVA;
        else a.block[32][33][9]=WATER;
        assert(mesh_build(&a));
        flow_scan(&f,&a,0,0);
        capture(&a,4);
        World *src=&a,*dst=&b;
        if (mode==1) {
            assert(flow_step(&f,NULL,src,dst,NULL,FLOW_LAVA)>0);
            src=&b;dst=&a;
            assert(f.flow.level[32][32][9]==1);
            capture(src,3);
        }
        assert(flow_step(&f,NULL,src,dst,NULL,mode==2?FLOW_LAVA:FLOW_WATER)>0);
        assert(dst->block[32][32][9]==(mode==0?OBSIDIAN:mode==1?COBBLE:ROCK));
        capture(dst,7);
    }
}
