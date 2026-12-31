#pragma once
#include "frontier.h"

// Terrain IDs stay stable. Additional item IDs never enter the voxel array.
enum { FRUIT=12, BAR, MEAL, WOOD_PICK, STONE_PICK, METAL_PICK, KILN, TORCH_ITEM, ITEM_COUNT=OBSIDIAN+1 };
enum { BAG, MAKE, FIRE, TABS, FINISH=TABS, PICKUP, CHECKPOINT };
enum { OKAY, NEED, FULL, TOOL, RANGE_ERR, OCCUPIED, WAIT, STORAGE, SATIATED, UNUSABLE, NEAR_KILN, RESPAWN };
enum { BAR_SIZE=7, STACK=64, COOK_TICKS=100 };
typedef struct {
    uint8_t qty[ITEM_COUNT],food,effort,product,ticks;
} Pack;
typedef struct {
    const char *name;
    uint16_t color;
    uint8_t limit;
} Item;
typedef struct { uint8_t out,num,a,na,b,nb; } Recipe;
typedef struct { int tab,row; } Menu;
extern const Item items[ITEM_COUNT];
extern const uint8_t hotbar[BAR_SIZE];
extern const char *const notices[];
int menu_count(int tab);
int menu_item(Menu m);
const Recipe *recipe_at(Menu m);
int pack_action(Pack *pack,Menu m);
int pack_edit(Pack *pack,unsigned mat,bool place);
void pack_start(Pack *pack);
bool pack_valid(const Pack *pack);

enum { MAX_DROPS=16, DAY_TICKS=12000, MAX_HP=20 };
typedef struct { uint16_t clock; uint8_t hp; } Vitals;
typedef struct { Pack pack; unsigned seq; Vitals life; Change drops[MAX_DROPS],kiln; uint8_t amounts[MAX_DROPS]; } Survival;
typedef struct { int cell[3],elapsed,required,material; } Mining;
int mine_tool(const Pack *p,int material);
unsigned mine_cracks(const Mining *m);
// NULL pack means free build or walking demo.
bool mine_tick(Mining *m,const Pack *p,const Hit *hit,int ms);
int nearby(const Change *c,const Player *p,int x,int y,int z,float radius);
int pickup_index(const Survival *s,const Player *p,int x,int y,int z);
unsigned sunlight(unsigned clock);
bool fall_damage(Vitals *life,float distance);

unsigned flow_pending(const Frontier *f);
void flow_scan(Frontier *f,const World *w,int ox,int oz);
int flow_step(Frontier *f,Survival *s,const World *src,World *dst,
              const Player *player,unsigned due);
bool survival_open(Frontier *f,Survival *s,uint32_t seed,const char *directory);
int survival_action(Frontier *f,Survival *s,Menu m);
int survival_edit(Frontier *f,Survival *s,const World *src,World *dst,
                  int ox,int oz,const Player *p,bool place,unsigned mat);
void bag_screen(uint16_t *pixels,int width,const Pack *pack,Menu m,int status);
void bag_hud(uint16_t *pixels,int width,const Pack *pack,int slot,int selected,int status);

typedef struct { uint8_t blocks[BAR_SIZE],slot; } BuildBar;
void build_defaults(BuildBar *bar);
bool build_assign(BuildBar *bar,int block);
int build_choice(int row);
int build_count(void);
bool build_load(BuildBar *bar,const char *path);
bool build_save(const BuildBar *bar,const char *path);
void build_ui(uint16_t *pixels,int width,const BuildBar *bar,int row);
void title_screen(uint16_t *v,int w,int row,bool paused,bool loading,bool failed,bool card);
