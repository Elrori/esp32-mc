#include "voxel.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#define NEAR_PLANE 0.20f
#define FOCUS 96.f
#define DEPTH_SCALE 12000.f

typedef struct { float x,y,z,u,v; } Vertex;
typedef struct { float x,z,u,v; } Edge;
typedef struct {
    float eye[3], sy,cy,sp,cp;
    float kx,ky,far_z;
    bool fog,submerged,sloped,shore;
    const World *world;
    int width;
    uint16_t *pixels,*depth;
    Stats stats;
} View;

enum { SIDE_GRASS=FURNACE+1, LOG_END, PACK_END, TEXTURES=MAT_COUNT };
_Static_assert(LOG_END==14,"EMTX v1 tile IDs");
static unsigned sun=255;
static uint16_t original[4][TEXTURES][8];
static const int light[]={139,183,213,255};
static uint8_t tiles[TEXTURES][256];
static uint16_t palette[60][TEXTURES][8];
static uint8_t waves[256];
static unsigned phase;
static void prepare_tiles(void)
{
    phase=0;
    memcpy(waves,tiles[WATER],256);
    for (int i=0;i<256;i++) {
        int x=i%16,y=i/16;
        tiles[TORCH][i]=y>8?7:y>6?5:1;
        if (((x*29+y*67+x*y*5)%23)<3) {
            tiles[PINE][i]=255;
            tiles[GOLD][i]=255;
        }
    }
    for (int l=0;l<4;l++) for (int t=0;t<8;t++)
        palette[l][TORCH][t]=t>=7?0xffea:t>=5?0xfba3:0x91c4;
    memcpy(original,palette,sizeof(original));
    sun=256;
    daylight(255);
}

void water_tick(unsigned frame)
{
    frame&=15;
    if (frame==phase) return;
    phase=frame;
    for (int i=0;i<256;i++) tiles[WATER][i]=waves[(i+16*phase)&255];
}

static inline uint16_t rgb(int r,int g,int b)
{
    return ((r&248)<<8)|((g&252)<<3)|(b>>3);
}

// Original deterministic pixel tiles. One shared palette per light level.
void textures_init(void)
{
    static const int colors[TEXTURES][3]={
        {0,0,0},{125,183,66},{146,94,57},{133,132,143},{235,201,133},
        {115,70,43},{41,133,86},{239,150,37},{40,168,205},{181,130,95},
        {224,242,247},{167,99,70},{95,87,83},{146,94,57},
        [ICE]={135,204,246},[LAVA]={242,84,11},[GRAVEL]={143,126,119},[SPONGE]={222,196,52},
        [COBBLE]={113,116,124},[OBSIDIAN]={38,28,58},[WET_SPONGE]={110,136,76}
    };
    sun=255;
    for (int m=0;m<TEXTURES;m++) {
        for (int l=0;l<4;l++) for (int t=0;t<8;t++) {
            int c[3];
            for (int i=0;i<3;i++) {
                int n=(colors[m][i]+(t-3)*8)*light[l]/255;
                c[i]=n<0?0:n>255?255:n;
            }
            palette[l][m][t]=rgb(c[0],c[1],c[2]);
        }
        for (int y=0;y<16;y++) for (int x=0;x<16;x++) {
            unsigned r=(x*113u+y*151u+(m==SIDE_GRASS?11:m)*89u)*2654435761u;
            int value=2+(int)((r^(r>>9))&3);
            if (m==FURNACE) value=(x>2 && x<13 && y>2 && y<9)?0:(y%5?5:2);
            if (m==COPPER) value=(r>>29)<2?7:1;
            if (m==LOG) value=(x+((r>>8)&1))%4+1;
            if (m==BRICK && (y%8==0 || (x+8*(y/8))%16==0)) value=0;
            if (m==ICE && ((x+y)%13==0 || (2*x+y)%23==0)) value=7;
            if (m==COBBLE) {
                int u=(x+(y/4%2)*2)%5;
                value=(u==0 || y%4==0)?0:(y%4==1?6:3+(int)(r>>30));
            }
            if (m==OBSIDIAN) value=((x+2*y)%13==0 && (r>>30))?7:1+(r>>30);
            if (m==GRAVEL) value=(r>>29);
            if (m==SPONGE || m==WET_SPONGE) value=((x/2*13+y/2*17+x/2*(y/2))%7<2)?0:5+(r>>31);
            if (m==LAVA) value=((x/3+y/3+x*y/13)%5<2)?7:1;
            if (m==WATER) value=((x/4+y*5)%11<2)?7:3;
            if (m==PINE || m==GOLD) value=(r>>15)&7;
            if (m==ROCK && ((x/4+y/3)%4==0)) value-=2;
            if (m==SIDE_GRASS && y>=12+(int)((r>>10)%3)) value|=8;
            tiles[m][16*y+x]=(uint8_t)value;
        }
    }
    memcpy(tiles[LOG_END],tiles[LOG],256);
    for (int l=0;l<4;l++) memcpy(palette[l][LOG_END],palette[l][LOG],sizeof(palette[l][LOG]));
#ifdef MC_CUSTOM_TILES
    static const struct { int id; uint8_t data[256],colors[24]; } custom[]={
#include "local_tiles.inc"
    };
    for (unsigned i=0;i<sizeof(custom)/sizeof(custom[0]);i++) {
        int m=custom[i].id;
        memcpy(tiles[m],custom[i].data,256);
        for (int l=0;l<4;l++) for (int t=0;t<8;t++) {
            const uint8_t *c=&custom[i].colors[t*3];
            palette[l][m][t]=rgb(c[0]*light[l]/255,c[1]*light[l]/255,c[2]*light[l]/255);
        }
    }
#endif
    prepare_tiles();
}

