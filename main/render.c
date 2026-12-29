#include "voxel.h"
#include <math.h>
#include <string.h>

#define NEAR_PLANE 0.20f
#define FOCUS 96.f
#define DEPTH_SCALE 12000.f

typedef struct { float x,y,z,u,v; } Vertex;
typedef struct { float x,z,u,v; } Edge;
typedef struct {
    float eye[3], sy,cy,sp,cp;
    float xc[SX+1],xs[SX+1],zc[SZ+1],zs[SZ+1],yc[SY+1],ys[SY+1];
    int width;
    uint16_t *pixels,*depth;
    Stats stats;
} View;

enum { SIDE_GRASS=MAT_COUNT, TEXTURES };
static uint8_t tiles[TEXTURES][256];
static uint16_t palette[4][TEXTURES][8];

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
        {224,242,247},{146,94,57}
    };
    const int light[]={139,183,213,255};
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
            unsigned r=(x*113u+y*151u+m*89u)*2654435761u;
            int value=2+(int)((r^(r>>9))&3);
            if (m==LOG) value=(x+((r>>8)&1))%4+1;
            if (m==BRICK && (y%8==0 || (x+8*(y/8))%16==0)) value=0;
            if (m==WATER) value=((x/4+y*5)%11<2)?7:3;
            if (m==PINE || m==GOLD) value=(r>>15)&7;
            if (m==ROCK && ((x/4+y/3)%4==0)) value-=2;
            if (m==SIDE_GRASS && y>=12+(int)((r>>10)%3)) value|=8;
            tiles[m][16*y+x]=(uint8_t)value;
        }
    }
}

static inline Vertex mix(Vertex a,Vertex b,float t)
{
    return (Vertex){a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z),
                    a.u+t*(b.u-a.u),a.v+t*(b.v-a.v)};
}

