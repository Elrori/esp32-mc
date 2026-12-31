#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static World a,b;
static uint16_t frame[MAX_W*VIEW_H+2],depth[MAX_W*VIEW_H];

static void capture(const char *name,int width)
{
    assert(frame[0]==0xbeef && frame[1+width*VIEW_H]==0xbeef);
    char path[64];
    snprintf(path,sizeof(path),"out/%s-%d.ppm",name,width*2);
    FILE *file=fopen(path,"wb");
    assert(file);
    fprintf(file,"P6\n%d 240\n255\n",width*2);
    for (int y=0;y<240;y++) for (int x=0;x<width*2;x++) {
        int c=frame[1+y/2*width+x/2];
        fputc((c>>11)*255/31,file);
        fputc(((c>>5)&63)*255/63,file);
        fputc((c&31)*255/31,file);
    }
    assert(!fclose(file));
}

static void shaft(void)
{
    // One skylight at a section corner. The shaft is open above the cache.
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        a.block[z][x][3]=ROCK;
        a.block[z][x][9]=ROCK;
    }
    a.block[15][15][9]=AIR;
    assert(mesh_build(&a));
    for (int step=1;step<=8;step++) {
        assert(a.sky[15][15+step][4]==8-step);
        assert(a.sky[15-step][15][6]==8-step);
    }
    assert(a.sky[17][17][6]==4);
    int p[]={15,9,15};
    memcpy(b.block,a.block,sizeof(a.block));
    b.block[15][15][9]=ROCK;
    assert(mesh_update(&b,&a,p));
    assert(!b.sky[15][16][4] && !b.sky[17][17][6]);
    assert(mesh_update(&a,&b,p) && a.sky[17][17][6]==4);
    // Block the entire east side except a gap, then close the gap.
    for (int z=0;z<SZ;z++) for (int y=4;y<=8;y++) b.block[z][16][y]=ROCK;
    b.block[15][15][9]=AIR;
    b.block[16][16][6]=AIR;
    assert(mesh_build(&b) && b.sky[15][17][6]==4 && b.sky[15][17][5]==3);
    b.block[16][16][6]=ROCK;
    assert(mesh_build(&b) && !b.sky[15][17][6]);
    memset(b.above,1,sizeof(b.above));
    assert(mesh_window(&b) && !b.sky[15][14][6]);
}

int main(void)
{
    textures_init();
    shaft();
    for (int x=0;x<SX;x++) for (int y=4;y<9;y++)
        a.block[20][x][y]=ROCK;
    assert(mesh_build(&a));
    for (int width=120;width<=160;width+=40) {
        frame[0]=frame[1+width*VIEW_H]=0xbeef;
        uint16_t *rgb=frame+1;
        for (int row=0;row<3;row++) {
            title_screen(rgb,width,row,true,false,false,false);
            assert(rgb[(45+17*row)*width+width/2]==0x2c8b);
        }
        title_screen(rgb,width,0,false,false,false,true);
        capture("title",width);
        Camera c={15.5f,6.5f,9.5f,0,-.25f};
        daylight(255);
        render(&a,c,width,rgb,depth);
        unsigned day=rgb[101*width+width/2+31];
        strike_hand(rgb,width,0,0);
        capture("shaft",width);
        daylight(80);
        render(&a,c,width,rgb,depth);
        assert(day>rgb[101*width+width/2+31]);
        daylight(255);
        for (int k=0;k<=100;k++) {
            float t=k*.01f;
            for (int tool=0;tool<=3;tool++) strike_hand(rgb,width,tool,t);
            held_block(rgb,width,GRASS,t);
            assert(frame[0]==0xbeef && frame[1+width*VIEW_H]==0xbeef);
        }
        render(&a,c,width,rgb,depth);
        held_block(rgb,width,GRASS,0);
        capture("held",width);
    }
    puts("Title, 3D arm, shaft, occlusion, closure, night and section seams OK");
}