static unsigned sky_factor(int step)
{
    return 54+(sun>54?(sun-54)*step/8:0);
}

void daylight(unsigned level)
{
    if (level>255) level=255;
    if (level==sun) return;
    bool fresh=sun==256;
    sun=level;
    // 4 directions per bank: sun, shadow, 4 torch levels, 2 fog bands.
    const unsigned factors[]={sun,54,91,144,195,255,sun,sun};
    for (int bank=0;bank<15;bank++) {
        if (bank>0 && bank<6 && !fresh) continue;
        unsigned f=bank<8?factors[bank]:sky_factor(bank-7);
        for (int l=0;l<4;l++) for (int m=0;m<TEXTURES;m++) for (int t=0;t<8;t++) {
            unsigned c=original[l][m][t];
            unsigned r=(c>>11)*f/255,g=((c>>5)&63)*f/255,b=(c&31)*f/255;
            if (bank==6 || bank==7) {
                unsigned mix=bank-5;
                r=(r*(4-mix)+mix*18*f/255)/4;
                g=(g*(4-mix)+mix*48*f/255)/4;
                b=(b*(4-mix)+mix*29*f/255)/4;
            }
            palette[bank*4+l][m][t]=(r<<11)|(g<<5)|b;
        }
    }
}

// Validate the whole bounded file before changing any live texture.
int textures_load(const char *path)
{
    enum { STRIDE=281, MAX_BYTES=12+(PACK_END-1)*STRIDE };
    FILE *fp=fopen(path,"rb");
    if (!fp) return errno==ENOENT?0:-1;
    uint8_t *buf=malloc(MAX_BYTES+1);
    if (!buf) { fclose(fp); return -1; }
    size_t n=fread(buf,1,MAX_BYTES+1,fp);
    bool ok=!ferror(fp) && feof(fp);
    if (fclose(fp) || !ok || n<12 || n>MAX_BYTES || memcmp(buf,"EMTX",4) ||
        buf[4]!=1 || buf[5] || buf[7] || !buf[6] || n!=12u+buf[6]*STRIDE) goto bad;
    uint32_t crc=~0u;
    for (size_t i=0;i<n-4;i++) {
        crc^=buf[i];
        for (int j=0;j<8;j++) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    for (int j=0;j<4;j++) if (buf[n-4+j]!=(uint8_t)(~crc>>(8*j))) goto bad;
    unsigned seen=0;
    for (int i=0;i<buf[6];i++) {
        const uint8_t *r=buf+8+i*STRIDE;
        if (!*r || *r>=PACK_END || (seen&(1u<<*r))) goto bad;
        seen|=1u<<*r;
        for (int j=1;j<=256;j++) if (r[j]>7) goto bad;
    }
    textures_init();
    for (int i=0;i<buf[6];i++) {
        const uint8_t *r=buf+8+i*STRIDE;
        memcpy(tiles[*r],r+1,256);
        for (int l=0;l<4;l++) for (int t=0;t<8;t++) {
            const uint8_t *c=r+257+3*t;
            palette[l][*r][t]=rgb(c[0]*light[l]/255,c[1]*light[l]/255,c[2]*light[l]/255);
        }
    }
    prepare_tiles();
    int count=buf[6];
    free(buf);
    return count;
bad:
    free(buf);
    return -1;
}

static inline Vertex mix(Vertex a,Vertex b,float t)
{
    return (Vertex){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z),
                    a.u+t*(b.u-a.u),a.v+t*(b.v-a.v)};
}

// A convex quad intersected by one plane has at most five vertices.
static int clip(const Vertex *in,int count,Vertex out[6])
{
    int n=0;
    Vertex a=in[count-1];
    for (int i=0;i<count;i++) {
        Vertex b=in[i];
        if ((a.z>=NEAR_PLANE)!=(b.z>=NEAR_PLANE)) {
            Vertex c=mix(a,b,(NEAR_PLANE-a.z)/(b.z-a.z));
            c.z=NEAR_PLANE;
            out[n++]=c;
        }
        if (b.z>=NEAR_PLANE) out[n++]=b;
        a=b;
    }
    return n;
}

static inline int first_pixel(float x,int limit)
{
    if (x<=.5f) return 0;
    if (x>=limit+.5f) return limit;
    float shifted=x-.5f;
    int i=(int)shifted;
    return i+(shifted>i);
}

