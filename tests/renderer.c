#include "voxel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static World w;
static uint16_t rgb[MAX_W*VIEW_H], depth[MAX_W*VIEW_H];

static void mesh_tests(void)
{
    assert(mesh_build(&w) && !w.count);
    w.block[1][15][1]=ROCK;
    w.block[1][16][1]=ROCK;
    assert(mesh_build(&w) && w.count==10 && w.exposed==10);
    w.block[1][15][1]=AIR;
    w.block[1][17][1]=ROCK;
    assert(mesh_build(&w) && w.count==6 && w.exposed==10);
    w.block[1][17][1]=GRASS;
    assert(mesh_build(&w) && w.count==10);
    for (int z=0;z<32;z++) for (int x=0;x<32;x++) for (int y=0;y<32;y++)
        w.block[z][x][y]=(x+y+z)&1;
    assert(!mesh_build(&w) && w.count==MAX_QUADS);
}

static void depth_test(void)
{
    w.faces[0]=(Quad){{0,0,6},2,8,8,ROCK,-1};
    w.faces[1]=(Quad){{0,0,4},2,8,8,GRASS,-1};
    w.count=2; w.groups=1; w.group[0]=(Group){{8,8,8},0,2};
    Camera c={4,4,2,0,0};
    render(&w,c,160,rgb,depth);
    for (int i=0;i<160*120;i++) assert(depth[i]==6000);
    uint16_t sample=rgb[80+160*60];
    Quad q=w.faces[1]; w.faces[1]=w.faces[0]; w.faces[0]=q;
    render(&w,c,160,rgb,depth);
    assert(rgb[80+160*60]==sample);
    c.z=3.9f;
    render(&w,c,160,rgb,depth);
    assert(depth[80+160*60]>5700 && depth[80+160*60]<5720);
    c.yaw=.82f;
    render(&w,c,160,rgb,depth);
    int near=0;
    for (int i=0;i<160*120;i++) {
        assert(depth[i]<=60001);
        near+=depth[i]>10000;
    }
    assert(near>0);
}

static void image(int scene,int width)
{
    char path[64];
    snprintf(path,sizeof(path),scene>=10?"out/range-%d-%d.ppm":"out/scene-%d-%d.ppm",scene,width*2);
    FILE *f=fopen(path,"wb");
    assert(f);
    fprintf(f,"P6\n%d %d\n255\n",width*2,VIEW_H*2);
    for (int y=0;y<VIEW_H*2;y++) for (int x=0;x<width*2;x++) {
        uint16_t c=rgb[(y/2)*width+x/2];
        fputc((c>>11)*255/31,f);
        fputc(((c>>5)&63)*255/63,f);
        fputc((c&31)*255/31,f);
    }
    fclose(f);
}

// Same path and mesh for all three cutoffs. Compare workload, not host FPS.
static void distances(int scene)
{
    unsigned previous=~0u;
    for (int range=0;range<3;range++) {
        w.video.range=range;
        unsigned total=0,peak=0;
        for (int frame=0;frame<160;frame++) {
            Camera c=camera_path(scene,frame*.25f);
            Stats stats=render(&w,c,160,rgb,depth);
            if (scene==FOREST && frame==0) image(10+range,160);
            total+=stats.submitted;
            if (stats.submitted>peak) peak=stats.submitted;
        }
        assert(total && total<=previous);
        previous=total;
        printf("scene=%d range=%d avg=%.1f peak=%u\n",scene,range,total/160.,peak);
    }
    w.video.range=0;
}

int main(void)
{
    textures_init();
    mesh_tests();
    depth_test();
    for (int s=0;s<SCENES;s++) {
        assert(world_generate(&w,s));
        if (s!=PLAIN) distances(s);
        unsigned area=0;
        for (unsigned i=0;i<w.count;i++) area+=w.faces[i].du*w.faces[i].dv;
        assert(area==w.exposed);
        for (int width=120;width<=160;width+=40) {
            unsigned peak=0;
            for (int i=0;i<160;i++) {
                Camera c=camera_path(s,i*.25f);
                Stats st=render(&w,c,width,rgb,depth);
                if (!i) image(s,width);
                assert(st.submitted>0 && st.shaded>0);
                if (st.submitted>peak) peak=st.submitted;
                for (int j=0;j<width*VIEW_H;j++) assert(depth[j]<=60001);
            }
            printf("scene=%d width=%d exposed=%u quads=%u peak=%u\n",
                   s,width,w.exposed,w.count,peak);
        }
    }
}
