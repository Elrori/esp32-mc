#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { SX=64, SY=32, SZ=64, SECTION=16, MAX_QUADS=32768, VIEW_H=120, MAX_W=160 };
enum Material { AIR, GRASS, EARTH, ROCK, SAND, LOG, PINE, GOLD, WATER, BRICK, SNOW, COPPER, FURNACE, SLAB, MAT_COUNT };
// Bottom-aligned solids. Mesh-only flags are never stored in the world.
enum { UPPER_STRIP=128 };
static inline float block_height(int mat) { return mat==SLAB?.5f:1.f; }
enum Scene { VALLEY, FOREST, CAVERN, PLAIN, SCENES };
typedef struct {
    uint8_t start[3], axis, du, dv, material;
    int8_t sign;
} Quad;
enum { MAX_GROUPS=(SX/SECTION)*(SY/SECTION)*(SZ/SECTION) };
typedef struct { uint8_t center[3]; unsigned first,count; } Group;
typedef struct {
    unsigned groups;
    Group group[MAX_GROUPS];
    uint8_t block[SZ][SX][SY];
    Quad faces[MAX_QUADS];
    unsigned count, exposed;
} World;
typedef struct { float x,y,z,yaw,pitch; } Camera;
typedef struct { unsigned submitted, shaded; } Stats;

bool mesh_build(World *world);
bool mesh_update(World *world,const World *previous,const int cell[3]);
bool world_generate(World *world, int scene);
Camera camera_path(int scene, float seconds);
void textures_init(void);
int textures_load(const char *path);
void daylight(unsigned level);
void marker(Camera c,int width,uint16_t *pixels,const uint16_t *depth,
            float x,float y,float z,uint16_t color);
Stats render(const World *world, Camera camera, int width, uint16_t *color, uint16_t *depth);
void target_face(Camera camera,int width,uint16_t *pixels,const uint16_t *depth,
                 const int cell[3],const int normal[3],unsigned cracks,int material);

typedef struct { float x,y,z,age; unsigned material; } Debris;
void held_block(uint16_t *pixels,int width,unsigned material,float swing);
void fragments(Camera c,int width,uint16_t *pixels,const uint16_t *depth,Debris burst);
