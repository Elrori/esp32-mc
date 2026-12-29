#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static World a,b;
static Frontier f;
static Survival s;
static uint16_t rgb[MAX_W*VIEW_H],depth[MAX_W*VIEW_H];

static void settings(void)
{
    Video v={0};
    assert(video_load(&v,"VIDEO.CFG") && v.light==LIGHT_HIGH);
    for (int mode=0;mode<3;mode++) {
        Video next={mode,mode,mode&1};
        assert(video_save(next,"VIDEO.CFG") && video_load(&v,"VIDEO.CFG"));
        assert(!memcmp(&next,&v,sizeof(v)));
        video_set(v);
        for (int w=120;w<=160;w+=40)
            for (int row=0;row<3;row++) video_screen(rgb,w,v,row,row);
        memset(a.block,0,sizeof(a.block));
        for (int i=0;i<32;i++) a.block[0][i][15]=TORCH;
        assert(mesh_build(&a) && a.compact==(mode!=LIGHT_HIGH));
        a.block[0][31][15]=AIR;
        assert(mesh_build(&a) && a.compact==(mode==LIGHT_FAST));
    }
    assert(!video_save((Video){.light=255},"VIDEO.CFG"));
    FILE *fp=fopen("VIDEO.CFG","r+b");
    assert(fp && !fseek(fp,4,SEEK_SET) && fputc(1,fp)==1 && !fclose(fp));
    assert(!video_load(&v,"VIDEO.CFG") && v.light==LIGHT_FAST);
    textures_init();
    memset(a.block,0,sizeof(a.block));
    a.block[49][10][10]=ROCK;
    Camera cam={10.5f,10.5f,1,0,0};
    for (int r=0;r<3;r++) {
        video_set((Video){.range=r});
        assert(mesh_build(&a));
        render(&a,cam,160,rgb,depth);
        assert((depth[60*160+80]>0)==(r==0));
    }
    video_set((Video){0});
}

static void gravity(void)
{
    memset(&a,0,sizeof(a));
    Player p={.pos={32.5f,14,30.5f}};
    a.block[34][32][15]=LOG;
    a.block[33][32][12]=ROCK;
    assert(mesh_build(&a));
    assert(frontier_open(&f,824,"."));
    assert(frontier_edit(&f,&a,&b,-32,-32,&p,true,SAND));
    assert(b.block[33][32][13]==SAND && b.block[33][32][15]==AIR);
    assert(f.log[0].y==13);
    uint8_t *col=a.block[34][32];
    col[12]=ROCK;
    col[16]=col[17]=col[18]=SAND;
    assert(mesh_build(&a));
    assert(frontier_edit(&f,&a,&b,-32,-32,&p,false,AIR));
    assert(f.records==2 && f.count==7);
    for (int y=13;y<=18;y++) assert(b.block[34][32][y]==(y<=15?SAND:AIR));
    assert(frontier_open(&f,824,".") && f.records==2 && f.count==7);
    assert(frontier_append(&f,(Change){0,2,15,ICE}));
    assert(frontier_open(&f,824,".") && f.count==8 && f.records==3);
    assert(frontier_load(&f,&b,-32,-32));
    assert(b.block[34][32][15]==ICE && b.block[34][32][14]==SAND && !b.block[34][32][16]);

    assert(survival_open(&f,&s,825,"."));
    s.pack.qty[TORCH_ITEM]=3;
    f.count=MAX_CHANGES-1;
    assert(survival_edit(&f,&s,&a,&b,-32,-32,&p,false,AIR)==STORAGE);
    assert(!s.seq && !s.pack.qty[LOG]);
    f.count=0;
    assert(!survival_edit(&f,&s,&a,&b,-32,-32,&p,false,AIR));
    assert(survival_open(&f,&s,825,".") && s.seq==1 && f.count==6);
    assert(s.pack.qty[TORCH_ITEM]==3 && s.drops[0].mat==LOG);
    assert(frontier_load(&f,&b,-32,-32));
    for (int y=13;y<=18;y++) assert(b.block[34][32][y]==(y<=15?SAND:AIR));
    col[12]=AIR;
    assert(mesh_build(&a));
    assert(!frontier_edit(&f,&a,&b,-32,-32,&p,false,AIR));
}

int main(void)
{
    settings();
    gravity();
    puts("Video profiles, distance, mixed MC2 / SV4 falling columns and capacity OK");
}
