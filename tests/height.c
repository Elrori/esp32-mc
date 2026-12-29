#include <math.h>
#include "frontier.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Frontier f;
static World a,b;

static void windows(void)
{
    assert(frontier_open(&f,731,NULL));
    assert(!frontier_window(&f,&a,0,-80,0));
    assert(!frontier_window(&f,&a,0,304,0));
    assert(!frontier_window(&f,&a,0,-63,0));
    assert(frontier_window(&f,&a,-32,-64,-32));
    assert(f.misses==32 && !f.hits);
    int ore=0,cave=0;
    for (int z=0;z<64;z++) for (int x=0;x<64;x++) {
        assert(a.block[z][x][0]==ROCK);
        for (int y=1;y<32;y++) {
            ore+=a.block[z][x][y]==COPPER;
            cave+=a.block[z][x][y]==AIR;
        }
    }
    assert(ore && cave);
    for (int y=-48;y<=288;y+=16) {
        unsigned before=f.hits;
        assert(frontier_window(&f,&b,-32,y,-32));
        assert(f.hits-before>=16 && f.used<=PAGES);
        for (int z=0;z<64;z++) for (int x=0;x<64;x++)
            assert(!memcmp(a.block[z][x]+16,b.block[z][x],16));
        a=b;
    }
    assert(!a.count && !f.used);
    assert(frontier_window(&f,&a,-LIMIT,0,LIMIT-SZ));
    assert(frontier_window(&f,&a,LIMIT-SX,0,-LIMIT));
    assert(!frontier_vertical(-64,2) && !frontier_vertical(288,30));
    assert(frontier_vertical(0,6.9f)==-16 && frontier_vertical(0,24)==16);
    printf("384 layers, ore=%d cave=%d cache=%u/%u\n",ore,cave,f.hits,f.misses);
}

static void flight(void)
{
    assert(frontier_open(&f,731,NULL));
    assert(frontier_load(&f,&a,-32,-32));
    Player p;
    assert(spawn_player(&a,&p));
    int origin=0;
    for (int i=0;i<2200;i++) {
        player_hover(&a,&p,(Motion){0},i<1100?1:-1);
        int dy=frontier_vertical(origin,p.pos[1]);
        if (dy) {
            float old=p.pos[1]+origin;
            origin+=dy;
            assert(frontier_window(&f,&a,-32,origin,-32));
            p.pos[1]-=dy;
            assert(fabsf(p.pos[1]+origin-old)<.00004f);
        }
        if (i==1099) assert(origin==288 && p.pos[1]==30.25f);
    }
    assert(origin==0 && p.pos[1]==8);
}

static void shaft(void)
{
    World *current=&a,*next=&b;
    assert(frontier_open(&f,731,NULL));
    assert(frontier_load(&f,current,-32,-32));
    Player p;
    assert(spawn_player(current,&p));
    p.pitch=-1.48f;
    int origin=0;
    for (int i=0;i<3000;i++) {
        int dy=frontier_vertical(origin,p.pos[1]);
        if (dy) {
            origin+=dy;
            assert(frontier_window(&f,current,-32,origin,-32));
            p.pos[1]-=dy;
        }
        if (p.grounded) {
            if (!frontier_edit(&f,current,next,-32,-32,&p,false,AIR)) break;
            World *tmp=current;
            current=next;
            next=tmp;
        }
        player_step(current,&p,(Motion){0});
    }
    assert(p.grounded && p.pos[1]+origin==MIN_Y+1);
    assert(frontier_window(&f,next,-32,MIN_Y,-32));
    assert(!memcmp(current->block,next->block,sizeof(a.block)));
    printf("Shaft reached Y=%d after %u edits\n",origin+(int)p.pos[1],f.count);
}

static void journal(void)
{
    const char *path="out/00000001.MC2";
    remove(path);
    assert(frontier_open(&f,1,"out"));
    assert(!frontier_append(&f,(Change){0,0,-64,AIR}));
    assert(!frontier_append(&f,(Change){0,0,320,LOG}));
    assert(frontier_append(&f,(Change){-1,1,-63,LOG}));
    assert(frontier_append(&f,(Change){-1,1,319,ROCK}));
    assert(frontier_append(&f,(Change){-1,1,319,BRICK}));
    assert(frontier_open(&f,1,"out") && f.count==3);
    assert(frontier_window(&f,&a,-16,288,0) && a.block[1][15][31]==BRICK);
    assert(frontier_window(&f,&a,-16,-64,0) && a.block[1][15][1]==LOG);
    remove(path);
}

static void legacy(void)
{
    const char *old="out/000002db.MC1",*next="out/000002db.MC2";
    const unsigned char bytes[]={219,2,0,0,0,0,0,0,255,255,255,255,0,0,0,0,30,9,77,1,118,110,49,254};
    remove(next);
    FILE *fp=fopen(old,"wb");
    assert(fp && fwrite(bytes,1,24,fp)==24 && !fclose(fp));
    assert(frontier_open(&f,731,"out") && f.classic && f.legacy==1);
    assert(frontier_load(&f,&a,-32,-32) && a.block[32][31][30]==BRICK);
    assert(frontier_append(&f,(Change){-1,0,30,AIR}));
    assert(frontier_open(&f,731,"out") && f.count==2);
    assert(frontier_load(&f,&a,-32,-32) && a.block[32][31][30]==AIR);
    unsigned char check[24];
    fp=fopen(old,"rb");
    assert(fp && fread(check,1,24,fp)==24 && fgetc(fp)==EOF && !fclose(fp));
    assert(!memcmp(bytes,check,24));
    remove(old); remove(next);
}

int main(void)
{
    windows();
    flight();
    shaft();
    journal();
    legacy();
}
