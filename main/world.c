#include "voxel.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static unsigned noise(unsigned x,unsigned z)
{
    unsigned k=x*25013u+z*9689u+73u;
    k=(k^(k>>11))*0x45d9f3bu;
    return k^(k>>16);
}

static int height(int x,int z,int scene)
{
    if (scene==PLAIN) return 8;
    float u=x-32, v=z-32;
    if (scene==FOREST) return 8+(int)roundf(1.5f*sinf(u*.24f)+cosf(v*.19f));
    float bank=fabsf(u-5.f*sinf(v*.18f));
    float h=5+fminf(6.f,bank*.65f)+1.6f*sinf(v*.30f+u*.14f);
    h+=fmaxf(0,(bank-13)*(.57f+.23f*cosf(v*.33f)));
    return (int)fminf(27.f,h);
}

static void tree(World *w,int x,int h,int z,unsigned n)
{
    int top=h+4+(n%3);
    for (int y=h;y<top;y++) w->block[z][x][y]=LOG;
    for (int i=-2;i<=2;i++)
        for (int j=-2;j<=2;j++)
            for (int k=-2;k<=1;k++) {
                if (i*i+j*j+(k+1)*(k+1)>5) continue;
                uint8_t *cell=&w->block[z+j][x+i][top+k];
                if (!*cell) *cell=(n&4)?GOLD:PINE;
            }
}

bool world_generate(World *w,int scene)
{
    memset(w->block,0,sizeof(w->block));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        uint8_t *col=w->block[z][x];
        if (scene==CAVERN) {
            int floor=5+(int)roundf(2.f*sinf(x*.35f)*cosf(z*.27f));
            int roof=18+(int)roundf(3.f*cosf(x*.24f+z*.17f));
            if (fabsf(x-32-4*sinf(z*.32f))>11) floor=roof;
            memset(col,ROCK,floor);
            memset(col+roof,ROCK,SY-roof);
            if (noise(x,z)%11==0 && floor<roof) col[floor-1]=GOLD;
            continue;
        }
        int h=height(x,z,scene);
        memset(col,ROCK,h);
        col[h-2]=EARTH;
        col[h-1]=h>=21?SNOW:h>=17?ROCK:GRASS;
        if (scene==VALLEY && h<=9) {
            col[h-1]=SAND;
            for (int y=h;y<8;y++) col[y]=WATER;
        }
    }
    if (scene==VALLEY || scene==FOREST) {
        int gap=scene==FOREST?5:7;
        for (int z=3;z<SZ-3;z+=gap) for (int x=3;x<SX-3;x+=gap) {
            unsigned n=noise(x,z);
            int a=x+(int)(n%3)-1, b=z+(int)((n>>4)%3)-1;
            int h=height(a,b,scene);
            if (a>26 && a<38) continue;
            if (w->block[b][a][h-1]==GRASS && h<17) tree(w,a,h,b,n);
        }
    }
    if (scene==VALLEY) {
        // A stone footbridge with paired timber posts.
        for (int x=19;x<=48;x++) for (int z=41;z<=44;z++) {
            uint8_t *col=w->block[z][x];
            col[12]=BRICK;
            if (x%6==0 && (z==41 || z==44)) {
                memset(col,LOG,15);
                col[15]=GOLD;
            }
        }
    }
    return mesh_build(w);
}

// Per-section greedy rectangles. Query neighbors in world coordinates so an
// interior chunk boundary never generates two coincident faces.
bool mesh_build(World *w)
{
    memset(w->above,0,sizeof(w->above));
    return mesh_window(w);
}

bool mesh_window(World *w)
{
    return mesh_update(w,NULL,NULL);
}

// A light's value decreases at each step. Recursion never exceeds 8 frames.
static void spread(World *w,int x,int y,int z,int value)
{
    if ((unsigned)x>=SX || (unsigned)y>=SY || (unsigned)z>=SZ ||
        w->local[z][x][y]>=value || !open_light(w->block[z][x][y])) return;
    w->local[z][x][y]=value;
    if (--value) {
        spread(w,x+1,y,z,value); spread(w,x-1,y,z,value);
        spread(w,x,y+1,z,value); spread(w,x,y-1,z,value);
        spread(w,x,y,z+1,value); spread(w,x,y,z-1,value);
    }
}

