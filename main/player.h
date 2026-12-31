#pragma once
#include "voxel.h"

typedef struct {
    float pos[3], speed[3], yaw, pitch;
    bool grounded;
} Player;
typedef struct {
    float forward, side, turn, tilt;
    bool jump;
} Motion;
typedef struct {
    int cell[3], normal[3];
    float distance;
    uint8_t material;
} Hit;

bool spawn_player(const World *w,Player *p);
Camera eyes(const Player *p);
void player_step(const World *w,Player *p,Motion input);
bool pick(const World *w,Camera camera,float reach,Hit *hit);
// Commit the staged scene by swapping pointers only after success.
bool edit(const World *src,World *stage,const Player *p,bool place,uint8_t material);
typedef struct { uint8_t count,gap; uint32_t gravel; } Fall;
typedef struct { int cell[3]; uint8_t mat; Fall fall; } EditResult;
bool stage_edit(const World *src,World *stage,const Player *p,bool place,uint8_t mat,
                bool floor_locked,bool ceiling,EditResult *out);
bool edit_layer(const World *src,World *stage,const Player *p,bool place,uint8_t mat,bool floor_locked);
void player_hover(const World *w,Player *p,Motion input,float lift);
bool player_hot(const World *w,const Player *p);
bool player_wet(const World *w,const Player *p);

// Resolve the same cell and replacement for mesh staging and journaling.
void resolve_edit(Hit *h,bool place,uint8_t *mat);

bool player_blocked(const World *w,const Player *p);
