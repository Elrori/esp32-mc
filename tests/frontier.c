#include "frontier.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Frontier f,r;
static World w,stage;

int main(void)
{
    const char *file="out/000002db.MC1";
    remove(file);
    assert(frontier_open(&f,731,"out"));
    assert(frontier_load(&f,&w,-32,-32));
    assert(frontier_load(&f,&stage,-48,-16));
    for (int z=16;z<64;z++) for (int x=0;x<48;x++)
        assert(!memcmp(w.block[z][x],stage.block[z-16][x+16],SY));
    Player p;
    assert(spawn_player(&w,&p));
    p.pitch=-1.48f;
    assert(frontier_edit(&f,&w,&stage,-32,-32,&p,false,AIR));
    assert(f.count==1);
    assert(frontier_load(&f,&w,144,208));
    assert(frontier_open(&r,731,"out") && r.count==1);
    assert(frontier_load(&r,&w,-32,-32));
    assert(!memcmp(w.block,stage.block,sizeof(w.block)));
    assert(frontier_open(&r,732,NULL) && frontier_load(&r,&w,-32,-32));
    assert(memcmp(w.block,stage.block,sizeof(w.block)));
    FILE *fp=fopen(file,"ab");
    assert(fp && fwrite("bad",1,3,fp)==3 && !fclose(fp));
    assert(frontier_open(&r,731,"out") && r.count==1);
    assert(frontier_append(&r,(Change){-3,-1,15,BRICK}));
    assert(frontier_open(&r,731,"out") && r.count==2);
    assert(frontier_load(&r,&w,-32,-32) && w.block[31][29][15]==BRICK);
    fp=fopen(file,"r+b");
    assert(fp && !fseek(fp,40,SEEK_SET) && fputc(255,fp)==255 && !fclose(fp));
    assert(!frontier_open(&r,731,"out") && r.failed && r.count==1);
    assert(!frontier_append(&r,(Change){1,1,1,BRICK}));
    remove(file);
    assert(frontier_shift(19.5f)==-16 && frontier_shift(44)==16 && !frontier_shift(32));
    puts("Seed, overlap, eviction, replay, partial tail and CRC failure OK");
}