// Interpolate inverse depth and texture/depth. Correct UV at most eight
// pixels apart, using shorter spans for surfaces almost edge-on.
static void span(View *v,int y,Edge l,Edge r,int mat,int light)
{
    if (l.x>r.x) { Edge tmp=l; l=r; r=tmp; }
    int start=first_pixel(l.x,v->width), end=first_pixel(r.x,v->width);
    if (end<=start) return;
    float step=1.f/(r.x-l.x);
    float dz=(r.z-l.z)*step,du=(r.u-l.u)*step,dv=(r.v-l.v)*step;
    float t=start+.5f-l.x;
    float z=l.z+dz*t, u=l.u+du*t, w=l.v+dv*t;
    int row=y*v->width;
    // A fully hidden two-pixel span needs no perspective correction.
    if (end-start<=2 && (int)(z*DEPTH_SCALE)<=v->depth[row+start]) {
        if (end==start+1 || (int)((z+dz)*DEPTH_SCALE)<=v->depth[row+start+1]) return;
    }
    float scale=4096.f/z;
    int tx=(int)(u*scale),ty=(int)(w*scale);
    const uint8_t *tex=tiles[mat];
    const uint16_t *pal=palette[light][mat];
    if (end==start+1) {
        unsigned idx=tex[((ty>>4)&240)|((tx>>8)&15)];
        if (idx==255) return;
        v->depth[row+start]=(uint16_t)(z*DEPTH_SCALE);
        v->pixels[row+start]=(idx&8)?palette[light][GRASS][idx&7]:pal[idx];
        v->stats.shaded++;
        return;
    }
    for (int x=start;x<end;) {
        int n=end-x;
        if (n>8) n=8;
        while (n>1 && fabsf(dz)*n>z*.2f) n/=2;
        float next_z=z+n*dz;
        u+=n*du; w+=n*dv;
        // Keep the extrapolated endpoint positive for the final pixel.
        float k=(n==1 && x+1==end) ? 0.f : 4096.f/next_z;
        int ex=(int)(u*k),ey=(int)(w*k);
        int sx=(ex-tx)/n,sy=(ey-ty)/n;
        for (int i=0;i<n;i++,x++) {
            int at=row+x;
            int depth=(int)(z*DEPTH_SCALE);
            if (depth>v->depth[at]) {
                unsigned idx=tex[((ty>>4)&240)|((tx>>8)&15)];
                if (idx!=255) {
                    v->depth[at]=(uint16_t)depth;
                    v->pixels[at]=(idx&8)?palette[light][GRASS][idx&7]:pal[idx];
                    v->stats.shaded++;
                }
            }
            z+=dz; tx+=sx; ty+=sy;
        }
        z=next_z; tx=ex; ty=ey;
    }
}

static void polygon(View *v,Vertex *p,int n,int mat,int light)
{
    // Store one intersection per scanline, then walk the opposite edges.
    Edge sides[VIEW_H];
    int scan[6];
    for (int i=0;i<n;i++) {
        float iz=1.f/p[i].z;
        p[i].x=v->width*.5f+p[i].x*FOCUS*iz;
        p[i].y=VIEW_H*.5f-p[i].y*FOCUS*iz;
        scan[i]=first_pixel(p[i].y,VIEW_H);
        p[i].z=iz; p[i].u*=iz; p[i].v*=iz;
    }
    // Clipped quads are convex. Visit ascending edges first, then descending.
    for (int pass=0;pass<2;pass++) {
        for (int i=0;i<n;i++) {
            int j=i+1==n?0:i+1;
            int lo=pass?j:i, hi=pass?i:j;
            int first=scan[lo],last=scan[hi];
            if (first>=last) continue;
            Vertex a=p[lo],b=p[hi];
            float k=1.f/(b.y-a.y);
            Edge d={(b.x-a.x)*k,(b.z-a.z)*k,(b.u-a.u)*k,(b.v-a.v)*k};
            float t=first+.5f-a.y;
            Edge e={a.x+d.x*t,a.z+d.z*t,a.u+d.u*t,a.v+d.v*t};
            for (int y=first;y<last;y++) {
                if (!pass) sides[y]=e;
                else span(v,y,sides[y],e,mat,light);
                e.x+=d.x; e.z+=d.z; e.u+=d.u; e.v+=d.v;
            }
        }

    }
}

