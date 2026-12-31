#include "survival.h"
#include "output.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static World a,b;
static uint16_t color[MAX_W*VIEW_H+2],depth[MAX_W*VIEW_H];

static void actions(void)
{
    Mining m={0};
    Hit h={.material=ROCK};
    assert(!mine_tick(&m,NULL,&h,120));
    assert(!mine_tick(&m,NULL,NULL,20) && !mine_cracks(&m));
    assert(!mine_tick(&m,NULL,&h,250));
    h.material=LOG;
    assert(!mine_tick(&m,NULL,&h,50) && m.elapsed==50);
    h.cell[2]++;
    for (int i=0;i<10;i++) {
        assert(!mine_tick(&m,NULL,&h,i?30:1));
        assert(mine_cracks(&m)==(unsigned)i+1);
    }
    assert(mine_tick(&m,NULL,&h,29) && mine_cracks(&m)==10);
    assert(!mine_tick(&m,NULL,&h,500));
    Pack p={0};
    p.qty[WOOD_PICK]=1;
    assert(!mine_tool(&p,COPPER) && mine_tool(&p,ROCK)==WOOD_PICK);
    assert(!mine_tick(&m,&p,&h,949) && mine_tick(&m,&p,&h,1));
}

#ifdef PREVIEW
static void capture(int w,int frame)
{
    char path[96];
    snprintf(path,sizeof(path),"out/strike%d-%03d.ppm",w,frame);
    FILE *fp=fopen(path,"wb");
    assert(fp);
    fprintf(fp,"P6\n%d 240\n255\n",w*2);
    uint16_t row[2*MAX_W];
    for(int y=0;y<240;y++) {
        output_row(row,color+1,w*2,y,0,0);
        for (int x=0;x<w*2;x++) {
            unsigned q=__builtin_bswap16(row[x]);
            fputc((q>>11)*255/31,fp); fputc(((q>>5)&63)*255/63,fp); fputc((q&31)*255/31,fp);
        }
    }
    assert(!fclose(fp));
}
#endif

static void sequence(int width,int mat)
{
    assert(world_generate(&a,VALLEY));
    a.block[43][32][13]=mat;
    a.block[43][32][14]=SAND;
    assert(mesh_build(&a));
    Player p={.pos={32.5f,13,41.45f},.pitch=-.56f};
    Camera c=eyes(&p);
    Hit h;
    assert(pick(&a,c,5,&h) && h.material==mat);
    Pack pack={0};
    pack.qty[STONE_PICK]=10;
    Mining m={0};
    int broken=-1;
    World *w=&a;
    for (int i=0;i<46;i++) {
        int ms=i*40-320;
        if (ms>=0 && broken<0 && mine_tick(&m,&pack,&h,ms?40:0)) {
            assert(ms>=m.required && edit(&a,&b,&p,false,AIR));
            assert(b.slides[0].count==1 && b.slides[0].drop==1);
            broken=i;
            w=&b;
            m=(Mining){0};
        }
        if (broken>=0) w->slides[0].age=(i-broken)*.04f;
        color[0]=color[width*VIEW_H+1]=0xbeef;
        render(w,c,width,color+1,depth);
        if (broken<0) {
            assert(w->block[43][32][13]==mat);
            target_face(c,width,color+1,depth,h.cell,h.normal,mine_cracks(&m),mat);
            if (m.required) strike_chips(c,width,color+1,depth,h.distance,mat,m.elapsed);
        } else fragments(c,width,color+1,depth,(Debris){32.5f,13.5f,43.5f,w->slides[0].age,mat});
        strike_hand(color+1,width,m.required && mat==ROCK?2:0,fabsf(sinf(m.elapsed*.01309f)));
        if (m.required) for (int x=0;x<30;x++)
            color[1+68*width+width/2-15+x]=x*m.required<30*m.elapsed?0xffec:0x1082;
        assert(color[0]==0xbeef && color[width*VIEW_H+1]==0xbeef);
#ifdef PREVIEW
        capture(width,i);
#endif
    }
    assert(broken>0 && !sand_offset(w->slides[0]));
    assert(w->block[43][32][13]==SAND && !w->block[43][32][14]);
    assert(edit(w,&a,&p,false,AIR) && !a.slides[0].count);
}

static void costs(void)
{
    Pack p={0};
    Hit h={.material=ROCK};
    Mining m={0};
    assert(!mine_tick(&m,&p,&h,40));
    assert(!mine_tick(&m,&p,NULL,40) && !m.required);
    assert(mine_tick(&m,&p,&h,280));
    assert(pack_edit(&p,h.material,false)==TOOL && !p.qty[ROCK]);
    p.qty[STONE_PICK]=2;
    for (int n=0;n<20;n++) {
        assert(!mine_tick(&m,&p,&h,40));
        assert(p.qty[STONE_PICK]==2 && p.qty[ROCK]==0);
    }
    assert(mine_tick(&m,&p,&h,50));
    assert(!pack_edit(&p,h.material,false));
    assert(p.qty[STONE_PICK]==1 && p.qty[ROCK]==1);
    assert(!mine_tick(&m,&p,&h,50));
}

// Check that the landing cell does not render a second sand block in flight.
static void falling_depth(void)
{
    memset(&a,0,sizeof(a));
    a.block[20][16][7]=ROCK;
    a.block[20][16][14]=LOG;
    a.block[20][16][15]=a.block[20][16][16]=SAND;
    assert(mesh_build(&a));
    Player p={.pos={16.5f,13,16.5f}};
    assert(edit(&a,&b,&p,false,AIR));
    assert(b.slides[0].count==2 && b.slides[0].drop==7);
    unsigned center=60*160+80;
    for (int step=0;step<=2;step++) {
        b.slides[0].age=step*.375f;
        float offset=sand_offset(b.slides[0]);
        Camera c={16.5f,8.5f+offset,16.5f,0,0};
        render(&b,c,160,color+1,depth);
        assert(depth[center]>3420 && depth[center]<3435);
        c.y=8.5f;
        render(&b,c,160,color+1,depth);
        if (step<2) assert(!depth[center]);
        else assert(depth[center]>3420 && depth[center]<3435);
    }
    // A distant edit must restore the previous column to the static mesh.
    memcpy(a.block,b.block,sizeof(a.block));
    a.block[54][54][10]=LOG;
    assert(mesh_update(&a,&b,(int[]){54,10,54}) && !a.slides[0].count);
    memcpy(b.block,a.block,sizeof(b.block));
    assert(mesh_build(&b) && b.count==a.count);
    assert(!memcmp(a.faces,b.faces,a.count*sizeof(Quad)));
    assert(!memcmp(a.shade,b.shade,a.count));
}

int main(void)
{
    textures_init();
    actions();
    costs();
    falling_depth();
    sequence(120,LOG);
    sequence(160,ROCK);
    puts("Tap, target change, latch, 10 crack stages, hand, pick and sand OK");
}