// Any path through the edited cell is dark after eight steps. The
// unchanged shell at distance 8 plus interior sources reconstructs the ball.
static void relight(World *w,int cx,int cy,int cz)
{
    for (int pass=0;pass<2;pass++)
    for (int dz=-8;dz<=8;dz++) for (int dx=-8;dx<=8;dx++) {
        int z=cz+dz,x=cx+dx,r=8-abs(dx)-abs(dz);
        if ((unsigned)x>=SX || (unsigned)z>=SZ) continue;
        for (int dy=-r;dy<=r;dy++) {
            int y=cy+dy;
            if ((unsigned)y>=SY) continue;
            bool shell=abs(dy)==r;
            if (!pass) {
                if (!shell) w->local[z][x][y]=0;
            } else if (shell && w->local[z][x][y]>1) {
                int value=w->local[z][x][y];
                w->local[z][x][y]=0;
                spread(w,x,y,z,value);
            } else if (w->block[z][x][y]==TORCH) spread(w,x,y,z,8);
        }
    }
}

static void light_window(World *w,const World *src,const int cell[3])
{
    if (src) {
        memcpy(w->above,src->above,sizeof(w->above));
        memcpy(w->roof,src->roof,sizeof(w->roof));
        int x=cell[0],y=cell[1],z=cell[2],h=SY;
        int old=src->block[z][x][y],now=w->block[z][x][y];
        if (!w->above[z][x]) while (h && open_light(w->block[z][x][h-1])) h--;
        w->roof[z][x]=h;
        w->has_lights=src->has_lights+(now==TORCH)-(old==TORCH);
        if (src->has_lights) memcpy(w->local,src->local,sizeof(w->local));
        else if (w->has_lights) memset(w->local,0,sizeof(w->local));
        if (now==TORCH && old!=TORCH) spread(w,x,y,z,8);
        else if (src->has_lights && (old==TORCH || open_light(old)!=open_light(now)))
            relight(w,x,y,z);
        return;
    }
    w->has_lights=false;
    memset(w->local,0,sizeof(w->local));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        int h=w->above[z][x]?SY:0;
        for (int y=SY-1;y>=0;y--) {
            int m=w->block[z][x][y];
            if (!h && !open_light(m)) h=y+1;
            if (m==TORCH) {
                w->has_lights++;
                spread(w,x,y,z,8);
            }
        }
        w->roof[z][x]=h;
    }
}

// Direct columns are implicit. Only propagate into covered, transmissive cells.
// A value of 7 is one step from outdoor light. At most eight calls deep.
static void bounce(World *w,int x,int y,int z,int level)
{
    if ((unsigned)x>=SX || (unsigned)z>=SZ || (unsigned)y>=w->roof[z][x] ||
        w->sky[z][x][y]>=level || !open_light(w->block[z][x][y])) return;
    w->sky[z][x][y]=level;
    if (--level) {
        bounce(w,x-1,y,z,level); bounce(w,x+1,y,z,level);
        bounce(w,x,y-1,z,level); bounce(w,x,y+1,z,level);
        bounce(w,x,y,z-1,level); bounce(w,x,y,z+1,level);
    }
}

static void skylight(World *w,const World *src,const int cell[3])
{
    if (src) {
        int x=cell[0],y=cell[1],z=cell[2];
        if (open_light(src->block[z][x][y])==open_light(w->block[z][x][y])) {
            memcpy(w->sky,src->sky,sizeof(w->sky));
            return;
        }
    }
    memset(w->sky,0,sizeof(w->sky));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        int end=w->roof[z][x],start=end;
        if (x && w->roof[z][x-1]<start) start=w->roof[z][x-1];
        if (x+1<SX && w->roof[z][x+1]<start) start=w->roof[z][x+1];
        if (z && w->roof[z-1][x]<start) start=w->roof[z-1][x];
        if (z+1<SZ && w->roof[z+1][x]<start) start=w->roof[z+1][x];
        for (int y=start;y<end;y++) bounce(w,x,y,z,7);
    }
}