static void draw_face(View *v,const Quad *q,int shade,bool stream)
{
    if (shade&SUBMERGED_SHADE) {
        if (!v->submerged && !(v->shore && q->axis!=1)) return;
        shade&=~SUBMERGED_SHADE;
    }
    int d=q->axis, a=d==2?0:d+1, b=d==0?2:d-1;
    int mat=q->material&~UPPER_STRIP;
    bool half_top=mat==SLAB && d==1 && q->sign>0;
    float offset=half_top?-.5f:0;
    if (mat==TORCH) offset=d==1?(q->sign>0?-.25f:0):-.375f*q->sign;
    bool slope=stream && d==1 && q->sign>0;
    if (!slope && (v->eye[d]-q->start[d]-offset)*q->sign<=0) return;
    float p[3];
    for (int i=0;i<3;i++) p[i]=q->start[i]-v->eye[i];
    // A sphere centered on the face bounds the rectangle. Use a conservative
    // upper bound for its radius times the longest frustum plane normal.
    float cx=p[0],cy=p[1],cz=p[2];
    if (d==0) { cy+=.5f*q->du; cz+=.5f*q->dv; }
    if (d==1) { cz+=.5f*q->du; cx+=.5f*q->dv; }
    if (d==2) { cx+=.5f*q->du; cy+=.5f*q->dv; }
    if (half_top) cy-=.5f;
    else if (d!=1 && mat==SLAB) cy-=.25f;
    else if (q->material&UPPER_STRIP) cy+=.25f;
    float h0=cx*v->sy+cz*v->cy;
    float z0=cy*v->sp+h0*v->cp;
    float bound=.66f*(q->du+q->dv)+(slope?1.f:0.f);
    if (z0+bound<NEAR_PLANE || z0-bound>v->far_z || fabsf(cx*v->cy-cz*v->sy)>z0*v->kx+bound ||
        fabsf(cy*v->cp-h0*v->sp)>z0*v->ky+bound) return;
    Vertex raw[4],clipped[6];
    unsigned outside=31;
    float half=v->width*.5f/FOCUS;
    float du=q->du,dv=q->dv;
    p[d]+=offset;
    float au=0,bv=0;
    if (mat==TORCH) {
        Shape shape=shape_of(mat);
        float inset=shape.inset/16.f;
        au=a==1?0:inset; bv=b==1?0:inset;
        du=a==1?block_height(mat):1-2*inset;
        dv=b==1?block_height(mat):1-2*inset;
    }
    if (d!=1 && (mat==SLAB || (q->material&UPPER_STRIP))) {
        if (a==1) du=.5f;
        else dv=.5f;
    }
    for (int i=0;i<4;i++) {
        float u=au+((i==1 || i==2)?du:0), w=bv+((i>=2)?dv:0);
        if (q->material&UPPER_STRIP) { if (a==1) u+=.5f; else w+=.5f; }
        p[a]=q->start[a]-v->eye[a]+u;
        p[b]=q->start[b]-v->eye[b]+w;
        if (stream && (slope || (d!=1 && (a==1?u:w)==1))) {
            int x=q->start[0]+(a==0?(int)u:b==0?(int)w:0);
            int z=q->start[2]+(a==2?(int)u:b==2?(int)w:0);
            int y=q->start[1]-slope;
            unsigned top=water_corner(v->world,x,y,z);
            float height=top*.125f;
            if ((q->material&UPPER_STRIP) && height<.5f) height=.5f;
            p[1]=y+height-v->eye[1];
        }
        float h=p[0]*v->sy+p[2]*v->cy;
        float x=p[0]*v->cy-p[2]*v->sy, y=p[1]*v->cp-h*v->sp, z=p[1]*v->sp+h*v->cp;
        float mx=z*half, my=z*(VIEW_H*.5f/FOCUS);
        outside&=(z<NEAR_PLANE)|((x < -mx)<<1)|((x>mx)<<2)|((y < -my)<<3)|((y>my)<<4);
        raw[i]=(Vertex){x,y,z,a==1?w:u,a==1?u:w};
    }
    if (outside) return;
    bool near=raw[0].z<NEAR_PLANE || raw[1].z<NEAR_PLANE ||
              raw[2].z<NEAR_PLANE || raw[3].z<NEAR_PLANE;
    int n=near && !slope?clip(raw,4,clipped):4;
    if (n<3) return;
    v->stats.submitted++;
    if (mat==SLAB || mat==DOUBLE_SLAB) mat=BRICK;
    if (mat==GRASS && d!=1) mat=SIDE_GRASS;
    if (d==1 && mat==LOG) mat=LOG_END;
    if (d==1 && mat==GRASS && q->sign<0) mat=EARTH;
    int light=d==1?(q->sign>0?3:0):(d==0?2:1);
    int torch=(shade>>1)&7, indirect=shade>>4;
    int bank=shade&1;
    if (indirect) bank=7+indirect;
    static const unsigned glow[]={0,91,144,195,255};
    if (torch && glow[torch]>(bank?sky_factor(indirect):sun)) bank=1+torch;
    if (v->fog && !bank && z0>19.f) bank=z0>27.f?7:6;
    light+=bank*4;
    if (slope) {
        // A sloping top can be non-planar. Clip each triangle separately.
        for (int k=1;k<=2;k++) {
            Vertex tri[3]={raw[0],raw[k],raw[k+1]};
            int count=near?clip(tri,3,clipped):3;
            if (count>=3) polygon(v,near?clipped:tri,count,mat,light);
        }
    } else polygon(v,near?clipped:raw,n,mat,light);
}

