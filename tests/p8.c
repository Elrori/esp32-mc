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

static void batches(void)
{
    static uint16_t other[MAX_W*VIEW_H],z[MAX_W*VIEW_H];
    for (int scene=0;scene<SCENES;scene++) {
        assert(world_generate(&a,scene));
        for (int i=0;i<48;i++) {
            int x=16+i%16,z0=16+i/16;
            a.block[z0][x][15]=i%3?TORCH:SLAB;
        }
        for (int mode=0;mode<3;mode++) {
            video_set((Video){mode,mode,mode==1});
            assert(mesh_build(&a) && a.batched);
            for (int n=0;n<40;n++) {
                int width=n%2?120:160;
                Camera c=camera_path(scene,n);
                if (n%4==0) c=(Camera){16+n%16,15.5f,16,n*.37f,(n%9-4)*.31f};
                size_t bytes=width*VIEW_H*sizeof(*z);
                render(&a,c,width,rgb,depth);
                a.batched=false;
                render(&a,c,width,other,z);
                a.batched=true;
                assert(!memcmp(depth,z,bytes) && !memcmp(rgb,other,bytes));
            }
        }
    }
    video_set((Video){0});
    puts("480 batched vs per-face frames match across settings");
}

static void reach(void)
{
    memset(&a,0,sizeof(a));
    a.block[20][16][9]=ROCK;
    for (int z=0;z<SZ;z++) a.block[z][16][7]=ROCK;
    for (int r=0;r<3;r++) {
        video_set((Video){.range=r});
        assert(mesh_build(&a));
        Player p={.pos={16.5f,8,16.5f},.grounded=true};
        Hit h;
        assert(pick(&a,eyes(&p),5,&h) && h.cell[2]==20 && h.distance==3.5f);
        for (int i=0;i<40;i++) player_step(&a,&p,(Motion){.forward=1});
        assert(p.pos[2]>19.69f && p.pos[2]<19.71f);
    }
    video_set((Video){0});
}

static void truncated(void)
{
    // Drop the final byte of a real column update. The previous record
    // must survive but no partially replayed column may appear.
    FILE *src=fopen("00000338.MC2","rb");
    uint8_t raw[48];
    assert(src && fread(raw,1,sizeof(raw),src)==sizeof(raw) && !fclose(src));
    FILE *dst=fopen("tail/00000338.MC2","wb");
    assert(dst && fwrite(raw,1,47,dst)==47 && !fclose(dst));
    assert(frontier_open(&f,824,"tail") && f.count==1 && f.records==1);
    assert(frontier_append(&f,(Change){1,1,20,BRICK}));
    assert(frontier_open(&f,824,"tail") && f.count==2 && f.log[1].mat==BRICK);
    raw[47]^=1;
    dst=fopen("tail/00000338.MC2","wb");
    assert(dst && fwrite(raw,1,48,dst)==48 && !fclose(dst));
    assert(!frontier_open(&f,824,"tail") && f.failed && f.count==1);
}

int main(int argc,char **argv)
{
    if (argc==2) {
        assert(frontier_open(&f,824,".") && frontier_load(&f,&a,-32,-32));
        assert(frontier_open(&f,824,argv[1]) && frontier_load(&f,&b,-32,-32));
        assert(!memcmp(a.block,b.block,sizeof(a.block)));
        assert(!memcmp(a.local,b.local,sizeof(a.local)));
        puts("Compacted sand transaction matches original");
        return 0;
    }
    settings();
    batches();
    reach();
    gravity();
    truncated();
    puts("Video profiles, distance, mixed MC2 / SV4 falling columns and capacity OK");
}