// Sky changes affect an entire column. A torch can affect sections diagonally.
static bool dirty(const int origin[3],const int cell[3],bool lit)
{
    int distance=0;
    for (int i=0;i<3;i++) {
        if (i==1) continue;
        int u=cell[i]-origin[i];
        if (u<0) distance-=u;
        if (u>=SECTION) distance+=u-SECTION+1;
    }
    return distance<=(lit?8:1);
}

static int exposure(const World *w,int x,int y,int z)
{
    if ((unsigned)x>=SX || (unsigned)z>=SZ) return 0;
    int sky=y>=w->roof[z][x] && !w->above[z][x];
    int local=w->has_lights && (unsigned)y<SY?w->local[z][x][y]:0;
    // Dense rooms use fewer brightness bands, preserving shadow and reach.
    int level=w->compact && local ? (local>=5?3:1) : (local+1)/2;
    int indirect=!sky && (unsigned)y<SY?w->sky[z][x][y]:0;
    return (sky?0:1) | (level<<1) | (indirect<<4);
}

// The renderer changes settings only at an idle terrain queue boundary.
static Video active;
void video_set(Video video)
{
    if (video_valid(video)) active=video;
}

static bool moving(const World *w,const int p[3])
{
    for (unsigned i=0;i<w->slide_count;i++) {
        const SandSlide *s=&w->slides[i];
        if (p[0]==s->x && p[2]==s->z && p[1]>=s->y && p[1]<s->y+s->count) return true;
    }
    return false;
}

static uint32_t region(int x,int y,int z)
{
    if ((unsigned)x>=SX || (unsigned)y>=SY || (unsigned)z>=SZ) return 0;
    return 1u<<(((z/SECTION)*(SX/SECTION)+x/SECTION)*(SY/SECTION)+y/SECTION);
}

static unsigned section_index(int x,int y,int z)
{
    return ((z/SECTION)*(SX/SECTION)+x/SECTION)*(SY/SECTION)+y/SECTION;
}

void surface_copy(World *dst,const World *src)
{
    for (int i=0;i<MAX_GROUPS;i++) {
        dst->streams[i]=src?src->streams[i]:0;
        if (dst->streams[i]) memcpy(dst->surface[i],src->surface[i],sizeof(dst->surface[i]));
    }
}

static unsigned water_byte(int x,int y,int z)
{
    return ((z&15)*16+(x&15))*8+((y&15)>>1);
}

void surface_set(World *w,int x,int y,int z,unsigned level)
{
    unsigned i=section_index(x,y,z),shift=(y&1)*4;
    if (level>=8) level=0;
    if (!w->streams[i]) {
        if (!level) return;
        memset(w->surface[i],0,sizeof(w->surface[i]));
    }
    uint8_t *v=&w->surface[i][water_byte(x,y,z)];
    int old=(*v>>shift)&15;
    w->streams[i]+=(level!=0)-(old!=0);
    *v=(*v&~(15u<<shift))|(level<<shift);
}

// Height in eighths, sampled at a shared world vertex, including seams.
unsigned water_corner(const World *w,int x,int y,int z)
{
    unsigned top=0;
    if ((unsigned)y>=SY) return 0;
    for (int a=x-1;a<=x;a++) for (int b=z-1;b<=z;b++) {
        if ((unsigned)a>=SX || (unsigned)b>=SZ || w->block[b][a][y]!=WATER) continue;
        unsigned i=section_index(a,y,b);
        if (!w->streams[i] || (y+1<SY && w->block[b][a][y+1]==WATER)) return 8;
        unsigned depth=(w->surface[i][water_byte(a,y,b)]>>((y&1)*4))&15;
        if (8-depth>top) top=8-depth;
    }
    return top;
}

uint32_t mesh_neighbours(int x,int y,int z)
{
    return region(x,y,z)|region(x+1,y,z)|region(x-1,y,z)|
           region(x,y+1,z)|region(x,y-1,z)|region(x,y,z+1)|region(x,y,z-1);
}