static void face(View *v,const Quad *q,int shade)
{
    int d=q->axis;
    if (!v->sloped || (q->material&127)!=WATER || (d==1 && q->sign<0)) {
        draw_face(v,q,shade,false);
        return;
    }
    // Subdivide only at draw time, preserving the bounded greedy mesh.
    int a=(d+1)%3,b=(d+2)%3;
    for (int i=0;i<q->du;i++) for (int j=0;j<q->dv;j++) {
        Quad cell=*q;
        cell.start[a]+=i; cell.start[b]+=j;
        cell.du=cell.dv=1;
        draw_face(v,&cell,shade,true);
    }
}

static void sky(View *v)
{
    // A distant sun on a fixed world direction.
    float east=.32f*v->cy-.95f*v->sy, f=.32f*v->sy+.95f*v->cy;
    float up=.26f*v->cp-f*v->sp, front=.26f*v->sp+f*v->cp;
    for (int y=0;y<VIEW_H;y++) {
        int t=(int)(y-100*v->sp);
        t=t<0?0:t>64?64:t;
        uint16_t c=rgb((62+2*t)*sun/255,(148+t)*sun/255,(222+t/3)*sun/255);
        uint16_t *row=v->pixels+y*v->width;
        for (int x=0;x<v->width;x++) row[x]=c;
        if (front>.4f && fabsf(y-60+up*FOCUS/front)<6) {
            int center=(int)(v->width*.5f+east*FOCUS/front);
            for (int x=center-5;x<=center+5;x++)
                if (x>=0 && x<v->width) row[x]=sun<140?rgb(195,214,255):rgb(255,248,175);
        }
    }
}

Stats render(const World *world,Camera camera,int width,uint16_t *color,uint16_t *depth)
{
    View v={.world=world,.eye={camera.x,camera.y,camera.z},.width=width,.pixels=color,.depth=depth,
            .sy=sinf(camera.yaw),.cy=cosf(camera.yaw),.sp=sinf(camera.pitch),.cp=cosf(camera.pitch)};
    memset(depth,0,(size_t)width*VIEW_H*sizeof(*depth));
    sky(&v);
    // A section fits inside a sphere of radius sqrt(3)*SECTION/2.
    // Reject only if completely outside a frustum plane, then sort near first.
    int order[MAX_GROUPS], count=0;
    float distances[MAX_GROUPS];
    float kx=width*.5f/FOCUS, ky=VIEW_H*.5f/FOCUS;
    v.kx=kx; v.ky=ky;
    int ex=(int)floorf(camera.x),ey=(int)floorf(camera.y),ez=(int)floorf(camera.z);
    v.submerged=(unsigned)ex<SX && (unsigned)ey<SY && (unsigned)ez<SZ &&
        liquid(world->block[ez][ex][ey]);
    v.fog=!world->video.no_fog;
    v.far_z=world->video.range==1?32.f:world->video.range==2?20.f:1024.f;
    float radius=.867f*SECTION;
    float rx=radius*sqrtf(1+kx*kx), ry=radius*sqrtf(1+ky*ky);
    for (unsigned i=0;i<world->groups;i++) {
        const Group *g=&world->group[i];
        float dx=g->center[0]-camera.x,dy=g->center[1]-camera.y,dz=g->center[2]-camera.z;
        float h=dx*v.sy+dz*v.cy;
        float x=dx*v.cy-dz*v.sy, y=dy*v.cp-h*v.sp,z=dy*v.sp+h*v.cp;
        if (z+radius<NEAR_PLANE || z-radius>v.far_z || fabsf(x)>kx*z+rx || fabsf(y)>ky*z+ry) continue;
        int j=count++;
        float distance=dx*dx+dy*dy+dz*dz;
        while (j>0 && distances[j-1]>distance) {
            order[j]=order[j-1];
            distances[j]=distances[j-1];
            j--;
        }
        order[j]=i;
        distances[j]=distance;
    }
    for (int j=0;j<count;j++) {
        const Group *g=&world->group[order[j]];
        int section=((g->center[2]/SECTION)*(SX/SECTION)+g->center[0]/SECTION)*(SY/SECTION)+g->center[1]/SECTION;
        v.sloped=world->streams[section]!=0;
        // Shoreline walls can be in the section adjacent to a sloping cell.
        v.shore=v.sloped ||
            (g->center[0]>=SECTION && world->streams[section-2]) ||
            (g->center[0]<SX-SECTION && world->streams[section+2]) ||
            (g->center[2]>=SECTION && world->streams[section-8]) ||
            (g->center[2]<SZ-SECTION && world->streams[section+8]);
        if (!world->batched) {
            for (unsigned i=g->first;i<g->first+g->count;i++) face(&v,&world->faces[i],world->shade[i]);
            continue;
        }
        // Faces arrive ordered by axis, cell plane, then sign. For any
        // complete cell behind/ahead of the eye skip one whole facing.
        const uint16_t *ends=world->ends[order[j]];
        unsigned prev=0;
        for (int d=0;d<3;d++) {
            float eye=v.eye[d]-g->center[d]+SECTION/2;
            for (int k=0;k<SECTION;k++,ends+=2) {
                unsigned last=ends[1];
                if (prev==last) continue;
                unsigned start=eye>=k+1?ends[0]:prev;
                unsigned stop=eye<=k && !(v.sloped && d==1)?ends[0]:last;
                for (unsigned i=g->first+start;i<g->first+stop;i++)
                    face(&v,&world->faces[i],world->shade[i]);
                prev=last;
            }
        }
    }
    for (unsigned i=0;i<world->slide_count;i++) {
        SandSlide s=world->slides[i];
        v.eye[1]=camera.y-sand_offset(s);
        const uint8_t *col=world->block[s.z][s.x];
        int shade=world->above[s.z][s.x] || world->roof[s.z][s.x]>s.y+s.count;
        // Merge equal runs, skipping the internal caps between materials.
        for (int y=s.y,end;y<s.y+s.count;y=end) {
            for (end=y+1;end<s.y+s.count && col[end]==col[y];end++) {}
            for (int d=0;d<3;d++) for (int sign=-1;sign<=1;sign+=2) {
                if (d==1 && (sign<0?y!=s.y:end!=s.y+s.count)) continue;
                Quad q={{s.x,y,s.z},d,d==0?end-y:1,d==2?end-y:1,col[y],sign};
                if (sign>0) q.start[d]+=d==1?end-y:1;
                face(&v,&q,shade);
            }
        }
    }
    return v.stats;
}