// A convex quad intersected by one plane has at most five vertices.
static int clip(const Vertex in[4],Vertex out[6])
{
    int n=0;
    Vertex a=in[3];
    for (int i=0;i<4;i++) {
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
    return (int)ceilf(x-.5f);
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
    // Distant terrain often covers only one pixel on a row.
    if (end==start+1) {
        int at=y*v->width+start;
        int depth=(int)(z*DEPTH_SCALE);
        if (depth<=v->depth[at]) return;
        float factor=4096.f/z;
        int x=(int)(u*factor),b=(int)(w*factor);
        unsigned idx=tiles[mat][((b>>4)&240)|((x>>8)&15)];
        v->pixels[at]=palette[light][(idx&8)?GRASS:mat][idx&7];
        v->depth[at]=depth;
        v->stats.shaded++;
        return;
    }
    float scale=4096.f/z;
    int tx=(int)(u*scale),ty=(int)(w*scale);
    int row=y*v->width;
    const uint8_t *tex=tiles[mat];
    const uint16_t *pal=palette[light][mat];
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
                v->depth[at]=(uint16_t)depth;
                unsigned idx=tex[((ty>>4)&240)|((tx>>8)&15)];
                v->pixels[at]=(idx&8)?palette[light][GRASS][idx&7]:pal[idx];
                v->stats.shaded++;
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
    int left=0;
    for (int i=0;i<n;i++) {
        float iz=1.f/p[i].z;
        p[i].x=v->width*.5f+p[i].x*FOCUS*iz;
        p[i].y=VIEW_H*.5f-p[i].y*FOCUS*iz;
        p[i].z=iz; p[i].u*=iz; p[i].v*=iz;
    }
    for (int pass=0;pass<2;pass++) {
        for (int i=0;i<n;i++) {
            Vertex a=p[i],b=p[(i+1)%n];
            if ((a.y>b.y)!=pass) continue;
            if (pass) { Vertex tmp=a; a=b; b=tmp; }
            int first=first_pixel(a.y,VIEW_H),last=first_pixel(b.y,VIEW_H);
            if (first>=last) continue;
            float k=1.f/(b.y-a.y);
            Edge d={(b.x-a.x)*k,(b.z-a.z)*k,(b.u-a.u)*k,(b.v-a.v)*k};
            float t=first+.5f-a.y;
            Edge e={a.x+d.x*t,a.z+d.z*t,a.u+d.u*t,a.v+d.v*t};
            for (int y=first;y<last;y++) {
                if (!pass) { sides[y]=e; left++; }
                else span(v,y,sides[y],e,mat,light);
                e.x+=d.x; e.z+=d.z; e.u+=d.u; e.v+=d.v;
            }
        }
        if (!left) return;
    }
}

static void face(View *v,const Quad *q)
{
    int d=q->axis;
    if ((v->eye[d]-q->start[d])*q->sign<=0) return;
    Vertex raw[4],clipped[6];
    unsigned outside=31, any=0;
    const int x0=q->start[0], y0=q->start[1], z0=q->start[2];
    for (int i=0;i<4;i++) {
        int u=(i==1 || i==2)?q->du:0,w=i>=2?q->dv:0;
        int a=x0+(d==1?w:d==2?u:0);
        int b=y0+(d==0?u:d==2?w:0);
        int c=z0+(d==0?w:d==1?u:0);
        float h=v->xs[a]+v->zc[c];
        float x=v->xc[a]-v->zs[c],y=v->yc[b]-h*v->sp,z=v->ys[b]+h*v->cp;
        float mx=z*(v->width*.5f/FOCUS), my=z*(VIEW_H*.5f/FOCUS);
        unsigned code=(z<NEAR_PLANE)|((x < -mx)<<1)|((x>mx)<<2)|((y < -my)<<3)|((y>my)<<4);
        outside&=code;
        any|=code;
        raw[i]=(Vertex){x,y,z,d==0?w:u,d==0?u:w};
    }
    if (outside) return;
    int n=(any&1)?clip(raw,clipped):4;
    if (n<3) return;
    v->stats.submitted++;
    int mat=q->material;
    if (mat==GRASS && d!=1) mat=SIDE_GRASS;
    int light=d==1?(q->sign>0?3:0):(d==0?2:1);
    polygon(v,(any&1)?clipped:raw,n,mat,light);
}

static void sky(View *v)
{
    // A distant sun on a fixed world direction.
    float east=.32f*v->cy-.95f*v->sy, f=.32f*v->sy+.95f*v->cy;
    float up=.26f*v->cp-f*v->sp, front=.26f*v->sp+f*v->cp;
    for (int y=0;y<VIEW_H;y++) {
        int t=(int)(y-100*v->sp);
        t=t<0?0:t>64?64:t;
        uint16_t c=rgb(62+2*t,148+t,222+t/3);
        uint16_t *row=v->pixels+y*v->width;
        for (int x=0;x<v->width;x++) row[x]=c;
        if (front>.4f && fabsf(y-60+up*FOCUS/front)<6) {
            int center=(int)(v->width*.5f+east*FOCUS/front);
            for (int x=center-5;x<=center+5;x++)
                if (x>=0 && x<v->width) row[x]=rgb(255,248,175);
        }
    }
}

Stats render(const World *world,Camera camera,int width,uint16_t *color,uint16_t *depth)
{
    View v={.eye={camera.x,camera.y,camera.z},.width=width,.pixels=color,.depth=depth,
            .sy=sinf(camera.yaw),.cy=cosf(camera.yaw),.sp=sinf(camera.pitch),.cp=cosf(camera.pitch)};
    memset(depth,0,(size_t)width*VIEW_H*sizeof(*depth));
    sky(&v);
    // Cache the six rotation products for each distinct grid coordinate.
    for (int i=0;i<=SX;i++) { v.xc[i]=(i-camera.x)*v.cy; v.xs[i]=(i-camera.x)*v.sy; }
    for (int i=0;i<=SZ;i++) { v.zc[i]=(i-camera.z)*v.cy; v.zs[i]=(i-camera.z)*v.sy; }
    for (int i=0;i<=SY;i++) { v.yc[i]=(i-camera.y)*v.cp; v.ys[i]=(i-camera.y)*v.sp; }
    // A section fits inside a sphere of radius sqrt(3)*SECTION/2.
    // Reject only if completely outside a frustum plane, then sort near first.
    int order[MAX_GROUPS], count=0;
    float distances[MAX_GROUPS];
    float kx=width*.5f/FOCUS, ky=VIEW_H*.5f/FOCUS;
    float radius=.867f*SECTION;
    float rx=radius*sqrtf(1+kx*kx), ry=radius*sqrtf(1+ky*ky);
    for (unsigned i=0;i<world->groups;i++) {
        const Group *g=&world->group[i];
        float dx=g->center[0]-camera.x,dy=g->center[1]-camera.y,dz=g->center[2]-camera.z;
        float h=dx*v.sy+dz*v.cy;
        float x=dx*v.cy-dz*v.sy, y=dy*v.cp-h*v.sp,z=dy*v.sp+h*v.cp;
        if (z+radius<NEAR_PLANE || fabsf(x)>kx*z+rx || fabsf(y)>ky*z+ry) continue;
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
        for (unsigned i=g->first;i<g->first+g->count;i++) face(&v,&world->faces[i]);
    }
    return v.stats;
}
