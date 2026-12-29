#include <voxel.h>
#include <stdio.h>
#include <time.h>
#include <assert.h>
#include <string.h>

static World w;
static uint16_t colors[2][MAX_W*VIEW_H],z[2][MAX_W*VIEW_H];
void clear_init(void);
Stats clear_render(const World *,Camera,int,uint16_t*,uint16_t*);
int main(void){
    textures_init(); clear_init();
    for(int scene=0;scene<3;scene++){
        assert(world_generate(&w,scene));
        double dt[2]={0};
        int changed=0;
        for(int i=0;i<400;i++){
            Camera c=camera_path(scene,.1f*i);
            for(int j=0;j<2;j++){
                int k=(i+j)%2;
                clock_t start=clock();
                (k?clear_render:render)(&w,c,160,colors[k],z[k]);
                dt[k]+=(double)(clock()-start)/CLOCKS_PER_SEC;
            }
            assert(!memcmp(z[0],z[1],sizeof(z[0])));
            for(int j=0;j<MAX_W*VIEW_H;j++) changed+=colors[0][j]!=colors[1][j];
        }
        if (scene==VALLEY || scene==FOREST) assert(changed);
        printf("scene=%d fog=%.3f clear=%.3f ms/frame changed=%.2f%%\n",scene,dt[0]*2.5,dt[1]*2.5,changed/76800.);
    }
}
