#include "survival.h"
#include <string.h>

const Item items[ITEM_COUNT]={
    [EARTH]={"SOIL",0xb389,STACK}, [SAND]={"SAND",0xf6ca,STACK},
    [LOG]={"LOG",0xd449,STACK}, [ROCK]={"STONE",0xb5da,STACK},
    [BRICK]={"BRICK",0xf34a,STACK}, [COPPER]={"ORE",0xfca8,STACK},
    [FRUIT]={"BERRY",0xf26e,STACK}, [MEAL]={"JAM",0xf9f7,STACK},
    [BAR]={"INGOT",0xfd6c,STACK}, [WOOD_PICK]={"WOOD PICK",0xce0b,18},
    [STONE_PICK]={"STONE PICK",0xc65a,48}, [METAL_PICK]={"COPPER PICK",0x4ed8,96},
    [KILN]={"KILN",0xfba7,1}, [TORCH_ITEM]={"TORCH",0xffa3,STACK},
    [GRAVEL]={"GRAVEL",0x942f,STACK}, [SPONGE]={"SPONGE",0xfec5,STACK},
    [COBBLE]={"COBBLE",0x8410,STACK}, [OBSIDIAN]={"OBSIDIAN",0x50d1,STACK},
    [WET_SPONGE]={"WET SPONGE",0x9592,STACK}
};
const char *const notices[]={"","NEED MATERIAL","STACK FULL","NEED PICK","NO TARGET",
                              "BLOCKED","KILN BUSY","SAVE ERROR","FULL ENERGY","CANNOT USE","PLACE OR APPROACH KILN","RESPAWN"};
const uint8_t hotbar[BAR_SIZE]={EARTH,SAND,LOG,ROCK,BRICK,KILN,TORCH_ITEM};
static const uint8_t bag_ids[]={EARTH,SAND,LOG,ROCK,BRICK,COPPER,BAR,FRUIT,MEAL,
                                 WOOD_PICK,STONE_PICK,METAL_PICK,KILN,TORCH_ITEM,GRAVEL,SPONGE,COBBLE,OBSIDIAN,WET_SPONGE};
