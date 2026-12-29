#pragma once
#include "player.h"

enum { MAX_CHANGES=16384, LIMIT=1000000 };
typedef struct { int32_t x,z; uint8_t y,mat; } Change;
typedef struct {
    uint32_t seed;
    unsigned count;
    Change log[MAX_CHANGES];
    char path[96];
    bool failed;
} Frontier;

bool frontier_open(Frontier *f,uint32_t seed,const char *directory);
bool frontier_append(Frontier *f,Change change);
bool frontier_load(const Frontier *f,World *dst,int x,int z);
bool frontier_edit(Frontier *f,const World *src,World *dst,int x,int z,
                   const Player *p,bool place,uint8_t mat);
int frontier_shift(float pos);
