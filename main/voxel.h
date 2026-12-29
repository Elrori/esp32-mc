#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { SX=64, SY=32, SZ=64, SECTION=16, MAX_QUADS=32768, VIEW_H=120, MAX_W=160 };
enum Material { AIR, GRASS, EARTH, ROCK, SAND, LOG, PINE, GOLD, WATER, BRICK, SNOW, COPPER, FURNACE, SLAB, DOUBLE_SLAB, TORCH, ICE, MAT_COUNT };
// Bottom-aligned solids. Mesh-only flags are never stored in the world.
enum { UPPER_STRIP=128 };
// Shape dimensions in sixteenths. A zero height entry denotes a full cell.
typedef struct { uint8_t height,inset; } Shape;
static inline Shape shape_of(int m)
{
    static const Shape shapes[MAT_COUNT]={[SLAB]={8,0},[TORCH]={12,6}};
    Shape s=shapes[m];
    if (!s.height) s.height=16;
    return s;
}
static inline float block_height(int m) { return shape_of(m).height/16.f; }
static inline bool foliage(int m) { return m==PINE || m==GOLD; }
static inline bool open_light(int m) { return !m || m==TORCH || m==WATER || foliage(m); }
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
    uint8_t above[SZ][SX],roof[SZ][SX];
    uint8_t local[SZ][SX][SY],shade[MAX_QUADS];
    unsigned has_lights; // number of emitters in the active window
    bool compact;
} World;
typedef struct { float x,y,z,yaw,pitch; } Camera;
typedef struct { unsigned submitted, shaded; } Stats;

bool mesh_build(World *world);
bool mesh_reference(World *world);
bool mesh_window(World *world);
bool mesh_update(World *world,const World *previous,const int cell[3]);
bool world_generate(World *world, int scene);
Camera camera_path(int scene, float seconds);
void textures_init(void);
int textures_load(const char *path);
void daylight(unsigned level);
void water_tick(unsigned frame);
void marker(Camera c,int width,uint16_t *pixels,const uint16_t *depth,
            float x,float y,float z,uint16_t color);
Stats render(const World *world, Camera camera, int width, uint16_t *color, uint16_t *depth);
void target_face(Camera camera,int width,uint16_t *pixels,const uint16_t *depth,
                 const int cell[3],const int normal[3],unsigned cracks,int material);

typedef struct { float x,y,z,age; unsigned material; } Debris;
void held_block(uint16_t *pixels,int width,unsigned material,float swing);
void fragments(Camera c,int width,uint16_t *pixels,const uint16_t *depth,Debris burst);
