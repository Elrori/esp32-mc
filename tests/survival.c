#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Frontier f;
static Survival s;
static World w,stage;

static void progression(void)
{
    Pack p;
    pack_start(&p);
    assert(pack_edit(&p,ROCK,false)==TOOL && pack_edit(&p,LOG,true)==NEED);
    for (int i=0;i<7;i++) assert(!pack_edit(&p,LOG,false));
    assert(!pack_action(&p,(Menu){MAKE,0}) && p.qty[WOOD_PICK]==18);
    assert(pack_edit(&p,COPPER,false)==TOOL);
    for (int i=0;i<8;i++) assert(!pack_edit(&p,ROCK,false));
    assert(p.qty[WOOD_PICK]==10);
    assert(!pack_action(&p,(Menu){MAKE,1}));
    assert(!pack_edit(&p,GRASS,false) && !pack_edit(&p,EARTH,false));
    assert(!pack_action(&p,(Menu){MAKE,2}));
    for (int i=0;i<3;i++) {
        assert(!pack_edit(&p,COPPER,false));
        assert(!pack_action(&p,(Menu){FIRE,1}));
        assert(pack_action(&p,(Menu){FINISH,0})==WAIT);
        assert(pack_action(&p,(Menu){FIRE,0})==WAIT);
        p.ticks=0;
        assert(!pack_action(&p,(Menu){FINISH,0}));
        assert(pack_action(&p,(Menu){FINISH,0})==WAIT);
    }
    assert(p.qty[STONE_PICK]==45 && p.food==9);
    assert(!pack_action(&p,(Menu){MAKE,3}) && p.qty[METAL_PICK]==96);
    assert(!pack_edit(&p,PINE,false) && !pack_action(&p,(Menu){BAG,7}) && p.food==12);
    p.qty[ROCK]=STACK;
    Pack old=p;
    assert(pack_edit(&p,ROCK,false)==FULL && !memcmp(&old,&p,sizeof(p)));
    for (int width=120;width<=160;width+=40) {
        uint16_t pixels[width*120+2];
        pixels[0]=pixels[width*120+1]=123;
        for (int tab=0;tab<TABS;tab++) for (int i=0;i<menu_count(tab);i++)
            bag_screen(pixels+1,width,&p,(Menu){tab,i},OKAY);
        bag_hud(pixels+1,width,&p,4,hotbar[4],STORAGE);
        assert(pixels[0]==123 && pixels[width*120+1]==123);
    }
}

int main(void)
{
    progression();
    assert(survival_open(&f,&s,731,"out"));
    assert(frontier_load(&f,&w,-32,-32));
    Player p;
    assert(spawn_player(&w,&p));
    p.pitch=-1.48f;
    p.yaw=3.14159265f;
    assert(survival_edit(&f,&s,&w,&stage,-32,-32,&p,true,SAND)==NEED);
    assert(!survival_edit(&f,&s,&w,&stage,-32,-32,&p,false,SAND));
    assert(s.seq==1 && s.pack.qty[SAND]==1);
    FILE *fp=fopen(f.path,"ab");
    assert(fp && fwrite("cut",1,3,fp)==3 && !fclose(fp));
    assert(survival_open(&f,&s,731,"out") && s.seq==1 && s.pack.qty[SAND]==1);
    assert(frontier_load(&f,&w,-32,-32));
    assert(!memcmp(w.block,stage.block,sizeof(w.block)));
    assert(!survival_edit(&f,&s,&w,&stage,-32,-32,&p,true,SAND));
    assert(!s.pack.qty[SAND] && s.seq==2);
    assert(survival_edit(&f,&s,&stage,&w,-32,-32,&p,true,SAND)==NEED);
    s.pack.qty[SAND]=1;
    assert(survival_edit(&f,&s,&stage,&w,-32,-32,&p,true,SAND)==OCCUPIED);
    assert(s.pack.qty[SAND]==1 && f.count==2);
    s.pack.qty[KILN]=s.pack.qty[LOG]=s.pack.qty[COPPER]=1;
    assert(!survival_action(&f,&s,(Menu){FIRE,1}));
    assert(survival_open(&f,&s,731,"out") && s.pack.ticks==100 && !s.pack.qty[LOG]);
    s.pack.ticks=0;
    assert(!survival_action(&f,&s,(Menu){FINISH,0}));
    assert(survival_open(&f,&s,731,"out") && s.pack.qty[BAR]==1 && !s.pack.product);
    fp=fopen(f.path,"r+b");
    assert(fp && !fseek(fp,192,SEEK_SET) && fputc(0,fp)==0 && !fclose(fp));
    assert(!survival_open(&f,&s,731,"out") && f.failed && s.seq==3 && !s.pack.qty[BAR]);
    s.pack.ticks=0;
    assert(survival_action(&f,&s,(Menu){FINISH,0})==STORAGE && !s.pack.qty[BAR]);
    assert(survival_open(&f,&s,731,"out/missing"));
    assert(survival_edit(&f,&s,&stage,&w,-32,-32,&p,false,SAND)==STORAGE);
    assert(!s.pack.qty[SAND] && !s.seq && !f.count);
    puts("survival progression, UI, edit and replay OK");
}