// Small depth-tested pickup billboard in local window coordinates.
void marker(Camera c,int width,uint16_t *pixels,const uint16_t *depth,
            float x,float y,float z,uint16_t color)
{
    x-=c.x; y-=c.y; z-=c.z;
    if (fabsf(x)>32 || fabsf(y)>32 || fabsf(z)>32) return;
    float h=x*sinf(c.yaw)+z*cosf(c.yaw);
    float d=y*sinf(c.pitch)+h*cosf(c.pitch);
    if (d<.35f) return;
    int u=width/2+(int)((x*cosf(c.yaw)-z*sinf(c.yaw))*FOCUS/d);
    int v=VIEW_H/2-(int)((y*cosf(c.pitch)-h*sinf(c.pitch))*FOCUS/d);
    int r=(int)fminf(5,1+7/d);
    for (int j=v-r;j<=v+r;j++) for (int i=u-r;i<=u+r;i++) {
        if ((unsigned)i>=(unsigned)width || (unsigned)j>=VIEW_H) continue;
        int k=j*width+i;
        if (depth[k]<DEPTH_SCALE/d) pixels[k]=abs(i-u)==r || abs(j-v)==r?0xffff:color;
    }
}

// Overlay one targeted face. Clip each line before projection, then walk the
// dominant screen axis. Interpolate reciprocal depth just like the opaque pass.
static void stroke(int width,uint16_t *pixels,const uint16_t *buffer,Vertex a,Vertex b,uint16_t ink)
{
    if (a.z<NEAR_PLANE && b.z<NEAR_PLANE) return;
    if (a.z<NEAR_PLANE) a=mix(a,b,(NEAR_PLANE-a.z)/(b.z-a.z));
    if (b.z<NEAR_PLANE) b=mix(b,a,(NEAR_PLANE-b.z)/(a.z-b.z));
    float iz=1.f/a.z,jz=1.f/b.z;
    float x=width*.5f+a.x*FOCUS*iz,y=VIEW_H*.5f-a.y*FOCUS*iz;
    float dx=b.x*FOCUS*jz-a.x*FOCUS*iz,dy=a.y*FOCUS*iz-b.y*FOCUS*jz;
    int steps=(int)ceilf(fmaxf(fabsf(dx),fabsf(dy)));
    if (!steps) return;
    float dz=(jz-iz)*DEPTH_SCALE/steps;
    float depth=iz*DEPTH_SCALE;
    dx/=steps; dy/=steps;
    for (int i=0;i<=steps;i++,x+=dx,y+=dy,depth+=dz) {
        if (x<0 || y<0 || x>=width || y>=VIEW_H) continue;
        int k=(int)y*width+(int)x;
        // Require an existing surface. Allow half a pixel's depth slope.
        if (buffer[k] && buffer[k]<=depth+depth*.012f+2) pixels[k]=ink;
    }
}

