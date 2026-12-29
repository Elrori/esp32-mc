#pragma once
#include "frontier.h"

// Terrain IDs stay stable. Additional item IDs never enter the voxel array.
enum { FRUIT=MAT_COUNT, BAR, MEAL, WOOD_PICK, STONE_PICK, METAL_PICK, KILN, ITEM_COUNT };
enum { BAG, MAKE, FIRE, TABS, FINISH=TABS };
enum { OKAY, NEED, FULL, TOOL, RANGE_ERR, OCCUPIED, WAIT, STORAGE, SATIATED, UNUSABLE };
enum { BAR_SIZE=5, STACK=64, COOK_TICKS=100 };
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

typedef struct { Pack pack; unsigned seq; } Survival;
bool survival_open(Frontier *f,Survival *s,uint32_t seed,const char *directory);
int survival_action(Frontier *f,Survival *s,Menu m);
int survival_edit(Frontier *f,Survival *s,const World *src,World *dst,
                  int ox,int oz,const Player *p,bool place,unsigned mat);
void bag_screen(uint16_t *pixels,int width,const Pack *pack,Menu m,int status);
void bag_hud(uint16_t *pixels,int width,const Pack *pack,int slot,int status);