static const Recipe craft[]={
    {WOOD_PICK,18,LOG,2,0,0}, {STONE_PICK,48,ROCK,3,LOG,1},
    {KILN,1,ROCK,5,EARTH,2}, {METAL_PICK,96,BAR,3,LOG,1},
    {TORCH_ITEM,4,LOG,1,FRUIT,1}, {SPONGE,1,FRUIT,3,GRAVEL,1}
};
static const Recipe fire[]={
    {BRICK,3,EARTH,2,LOG,1}, {BAR,1,COPPER,1,LOG,1}, {MEAL,1,FRUIT,2,LOG,1},
    {SPONGE,1,WET_SPONGE,1,LOG,1}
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
    int quantity=mat==DOUBLE_SLAB?2:1;
    if (mat==DOUBLE_SLAB && place) return UNUSABLE;
    if (mat==SLAB || mat==DOUBLE_SLAB) mat=BRICK;
    if (mat==TORCH) mat=TORCH_ITEM;
    if (place) {
        if (mat==GRAVEL || mat==SPONGE || mat==WET_SPONGE || mat==COBBLE || mat==OBSIDIAN) {
            if (!p->qty[mat]) return NEED;
            p->qty[mat]--;
            return OKAY;
        }
        for (int i=0;i<BAR_SIZE;i++) if (hotbar[i]==mat && mat!=KILN) {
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
    case GRAVEL: case SPONGE: case WET_SPONGE: case EARTH: case SAND: case BRICK: case LOG: case TORCH_ITEM: break;
    case ROCK: case COPPER: case COBBLE: case OBSIDIAN:
        tool=mine_tool(p,mat);
        if (!tool) return TOOL;
        break;
    default: return UNUSABLE;
    }
    if (add(p,drop,quantity)) return FULL;
    if (tool) p->qty[tool]--;
    if (++p->effort==6) {
        p->effort=0;
        if (p->food) p->food--;
    }
    return OKAY;
}

int mine_tool(const Pack *p,int material)
{
    if (!p) return 0;
    // Copper is the current top tier in esp-mc.
    if (material==OBSIDIAN) return p->qty[METAL_PICK]?METAL_PICK:0;
    if (material==COBBLE) material=ROCK;
    if (material!=ROCK && material!=COPPER) return 0;
    for (int i=material==ROCK?WOOD_PICK:STONE_PICK;i<=METAL_PICK;i++)
        if (p->qty[i]) return i;
    return 0;
}

unsigned mine_cracks(const Mining *m)
{
    if (!m->required) return 0;
    int stage=10*m->elapsed/m->required;
    return stage<10?stage+1:10;
}

bool mine_tick(Mining *m,const Pack *p,const Hit *hit,int ms)
{
    if (!hit) { *m=(Mining){0}; return false; }
    int mat=hit->material;
    int duration=300;
    if (p) {
        duration=mat==LOG?950:(mat==PINE || mat==GOLD)?180:400;
        if (mat==ROCK || mat==COPPER || mat==COBBLE || mat==OBSIDIAN) {
            int tool=mine_tool(p,mat);
            duration=tool?(tool==WOOD_PICK?1300:tool==STONE_PICK?850:480)+(mat==COPPER?300:0):280;
            if (tool && mat==OBSIDIAN) duration=4500;
        }
    }
    if (m->required!=duration || m->material!=mat || memcmp(m->cell,hit->cell,sizeof(m->cell))) {
        memcpy(m->cell,hit->cell,sizeof(m->cell));
        m->elapsed=0;
        m->required=duration;
        m->material=mat;
    }
    // Latch the last crack while the terrain task prepares the replacement.
    if (m->elapsed==duration) return false;
    if (ms<duration-m->elapsed) {
        if (ms>0) m->elapsed+=ms;
        return false;
    }
    m->elapsed=duration;
    return true;
}

int nearby(const Change *c,const Player *p,int x,int y,int z,float radius)
{
    if (!c->mat) return 0;
    float dx=(c->x-x)+.5f-p->pos[0],dz=(c->z-z)+.5f-p->pos[2];
    float dy=c->y-y-.35f-p->pos[1];
    return dx*dx+dy*dy+dz*dz<=radius*radius;
}

int pickup_index(const Survival *s,const Player *p,int x,int y,int z)
{
    for (int i=0;i<MAX_DROPS;i++) {
        int id=s->drops[i].mat;
        if (id && s->pack.qty[id]+s->amounts[i]<=items[id].limit && nearby(s->drops+i,p,x,y,z,2.25f)) return i;
    }
    return -1;
}

unsigned sunlight(unsigned clock)
{
    unsigned d=clock%DAY_TICKS;
    if (d>DAY_TICKS/2) d=DAY_TICKS-d;
    if (d<2000) return 255;
    if (d>=4000) return 80;
    return 255-(d-2000)*175/2000;
}

bool fall_damage(Vitals *life,float distance)
{
    int damage=(int)distance-3;
    if (damage<=0) return false;
    life->hp=damage>=life->hp?0:life->hp-damage;
    return true;
}

static const uint8_t choices[]={GRASS,EARTH,SAND,SNOW,ROCK,COPPER,LOG,PINE,GOLD,
                                BRICK,SLAB,FURNACE,TORCH,ICE,WATER,LAVA,GRAVEL,SPONGE,COBBLE,OBSIDIAN,WET_SPONGE};

int build_count(void) { return LEN(choices); }
int build_choice(int row) { return (unsigned)row<LEN(choices)?choices[row]:AIR; }

void build_defaults(BuildBar *bar)
{
    *bar=(BuildBar){{BRICK,LOG,ROCK,GRASS,SLAB,TORCH,PINE},0};
}

bool build_assign(BuildBar *bar,int block)
{
    if (block==DOUBLE_SLAB) block=SLAB;
    if (bar->slot>=BAR_SIZE) return false;
    for (int i=0;i<LEN(choices);i++) if (choices[i]==block) {
        bar->blocks[bar->slot]=block;
        return true;
    }
    return false;
}