void target_face(Camera c,int width,uint16_t *pixels,const uint16_t *depth,
                 const int cell[3],const int normal[3],unsigned cracks,int material)
{
    int d=normal[0]?0:normal[1]?1:normal[2]?2:-1;
    if (d<0) return;
    int a=(d+1)%3,b=(d+2)%3;
    float sy=sinf(c.yaw),cy=cosf(c.yaw),sp=sinf(c.pitch),cp=cosf(c.pitch);
    float p[]={cell[0]-c.x,cell[1]-c.y,cell[2]-c.z};
    float inset=shape_of(material).inset/16.f;
    p[0]+=inset; p[2]+=inset;
    if (normal[d]>0) p[d]+=d==1?block_height(material):1-2*inset;
    // Branch from the impact outward. Every stage extends existing fissures.
    static const uint8_t uv[][2]={
        {0,0},{16,0},{16,16},{0,16},{8,8},{6,7},{7,5},{5,4},{4,1},
        {10,9},{13,8},{15,10},{7,11},{4,12},{3,15},{9,13},{8,16},
        {11,6},{12,3},{15,2},{3,7},{1,5},{12,12},{14,14},{1,11},{9,2}
    };
    static const uint8_t edges[][2]={
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{4,9},{5,6},{4,12},{9,10},{6,7},{12,13},{9,17},
        {10,11},{5,20},{12,15},{7,8},{17,18},{13,14},{9,22},{20,21},
        {15,16},{18,19},{22,23},{13,24},{6,25}
    };
    Vertex points[sizeof(uv)/sizeof(uv[0])];
    for (unsigned i=0;i<(cracks?sizeof(uv)/sizeof(uv[0]):4);i++) {
        float q[]={p[0],p[1],p[2]};
        q[a]+=(uv[i][0]+.25f)/16.5f;
        q[b]+=(uv[i][1]+.25f)/16.5f;
        if (inset) {
            q[0]=p[0]+(q[0]-p[0])*(1-2*inset);
            q[2]=p[2]+(q[2]-p[2])*(1-2*inset);
        }
        if (d!=1) q[1]=p[1]+(q[1]-p[1])*block_height(material);
        float h=q[0]*sy+q[2]*cy;
        points[i]=(Vertex){q[0]*cy-q[2]*sy,q[1]*cp-h*sp,q[1]*sp+h*cp,0,0};
    }
    uint16_t outline=(material==SAND || material==SNOW)?0x2145:0xffec;
    for (unsigned i=0;i<4+(cracks>10?10:cracks)*2+(cracks>=10);i++)
        stroke(width,pixels,depth,points[edges[i][0]],points[edges[i][1]],i<4?outline:0x1082);
}

// Small isometric in-hand block. Use the active terrain palette, including SD.
static uint16_t sample_tile(int mat,int light,int u,int v)
{
    unsigned idx=tiles[mat][(v&15)*16+(u&15)];
    if (idx==255) idx=2;
    return palette[light][(idx&8)?GRASS:mat][idx&7];
}

void held_block(uint16_t *pixels,int width,unsigned material,float swing)
{
    if (!material || material>=MAT_COUNT) return;
    int mat=(material==SLAB || material==DOUBLE_SLAB)?BRICK:(int)material;
    int side=mat==GRASS?SIDE_GRASS:mat;
    int top=mat==LOG?LOG_END:mat;
    int height=material==SLAB?6:12;
    strike_hand(pixels,width,0,swing);
    int x0=width-27-(int)((width/2-27)*.70f*swing),y0=72-(int)(15*swing);
    if (material==TORCH) {
        for (int y=0;y<18;y++) for (int x=-2;x<2;x++)
            pixels[(y0+y-3)*width+x0+x]=sample_tile(TORCH,23,x,11-y*2/3);
        return;
    }
    for (int x=-12;x<12;x++) {
        int slope=(x<0?-1-x:x)/2;
        for (int y=slope-6;y<6-slope;y++) {
            int u=(x+2*y+24)/3,v=(2*y-x+23)/3;
            pixels[(y0+y)*width+x0+x]=sample_tile(top,3,u,v);
        }
        for (int y=0;y<height;y++) {
            int u=((x<0?x+12:x)*4)/3;
            pixels[(y0+6-slope+y)*width+x0+x]=
                sample_tile(side,x<0?2:1,u,(height-1-y)*4/3);
        }
    }
}

// One short burst at a time, no heap allocation or persistent entities.
void fragments(Camera c,int width,uint16_t *pixels,const uint16_t *depth,Debris burst)
{
    if (!burst.material || burst.material>=MAT_COUNT || burst.age>=.32f) return;
    static const int8_t velocity[6][3]={
        {-5,5,-2},{2,3,6},{-3,2,4},{4,6,-4},{6,2,1},{-2,7,-5}
    };
    int mat=(burst.material==SLAB || burst.material==DOUBLE_SLAB)?BRICK:(int)burst.material;
    float sy=sinf(c.yaw),cy=cosf(c.yaw),sp=sinf(c.pitch),cp=cosf(c.pitch);
    float t=burst.age;
    for (int i=0;i<6;i++) {
        float x=burst.x-c.x+velocity[i][0]*.32f*t;
        float y=burst.y-c.y+velocity[i][1]*.4f*t-6*t*t;
        float z=burst.z-c.z+velocity[i][2]*.32f*t;
        float forward=x*sy+z*cy,d=y*sp+forward*cp;
        if (d<NEAR_PLANE) continue;
        int u=width/2+(int)((x*cy-z*sy)*FOCUS/d);
        int v=VIEW_H/2-(int)((y*cp-forward*sp)*FOCUS/d);
        if ((unsigned)u>=(unsigned)(width-1) || (unsigned)v>=VIEW_H-1) continue;
        for (int j=0;j<4;j++) {
            int k=(v+j/2)*width+u+j%2;
            if (depth[k]<DEPTH_SCALE/d)
                pixels[k]=sample_tile(mat,2+i%2,i*3+j%2,i*7+j/2);
        }
    }
}

