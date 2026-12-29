#include "voxel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void reference_init(void);
Stats reference(const World *,Camera,int,uint16_t *,uint16_t *);

static World world;
static uint16_t color[19200],depth[19200],old_color[19200],old_depth[19200];

int main(void)
{
    textures_init();
    reference_init();
    int frames=0;
    for (int scene=0;scene<SCENES;scene++) {
        assert(world_generate(&world,scene));
        for (int i=0;i<160;i++) {
            Camera views[]={camera_path(scene,i*.25f),
                {1+((i*113)%620)*.1f,1+((i*71)%300)*.1f,1+((i*29)%620)*.1f,
                 i*.11f,-1.48f+(i%60)*.05f}};
            for (int v=0;v<2;v++) for (int width=120;width<=160;width+=40) {
                render(&world,views[v],width,color,depth);
                reference(&world,views[v],width,old_color,old_depth);
                size_t bytes=width*VIEW_H*sizeof(*depth);
                assert(!memcmp(color,old_color,bytes) && !memcmp(depth,old_depth,bytes));
                frames++;
            }
        }
    }
    printf("%d matching color and depth frames\n",frames);
}
