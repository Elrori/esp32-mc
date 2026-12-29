#include "survival.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Frontier f;
static Survival s;
static World a,b;
int main(void)
{
    assert(survival_open(&f,&s,5,"out"));
    Hit h={.material=LOG};
    Mining m={0};
    assert(!mine_tick(&m,&s.pack,&h,900));
    h.cell[0]++;
    assert(!mine_tick(&m,&s.pack,&h,100) && m.elapsed==100);
    assert(!mine_tick(&m,&s.pack,NULL,30) && !m.required);
    assert(mine_tick(&m,&s.pack,&h,950));
    assert(sunlight(0)==255 && sunlight(6000)==80 && sunlight(3000)==sunlight(9000));
    assert(!fall_damage(&s.life,3) && fall_damage(&s.life,9) && s.life.hp==14);
    s.life.clock=6000;
    Player p={.pos={32.5f,8,32.5f}};
    a.block[36][32][9]=LOG;
    assert(mesh_build(&a));
    assert(!survival_edit(&f,&s,&a,&b,-32,-32,&p,false,AIR));
    assert(!s.pack.qty[LOG] && pickup_index(&s,&p,-32,0,-32)==-1);
    assert(survival_open(&f,&s,5,"out") && s.life.hp==14 && s.life.clock==6000);
    p.pos[2]+=3;
    assert(pickup_index(&s,&p,-32,0,-32)==0);
    assert(!survival_action(&f,&s,(Menu){PICKUP,0}));
    assert(survival_open(&f,&s,5,"out") && s.pack.qty[LOG]==1 && !s.drops[0].mat);
    assert(survival_action(&f,&s,(Menu){PICKUP,0})==UNUSABLE);
    p.pos[2]-=3;
    s.pack.qty[KILN]=1;
    assert(!survival_edit(&f,&s,&a,&b,-32,-32,&p,true,KILN));
    assert(survival_open(&f,&s,5,"out") && s.kiln.mat==FURNACE);
    assert(nearby(&s.kiln,&p,-32,0,-32,4));
    assert(survival_edit(&f,&s,&b,&a,-32,-32,&p,true,KILN)==OCCUPIED);
    s.pack.qty[COPPER]=1;
    assert(!survival_action(&f,&s,(Menu){FIRE,1}));
    assert(survival_edit(&f,&s,&b,&a,-32,-32,&p,false,AIR)==WAIT);
    s.pack.ticks=0;
    assert(!survival_action(&f,&s,(Menu){FINISH,0}));
    assert(!survival_edit(&f,&s,&b,&a,-32,-32,&p,false,AIR));
    assert(survival_open(&f,&s,5,"out") && !s.kiln.mat && s.pack.qty[BAR]==1);
    assert(fall_damage(&s.life,30) && !s.life.hp);
    puts("Mining, falls, daylight, pickups and kiln replay OK");
}
