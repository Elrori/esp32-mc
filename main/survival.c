#include "survival.h"
#include <string.h>

const Item items[ITEM_COUNT]={
    [EARTH]={"SOIL",0xb389,STACK}, [SAND]={"SAND",0xf6ca,STACK},
    [LOG]={"LOG",0xd449,STACK}, [ROCK]={"STONE",0xb5da,STACK},
    [BRICK]={"BRICK",0xf34a,STACK}, [COPPER]={"ORE",0xfca8,STACK},
    [FRUIT]={"BERRY",0xf26e,STACK}, [MEAL]={"JAM",0xf9f7,STACK},
    [BAR]={"INGOT",0xfd6c,STACK}, [WOOD_PICK]={"WOOD PICK",0xce0b,18},
    [STONE_PICK]={"STONE PICK",0xc65a,48}, [METAL_PICK]={"COPPER PICK",0x4ed8,96},
    [KILN]={"KILN",0xfba7,1}
};
const char *const notices[]={"","NEED MATERIAL","STACK FULL","NEED PICK","NO TARGET",
                              "BLOCKED","KILN BUSY","SAVE ERROR","FULL ENERGY","CANNOT USE"};
const uint8_t hotbar[BAR_SIZE]={EARTH,SAND,LOG,ROCK,BRICK};
static const uint8_t bag_ids[]={EARTH,SAND,LOG,ROCK,BRICK,COPPER,BAR,FRUIT,MEAL,
                                 WOOD_PICK,STONE_PICK,METAL_PICK,KILN};
static const Recipe craft[]={
    {WOOD_PICK,18,LOG,2,0,0}, {STONE_PICK,48,ROCK,3,LOG,1},
    {KILN,1,ROCK,5,EARTH,2}, {METAL_PICK,96,BAR,3,LOG,1}
};
static const Recipe fire[]={
    {BRICK,3,EARTH,2,LOG,1}, {BAR,1,COPPER,1,LOG,1}, {MEAL,1,FRUIT,2,LOG,1}
};
#define LEN(a) ((int)(sizeof(a)/sizeof(*(a))))

void pack_start(Pack *p)
{
    *p=(Pack){.food=12};
}

bool pack_valid(const Pack *p)
{
    if (p->food>12 || p->effort>=6 || p->ticks>COOK_TICKS) return false;
    for (int i=0;i<ITEM_COUNT;i++) if (p->qty[i]>items[i].limit) return false;
    if (!p->product) return !p->ticks;
    for (int i=0;i<LEN(fire);i++)
        if (p->product==fire[i].out) return p->qty[KILN]!=0;
    return false;
}

int menu_count(int tab)
{
    return tab==BAG?LEN(bag_ids):tab==MAKE?LEN(craft):tab==FIRE?LEN(fire):0;
}

const Recipe *recipe_at(Menu m)
{
    if (m.row<0 || m.row>=menu_count(m.tab)) return NULL;
    return m.tab==MAKE?&craft[m.row]:m.tab==FIRE?&fire[m.row]:NULL;
}

int menu_item(Menu m)
{
    if (m.row<0 || m.row>=menu_count(m.tab)) return 0;
    return m.tab==BAG?bag_ids[m.row]:recipe_at(m)->out;
}

static int add(Pack *p,int item,int amount)
{
    if (amount+p->qty[item]>items[item].limit) return FULL;
    p->qty[item]+=amount;
    return OKAY;
}

// All failed actions leave the input state intact.
int pack_action(Pack *p,Menu m)
{
    if (m.tab==FINISH) {
        if (!p->product || p->ticks) return WAIT;
        for (int i=0;i<LEN(fire);i++) if (fire[i].out==p->product) {
            if (add(p,p->product,fire[i].num)) return FULL;
            p->product=0;
            return OKAY;
        }
        return UNUSABLE;
    }
    int item=menu_item(m);
    if (!item) return UNUSABLE;
    if (m.tab==BAG) {
        if (item!=FRUIT && item!=MEAL) return UNUSABLE;
        if (!p->qty[item]) return NEED;
        if (p->food>=12) return SATIATED;
        p->qty[item]--;
        int energy=p->food+(item==MEAL?9:3);
        p->food=energy>12?12:energy;
        return OKAY;
    }
    const Recipe *r=recipe_at(m);
    if (m.tab==FIRE && !p->qty[KILN]) return NEED;
    if (m.tab==FIRE && p->product) return WAIT;
    if (p->qty[r->a]<r->na || p->qty[r->b]<r->nb) return NEED;
    if (p->qty[item]+r->num>items[item].limit) return FULL;
    p->qty[r->a]-=r->na;
    p->qty[r->b]-=r->nb;
    if (m.tab==MAKE) p->qty[item]+=r->num;
    else { p->product=item; p->ticks=COOK_TICKS; }
    return OKAY;
}

int pack_edit(Pack *p,unsigned mat,bool place)
{
    if (place) {
        for (int i=0;i<BAR_SIZE;i++) if (hotbar[i]==mat) {
            if (!p->qty[mat]) return NEED;
            p->qty[mat]--;
            return OKAY;
        }
        return UNUSABLE;
    }
    int drop=mat,tool=0;
    switch (mat) {
    case GRASS: case SNOW: drop=EARTH; break;
    case PINE: case GOLD: drop=FRUIT; break;
    case EARTH: case SAND: case BRICK: case LOG: break;
    case ROCK: case COPPER:
        for (int i=mat==ROCK?WOOD_PICK:STONE_PICK;i<=METAL_PICK;i++)
            if (p->qty[i]) { tool=i; break; }
        if (!tool) return TOOL;
        break;
    default: return UNUSABLE;
    }
    if (add(p,drop,1)) return FULL;
    if (tool) p->qty[tool]--;
    if (++p->effort==6) {
        p->effort=0;
        if (p->food) p->food--;
    }
    return OKAY;
}