// Cooling can cut off an entire shaft or shadow a distant torch-lit face.
// Compare lighting per column, then touch only sections sampling changed cells.
static uint32_t changed_light(const World *w,const World *src)
{
    uint32_t mask=0;
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        int a=w->roof[z][x],b=src->roof[z][x];
        bool local=w->has_lights || src->has_lights;
        if (a==b && !memcmp(w->sky[z][x],src->sky[z][x],SY) &&
            (!local || !memcmp(w->local[z][x],src->local[z][x],SY))) continue;
        for (int y=0;y<SY;y++)
            if ((y>=a)!=(y>=b) || w->sky[z][x][y]!=src->sky[z][x][y] ||
                (local && w->local[z][x][y]!=src->local[z][x][y]))
                mask|=mesh_neighbours(x,y,z);
    }
    return mask;
}

// Keep the settled values in the collision/save map. Exclude just this
// column from greedy geometry until the next edit or streaming rebuild.
static bool build_mesh(World *w,const World *src,const int cell[3],SandSlide slide,uint32_t regions)
{
    _Static_assert(SX%SECTION==0 && SY%SECTION==0 && SZ%SECTION==0,"whole sections");
    const int size[]={SX,SY,SZ};
    uint16_t mask[SECTION][SECTION];
    surface_copy(w,src);
    if (src && cell && !regions) {
        int x=cell[0],z=cell[2];
        for (int y=0;y<SY;y++) if (w->block[z][x][y]!=WATER || src->block[z][x][y]!=WATER)
            surface_set(w,x,y,z,0);
    }
    // Carry active columns into the staged mesh. Evicted or finished
    // columns return to the ordinary greedy mesh, even for distant edits.
    w->slide_count=0;
    w->slides[0]=(SandSlide){0};
    uint32_t restore=0;
    if (slide.count) w->slides[w->slide_count++]=slide;
    if (src) for (unsigned i=0;i<src->slide_count;i++) {
        SandSlide old=src->slides[i];
        if (sand_offset(old)>0 && w->slide_count<MAX_SLIDES)
            w->slides[w->slide_count++]=old;
        else for (int k=0;k<old.count;k++)
            restore|=mesh_neighbours(old.x,old.y+k,old.z);
    }
    bool refresh=slide.count || (regions && !cell);
    if (refresh) {
        memcpy(w->above,src->above,sizeof(w->above));
        light_window(w,NULL,NULL);
    } else light_window(w,src,cell);
    skylight(w,refresh?NULL:src,cell);
    if (regions && refresh) regions|=changed_light(w,src);
    bool light_changed=refresh || (src &&
        open_light(src->block[cell[2]][cell[0]][cell[1]])!=
        open_light(w->block[cell[2]][cell[0]][cell[1]]));
    w->batched=false;
    w->video=active;
    w->compact=active.light==LIGHT_FAST || (active.light==LIGHT_AUTO && w->has_lights>=32);
    if (src && src->compact!=w->compact) src=NULL;
    w->count=w->exposed=0;
    w->groups=0;
    for (int oz=0;oz<SZ;oz+=SECTION)
    for (int ox=0;ox<SX;ox+=SECTION)
    for (int oy=0;oy<SY;oy+=SECTION) {
        int origin[]={ox,oy,oz};
        Group *g=&w->group[w->groups];
        g->first=w->count;
        int region=((oz/SECTION)*(SX/SECTION)+ox/SECTION)*(SY/SECTION)+oy/SECTION;
        if (src && (regions?!(regions&(1u<<region)):
                    !dirty(origin,cell,light_changed || w->has_lights || src->has_lights)) &&
            !(restore&(1u<<region))) {
            for (unsigned n=0;n<src->groups;n++) {
                const Group *old=&src->group[n];
                if (old->center[0]!=ox+SECTION/2 || old->center[1]!=oy+SECTION/2 ||
                    old->center[2]!=oz+SECTION/2) continue;
                if (w->count+old->count>MAX_QUADS) return false;
                memcpy(w->faces+w->count,src->faces+old->first,old->count*sizeof(Quad));
                memcpy(w->shade+w->count,src->shade+old->first,old->count);
                memcpy(w->ends[w->groups],src->ends[n],sizeof(w->ends[0]));
                *g=*old;
                g->first=w->count;
                w->count+=old->count;
                for (unsigned j=g->first;j<w->count;j++)
                    w->exposed+=w->faces[j].du*w->faces[j].dv;
                w->groups++;
                break;
            }
            continue;
        }
        for (int d=0;d<3;d++) {
            int a=(d+1)%3,b=(d+2)%3;
            int i=origin[a],j=origin[b];
            for (int k=origin[d];k<origin[d]+SECTION;k++)
            for (int sign=-1;sign<=1;sign+=2) {
                int p[3];
                int neighbor=k+sign;
                for (int v=0;v<SECTION;v++) for (int u=0;u<SECTION;u++) {
                    p[d]=k; p[a]=i+u; p[b]=j+v;
                    int m=w->block[p[2]][p[0]][p[1]];
                    if (w->slide_count && gravity_block(m) && moving(w,p)) m=AIR;
                    p[d]=neighbor;
                    bool submerged=false;
                    if (m && neighbor>=0 && neighbor<size[d]) {
                        int other=w->block[p[2]][p[0]][p[1]];
                        if (w->slide_count && gravity_block(other) && moving(w,p)) other=AIR;
                        submerged=liquid(other) && !liquid(m);
                        if (submerged || m==TORCH || other==TORCH || (foliage(other) && !foliage(m))) other=0;
                        if (other && d==1) {
                            // A slab never touches the block above it.
                            if ((sign>0?m:other)!=SLAB) m=0;
                        } else if (other) {
                            if (other==SLAB && m!=SLAB) m|=UPPER_STRIP;
                            else m=0;
                        }
                    }
                    if (m) {
                        int light=(m==TORCH || m==LAVA)?8:exposure(w,p[0],p[1],p[2]);
                        if (submerged) light|=SUBMERGED_SHADE;
                        m|=light<<8;
                    }
                    mask[v][u]=m;
                    w->exposed+=(m!=0);
                }
                for (int v=0;v<SECTION;v++) for (int u=0;u<SECTION;) {
                    int m=mask[v][u];
                    if (!m) { u++; continue; }
                    int end=u+1;
                    int id=m&255;
                    bool partial=d!=1 && (id==SLAB || (id&UPPER_STRIP));
                    if (id!=TORCH && !(partial && a==1))
                        while (end<SECTION && mask[v][end]==m) end++;
                    int top=v+1;
                    while (id!=TORCH && top<SECTION && !(partial && b==1)) {
                        int x=u;
                        while (x<end && mask[top][x]==m) x++;
                        if (x!=end) break;
                        top++;
                    }
                    if (w->count>=MAX_QUADS) return false;
                    w->shade[w->count]=m>>8;
                    Quad *q=&w->faces[w->count++];
                    q->start[d]=k+(sign>0); q->start[a]=i+u; q->start[b]=j+v;
                    q->axis=d; q->sign=sign; q->material=id; q->du=end-u; q->dv=top-v;
                    for (int y=v;y<top;y++) memset(&mask[y][u],0,(end-u)*sizeof(mask[0][0]));
                    u=end;
                }
                int run=(d*SECTION+k-origin[d])*2+(sign>0);
                w->ends[w->groups][run]=w->count-g->first;
            }
        }
        g->count=w->count-g->first;
        if (g->count) {
            for (int d=0;d<3;d++) g->center[d]=origin[d]+SECTION/2;
            w->groups++;
        }
    }
    w->batched=true;
    return true;
}

Camera camera_path(int scene,float seconds)
{
    float t=fmodf(seconds,40.f)*.15707963f;
    Camera c={32+2*sinf(t),16.f,27-9*cosf(t),t,-.28f+.12f*sinf(2*t)};
    if (scene==FOREST) c.y=12;
    if (scene==CAVERN) { c.y=10; c.pitch=-.08f; }
    if (scene==PLAIN) c.y=10;
    return c;
}

bool mesh_update(World *w,const World *src,const int cell[3])
{
    return build_mesh(w,src,cell,(SandSlide){0},0);
}

bool mesh_patch(World *dst,const World *src,uint32_t regions,const int cell[3])
{
    return build_mesh(dst,src,cell,(SandSlide){0},regions);
}

bool mesh_slide(World *w,const World *src,SandSlide slide)
{
    int cell[]={slide.x,slide.y,slide.z};
    return build_mesh(w,src,cell,slide,0);
}