// A camera-space view model. All parts share the wrist transform. Draw the
// convex parts from fingers to elbow after the world, without touching its Z.
typedef struct { float x,y; } ScreenPoint;
typedef struct { float x,y,z,sy,cy,sp,cp,sr,cr; } Wrist;

static ScreenPoint project_hand(Wrist a,float x,float y,float z,int width)
{
    float u=x*a.cr-y*a.sr,v=x*a.sr+y*a.cr;
    float d=z*a.cp-v*a.sp;
    float k=FOCUS/(a.z+d*a.cy-u*a.sy);
    return (ScreenPoint){width*.5f+(a.x+u*a.cy+d*a.sy)*k,
                         VIEW_H*.5f+(a.y+v*a.cp+z*a.sp)*k};
}

static void flat_quad(uint16_t *dst,int width,ScreenPoint p[4],uint16_t ink)
{
    if ((p[1].x-p[0].x)*(p[2].y-p[0].y)<=(p[2].x-p[0].x)*(p[1].y-p[0].y)) return;
    int left[VIEW_H],right[VIEW_H],lo=VIEW_H,hi=0;
    for (int i=0;i<4;i++) {
        ScreenPoint a=p[i],b=p[(i+1)%4];
        int *bound=a.y<b.y?right:left;
        if (a.y>b.y) { ScreenPoint t=a;a=b;b=t; }
        int y=(int)ceilf(a.y-.5f),end=(int)ceilf(b.y-.5f);
        if (y<0) y=0;
        if (end>VIEW_H) end=VIEW_H;
        if (end<=y) continue;
        float dx=(b.x-a.x)/(b.y-a.y),x=a.x+(y+.5f-a.y)*dx;
        if (y<lo) lo=y;
        if (end>hi) hi=end;
        for (;y<end;y++,x+=dx) bound[y]=(int)ceilf(x-.5f);
    }
    for (int y=lo;y<hi;y++) {
        int end=right[y]<width?right[y]:width;
        for (int x=left[y]<0?0:left[y];x<end;x++) dst[y*width+x]=ink;
    }
}

static void part(uint16_t *dst,int width,Wrist a,float x,float y,float z,
                 float dx,float dy,float dz,uint16_t base)
{
    static const uint8_t faces[6][4]={{0,1,3,2},{4,6,7,5},{0,4,5,1},
                                      {2,3,7,6},{0,2,6,4},{1,5,7,3}};
    static const int gain[]={192,164,255,115,204,146};
    ScreenPoint corners[8];
    for (int i=0;i<8;i++)
        corners[i]=project_hand(a,x+(i&1?dx:0),y+(i&2?dy:0),z+(i&4?dz:0),width);
    for (int i=0;i<6;i++) {
        ScreenPoint p[4];
        for (int j=0;j<4;j++) p[j]=corners[faces[i][j]];
        int f=gain[i]*(160+sun*95/255)/255;
        flat_quad(dst,width,p,rgb((base>>11)*8*f/255,((base>>5)&63)*4*f/255,(base&31)*8*f/255));
    }
}

void strike_hand(uint16_t *pixels,int width,int tool,float swing)
{
    float yaw=-.48f+.31f*swing,pitch=-.56f+.30f*swing,roll=-.18f-.64f*swing;
    Wrist a={(width*.5f-22)*(1-.69f*swing),27-18*swing,96+14*swing,
             sinf(yaw),cosf(yaw),sinf(pitch),cosf(pitch),sinf(roll),cosf(roll)};
    if (tool>0 && tool<=3) {
        static const uint16_t metal[]={0,0xef0e,0xdefb,0xfd48};
        part(pixels,width,a,-6,-30,1,4,44,4,0xc489);
        part(pixels,width,a,-16,-32,0,25,5,6,metal[tool]);
        part(pixels,width,a,-20,-29,0,5,6,6,metal[tool]);
        part(pixels,width,a,8,-29,0,5,6,6,metal[tool]);
    }
    part(pixels,width,a,-10,-10,-6,20,20,19,0xfcce);
    part(pixels,width,a,-11,-4,-5,5,9,13,0xf5f1);
    part(pixels,width,a,-10,-10,-12,20,20,6,0xeeb4);
    part(pixels,width,a,-10,-10,-17,20,20,5,0x142d);
    part(pixels,width,a,-10,-10,-72,20,20,55,0x35b7);
}

// Small impacts on the near side of the face. Only a successful commit
// emits the larger burst from the centre of the removed block.
void strike_chips(Camera c,int width,uint16_t *pixels,const uint16_t *depth,
                  float distance,int material,int elapsed)
{
    int phase=elapsed%240;
    if (phase<96 || distance<.3f) return;
    float d=distance-.11f,h=d*cosf(c.pitch);
    Debris chips={c.x+h*sinf(c.yaw),c.y+d*sinf(c.pitch),c.z+h*cosf(c.yaw),
                  (phase-96)*.001f,material};
    fragments(c,width,pixels,depth,chips);
}
