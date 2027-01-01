#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { SX=64, SY=32, SZ=64, SECTION=16, MAX_QUADS=32768, VIEW_H=120, MAX_W=160 };
enum Material { AIR, GRASS, EARTH, ROCK, SAND, LOG, PINE, GOLD, WATER, BRICK, SNOW, COPPER, FURNACE, SLAB, DOUBLE_SLAB, TORCH, ICE, LAVA, GRAVEL=20, SPONGE, COBBLE, OBSIDIAN, WET_SPONGE, MAT_COUNT };
// Bottom-aligned solids. Mesh-only flags are never stored in the world.
enum { UPPER_STRIP=128, SUBMERGED_SHADE=128 };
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
// IDs 18 and 19 are reserved for legacy inventory-only kiln and torch.
static inline bool valid_block(unsigned m) { return m<=LAVA || m==GRAVEL || m==SPONGE || m==COBBLE || m==OBSIDIAN || m==WET_SPONGE; }
static inline bool gravity_block(int m) { return m==SAND || m==GRAVEL; }
static inline bool liquid(int m) { return m==WATER || m==LAVA; }
static inline bool open_light(int m) { return !m || m==TORCH || liquid(m) || foliage(m); }
enum { LIGHT_HIGH, LIGHT_AUTO, LIGHT_FAST, LIGHT_MODES };
typedef struct { uint8_t light,range,no_fog; } Video;
static inline bool video_valid(Video v)
{
    return v.light<LIGHT_MODES && v.range<=2 && v.no_fog<=1;
}
enum Scene { VALLEY, FOREST, CAVERN, PLAIN, SCENES };
typedef struct {
    uint8_t start[3], axis, du, dv, material;
    int8_t sign;
} Quad;
enum { MAX_SLIDES=4, MAX_GROUPS=(SX/SECTION)*(SY/SECTION)*(SZ/SECTION) };
typedef struct { int x,y,z,count,drop; float age; } SandSlide;
typedef struct { uint8_t center[3]; unsigned first,count; } Group;
typedef struct {
    unsigned groups;
    Group group[MAX_GROUPS];
    uint8_t block[SZ][SX][SY];
    Quad faces[MAX_QUADS];
    unsigned count, exposed;
    uint8_t above[SZ][SX],roof[SZ][SX];
    uint8_t sky[SZ][SX][SY];
    uint8_t local[SZ][SX][SY],shade[MAX_QUADS];
    unsigned has_lights; // number of emitters in the active window
    bool compact;
    Video video;
    // Relative ends of each axis/plane/sign run. Never serialized.
    uint16_t ends[MAX_GROUPS][3*SECTION*2];
    bool batched;
    SandSlide slides[MAX_SLIDES];
    unsigned slide_count;
    // Immutable renderer snapshot. Only sections with sloping water are copied.
    uint16_t streams[MAX_GROUPS];
    uint8_t surface[MAX_GROUPS][SECTION*SECTION*SECTION/2];
} World;
typedef struct { float x,y,z,yaw,pitch; } Camera;
typedef struct { unsigned submitted, shaded; } Stats;

bool mesh_build(World *world);
void surface_copy(World *dst,const World *src);
void surface_set(World *w,int x,int y,int z,unsigned level);
unsigned water_corner(const World *w,int x,int y,int z);
void video_set(Video video);
bool video_load(Video *video,const char *path);
bool video_save(Video video,const char *path);
void video_screen(uint16_t *pixels,int width,Video video,int row,int message);
bool mesh_window(World *world);
// Region bits follow the z,x,y section order. Pass NULL for opacity changes.
uint32_t mesh_neighbours(int x,int y,int z);
bool mesh_patch(World *dst,const World *src,uint32_t regions,const int cell[3]);
bool mesh_update(World *world,const World *previous,const int cell[3]);
bool mesh_slide(World *world,const World *previous,SandSlide slide);
static inline float sand_offset(SandSlide s)
{
    float dy=s.drop-16.f*s.age*s.age;
    return dy>0?dy:0;
}
static inline bool falling_at(const World *w,int x,int z)
{
    for (unsigned i=0;i<w->slide_count;i++) {
        SandSlide s=w->slides[i];
        if (s.x==x && s.z==z && sand_offset(s)>0) return true;
    }
    return false;
}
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
void strike_chips(Camera c,int width,uint16_t *pixels,const uint16_t *depth,
                  float distance,int material,int elapsed);
void strike_hand(uint16_t *pixels,int width,int tool,float swing);
void held_block(uint16_t *pixels,int width,unsigned material,float swing);
void fragments(Camera c,int width,uint16_t *pixels,const uint16_t *depth,Debris burst);
