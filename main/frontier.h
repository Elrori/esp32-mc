#pragma once
#include "player.h"

enum { MIN_Y=-64, MAX_Y=319, WORLD_HEIGHT=MAX_Y-MIN_Y+1,
       LIMIT=1073741824, MAX_CHANGES=16384, BUCKETS=1024,
       CACHE_SLOTS=64, PAGES=128, PAGE_SIZE=512 };
typedef struct { int32_t x,z; int16_t y; uint8_t mat; } Change;
typedef struct {
    int x,y,z;
    uint32_t stamp;
    uint8_t palette[16],bits,pages[8];
} SectionEntry;
enum { FLOW_WATER=1, FLOW_LAVA=2, FLOW_DRAIN=4, FLOW_BATCH=24, FLOW_RESERVE=2048 };
typedef struct {
    // One bit per target, no heap allocations or duplicate queue entries.
    uint32_t bits[3][SX*SZ],dry[SX*SZ];
    // Zero is a spring. Levels 1..7 are horizontal flow, 8 is falling.
    uint8_t level[SZ][SX][SY];
    unsigned count[3],cursor[3];
    int ox,oz;
    bool stopped;
} Flow;
typedef struct {
    Flow flow;
    uint32_t seed,clock;
    unsigned count,legacy,records,hits,misses,used;
    Change log[2*MAX_CHANGES];
    uint16_t next[2*MAX_CHANGES],heads[BUCKETS];
    SectionEntry cache[CACHE_SLOTS];
    uint8_t page[PAGES][PAGE_SIZE],allocated[PAGES],scratch[4096];
    char path[96];
    bool failed,classic;
    int base_y;
} Frontier;

bool frontier_open(Frontier *f,uint32_t seed,const char *directory);
bool frontier_append(Frontier *f,Change change);
bool frontier_window(Frontier *f,World *dst,int x,int y,int z);
bool frontier_start(Frontier *f,World *dst,Player *p,int *ox,int *oz);
bool frontier_load(Frontier *f,World *dst,int x,int z);
bool frontier_edit(Frontier *f,const World *src,World *dst,int x,int z,
                   const Player *p,bool place,uint8_t mat);
int frontier_shift(float pos);
int frontier_vertical(int base,float feet);
