#include "voxel.h"
#include <math.h>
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
    return mesh_update(w,NULL,NULL);
}

// Reuse unchanged sections from the previous snapshot. A boundary edit also
// affects the neighboring section that owns the opposite face.
static bool dirty(const int origin[3],const int cell[3])
{
    int distance=0;
    for (int i=0;i<3;i++) {
        int u=cell[i]-origin[i];
        if (u<0) distance-=u;
        if (u>=SECTION) distance+=u-SECTION+1;
    }
    return distance<=1;
}

bool mesh_update(World *w,const World *src,const int cell[3])
{
    _Static_assert(SX%SECTION==0 && SY%SECTION==0 && SZ%SECTION==0,"whole sections");
    const int size[]={SX,SY,SZ};
    uint8_t mask[SECTION][SECTION];
    w->count=w->exposed=0;
    w->groups=0;
    for (int oz=0;oz<SZ;oz+=SECTION)
    for (int ox=0;ox<SX;ox+=SECTION)
    for (int oy=0;oy<SY;oy+=SECTION) {
        int origin[]={ox,oy,oz};
        Group *g=&w->group[w->groups];
        g->first=w->count;
        if (src && !dirty(origin,cell)) {
            for (unsigned n=0;n<src->groups;n++) {
                const Group *old=&src->group[n];
                if (old->center[0]!=ox+SECTION/2 || old->center[1]!=oy+SECTION/2 ||
                    old->center[2]!=oz+SECTION/2) continue;
                if (w->count+old->count>MAX_QUADS) return false;
                memcpy(w->faces+w->count,src->faces+old->first,old->count*sizeof(Quad));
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
                    p[d]=neighbor;
                    if (m && neighbor>=0 && neighbor<size[d]) {
                        int other=w->block[p[2]][p[0]][p[1]];
                        if (other && d==1) {
                            // A slab never touches the block above it.
                            if ((sign>0?m:other)!=SLAB) m=0;
                        } else if (other) {
                            if (other==SLAB && m!=SLAB) m|=UPPER_STRIP;
                            else m=0;
                        }
                    }
                    mask[v][u]=(uint8_t)m;
                    w->exposed+=(m!=0);
                }
                for (int v=0;v<SECTION;v++) for (int u=0;u<SECTION;) {
                    int m=mask[v][u];
                    if (!m) { u++; continue; }
                    int end=u+1;
                    bool partial=d!=1 && (m==SLAB || (m&UPPER_STRIP));
                    if (!(partial && a==1))
                        while (end<SECTION && mask[v][end]==m) end++;
                    int top=v+1;
                    while (top<SECTION && !(partial && b==1)) {
                        int x=u;
                        while (x<end && mask[top][x]==m) x++;
                        if (x!=end) break;
                        top++;
                    }
                    if (w->count>=MAX_QUADS) return false;
                    Quad *q=&w->faces[w->count++];
                    q->start[d]=k+(sign>0); q->start[a]=i+u; q->start[b]=j+v;
                    q->axis=d; q->sign=sign; q->material=m; q->du=end-u; q->dv=top-v;
                    for (int y=v;y<top;y++) memset(&mask[y][u],0,end-u);
                    u=end;
                }
            }
        }
        g->count=w->count-g->first;
        if (g->count) {
            for (int d=0;d<3;d++) g->center[d]=origin[d]+SECTION/2;
            w->groups++;
        }
    }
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
