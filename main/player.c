#include "player.h"
#include <math.h>
#include <string.h>

#define DT .05f
#define EPS .0001f
static const int limits[3]={SX,SY,SZ};
static const float lo[3]={-.30f,0,-.30f}, hi[3]={.30f,1.75f,.30f};

static bool inside(const int v[3])
{
    for (int i=0;i<3;i++) if (v[i]<0 || v[i]>=limits[i]) return false;
    return true;
}

static bool solid(const World *w,int x,int y,int z)
{
    if (x<0 || x>=SX || y<0 || y>=SY || z<0 || z>=SZ) return true;
    int m=w->block[z][x][y];
    return m!=AIR && !liquid(m) && m!=TORCH;
}

static bool blocked(const World *w,const float pos[3])
{
    int a[3],b[3];
    for (int i=0;i<3;i++) {
        a[i]=(int)floorf(pos[i]+lo[i]+EPS);
        b[i]=(int)floorf(pos[i]+hi[i]-EPS);
    }
    for (int z=a[2];z<=b[2];z++)
    for (int x=a[0];x<=b[0];x++)
    for (int y=a[1];y<=b[1];y++) {
        if (!solid(w,x,y,z)) continue;
        if (x<0 || x>=SX || y<0 || y>=SY || z<0 || z>=SZ) return true;
        if (pos[1]+EPS<y+block_height(w->block[z][x][y])) return true;
    }
    return false;
}

bool player_blocked(const World *w,const Player *p) { return blocked(w,p->pos); }

bool spawn_player(const World *w,Player *p)
{
    // Prefer dry ground, then a swimmable surface. Never spawn in lava.
    // Search in expanding squares so a flooded row cannot hide nearby land.
    Player swimmer={0};
    for (int r=0;r<=SX/2;r++)
    for (int dz=-r;dz<=r;dz++) for (int dx=-r;dx<=r;dx++) {
        if (dx!=-r && dx!=r && dz!=-r && dz!=r) continue;
        int x=SX/2+dx,z=SZ/2+dz;
        if ((unsigned)x>=SX || (unsigned)z>=SZ) continue;
        for (int y=SY-2;y>0;y--) {
            const uint8_t *col=w->block[z][x];
            if (col[y]!=AIR || col[y+1]!=AIR) continue;
            Player q={.pos={x+.5f,y,z+.5f},.pitch=-.45f,.grounded=true};
            if (col[y-1]==WATER && !swimmer.pos[0]) {
                swimmer=q;
                swimmer.grounded=false;
                swimmer.pos[1]-=.5f;
            }
            if (!solid(w,x,y-1,z)) continue;
            q.pos[1]=y-1+block_height(col[y-1]);
            if (!blocked(w,q.pos)) { *p=q; return true; }
        }
    }
    if (swimmer.pos[0]) { *p=swimmer; return true; }
    return false;
}

Camera eyes(const Player *p)
{
    return (Camera){p->pos[0],p->pos[1]+1.55f,p->pos[2],p->yaw,p->pitch};
}

// Substeps smaller than one cell prevent tunneling. On contact snap only
// the leading face to the crossed plane, leaving tangential velocity intact.
static void slide(const World *w,Player *p,int axis)
{
    float delta=p->speed[axis]*DT;
    int count=1+(int)(fabsf(delta)*4);
    for (int i=0;i<count;i++) {
        float old=p->pos[axis];
        p->pos[axis]+=delta/count;
        if (!blocked(w,p->pos)) continue;
        if (axis!=1 && p->grounded) {
            // Check headroom at both ends, then settle onto the raised surface.
            float raised[3]={p->pos[0],p->pos[1]+.5f,p->pos[2]};
            if (!blocked(w,raised)) {
                raised[axis]=old;
                if (!blocked(w,raised)) {
                    p->pos[1]+=.5f;
                    continue;
                }
            }
        }
        if (axis==1 && delta<0) {
            // Substeps are shorter than half a block. Land on the next
            // half-grid boundary, including an integer full block top.
            p->pos[1]=floorf((old+EPS)*2.f)*.5f;
            p->grounded=true;
        } else if (delta>0) p->pos[axis]=ceilf(old+hi[axis]-EPS)-hi[axis];
        else if (delta<0) p->pos[axis]=floorf(old+lo[axis]+EPS)-lo[axis];
        p->speed[axis]=0;
        return;
    }
}

static bool touching(const World *w,const Player *p,int fluid)
{
    int y=(int)floorf(p->pos[1]+.2f);
    if ((unsigned)y>=SY) return false;
    for (int i=-1;i<=1;i+=2) for (int j=-1;j<=1;j+=2) {
        int x=(int)floorf(p->pos[0]+.27f*i),z=(int)floorf(p->pos[2]+.27f*j);
        if ((unsigned)x<SX && (unsigned)z<SZ && w->block[z][x][y]==fluid) return true;
    }
    return false;
}

bool player_wet(const World *w,const Player *p)
{
    return touching(w,p,WATER) || touching(w,p,LAVA);
}

bool player_hot(const World *w,const Player *p) { return touching(w,p,LAVA); }

static void move(const World *w,Player *p,Motion m,bool hover,float lift)
{
    p->yaw=remainderf(p->yaw+m.turn*DT*2.1f,6.2831853f);
    p->pitch=fmaxf(-1.48f,fminf(1.48f,p->pitch+m.tilt*DT*1.6f));
    bool wet=!hover && player_wet(w,p);
    float v=(wet?2.1f:4.f)/fmaxf(1.f,sqrtf(m.forward*m.forward+m.side*m.side));
    float s=sinf(p->yaw),c=cosf(p->yaw),acc=p->grounded?.55f:.13f;
    if (wet) acc=.22f;
    else if (p->grounded && !hover) {
        int floor_cell[]={(int)p->pos[0],(int)floorf(p->pos[1]-.05f),(int)p->pos[2]};
        if (inside(floor_cell)) {
            int m=w->block[floor_cell[2]][floor_cell[0]][floor_cell[1]];
            if (m==SNOW) acc=.14f;
            if (m==ICE) acc=.065f;
            if (m==SAND) { acc=.72f; v*=.84f; }
        }
    }
    p->speed[0]+=acc*(v*(m.forward*s+m.side*c)-p->speed[0]);
    p->speed[2]+=acc*(v*(m.forward*c-m.side*s)-p->speed[2]);
    if (hover) p->speed[1]=lift*6.f;
    else if (wet) {
        p->speed[1]=p->speed[1]*.8f+(m.jump?.75f:-.32f);
    } else {
        if (p->grounded && m.jump) p->speed[1]=8.f;
        p->speed[1]=fmaxf(-25.f,p->speed[1]-21.f*DT);
    }
    p->grounded=false;
    slide(w,p,1);
    slide(w,p,0);
    slide(w,p,2);
}

void player_step(const World *w,Player *p,Motion m) { move(w,p,m,false,0); }
void player_hover(const World *w,Player *p,Motion m,float lift) { move(w,p,m,true,lift); }

bool pick(const World *w,Camera c,float reach,Hit *h)
{
    float origin[]={c.x,c.y,c.z};
    float dir[]={sinf(c.yaw)*cosf(c.pitch),sinf(c.pitch),cosf(c.yaw)*cosf(c.pitch)};
    int step[3];
    float next[3],stride[3];
    *h=(Hit){0};
    for (int i=0;i<3;i++) {
        h->cell[i]=(int)floorf(origin[i]);
        step[i]=dir[i]<0?-1:1;
        stride[i]=fabsf(dir[i])<1e-6f?INFINITY:fabsf(1.f/dir[i]);
        float gap=(h->cell[i]+(step[i]>0)-origin[i])*step[i];
        next[i]=isinf(stride[i])?INFINITY:gap*stride[i];
    }
    while (inside(h->cell) && h->distance<=reach) {
        int m=w->block[h->cell[2]][h->cell[0]][h->cell[1]];
        if (m!=AIR && !liquid(m)) {
            Shape shape=shape_of(m);
            if (shape.height==16 && !shape.inset) { h->material=m; return true; }
            float enter=h->distance,leave=reach;
            int face=-1;
            for (int i=0;i<3;i++) {
                float lo_edge=h->cell[i]+(i==1?0:shape.inset/16.f);
                float hi_edge=h->cell[i]+(i==1?shape.height:16-shape.inset)/16.f;
                if (isinf(stride[i])) {
                    if (origin[i]<lo_edge || origin[i]>=hi_edge) leave=-1;
                } else {
                    float a=((step[i]>0?lo_edge:hi_edge)-origin[i])/dir[i];
                    float b=((step[i]>0?hi_edge:lo_edge)-origin[i])/dir[i];
                    if (a>enter) { enter=a; face=i; }
                    if (b<leave) leave=b;
                }
            }
            if (enter<=leave) {
                if (face>=0) {
                    memset(h->normal,0,sizeof(h->normal));
                    h->normal[face]=-step[face];
                }
                h->distance=enter;
                h->material=m;
                return true;
            }
        }
        int axis=next[1]<next[0]?1:0;
        if (next[2]<next[axis]) axis=2;
        h->distance=next[axis];
        for (int i=0;i<3;i++) h->normal[i]=0;
        h->normal[axis]=-step[axis];
        h->cell[axis]+=step[axis];
        next[axis]+=stride[axis];
    }
    return false;
}

bool edit(const World *src,World *stage,const Player *p,bool place,uint8_t mat)
{
    return edit_layer(src,stage,p,place,mat,true);
}

void resolve_edit(Hit *h,bool place,uint8_t *mat)
{
    if (!place) { *mat=AIR; return; }
    if (*mat==SLAB && h->material==SLAB && h->normal[1]==1) {
        *mat=DOUBLE_SLAB;
        return;
    }
    for (int i=0;i<3;i++) h->cell[i]+=h->normal[i];
}

bool edit_layer(const World *src,World *stage,const Player *p,bool place,uint8_t mat,bool floor_locked)
{
    EditResult result;
    return stage_edit(src,stage,p,place,mat,floor_locked,true,&result);
}

bool stage_edit(const World *src,World *stage,const Player *p,bool place,uint8_t mat,
                bool floor_locked,bool ceiling,EditResult *out)
{
    Hit h;
    if (src==stage || !pick(src,eyes(p),5.f,&h)) return false;
    if (place && (!mat || !valid_block(mat) || mat==DOUBLE_SLAB)) return false;
    resolve_edit(&h,place,&mat);
    if (place) {
        if (!inside(h.cell)) return false;
        int old=src->block[h.cell[2]][h.cell[0]][h.cell[1]];
        if (mat==DOUBLE_SLAB ? old!=SLAB : old!=AIR && (!liquid(old) || liquid(mat))) return false;
    }
    if (floor_locked && !h.cell[1]) return false;
    int x=h.cell[0],y=h.cell[1],z=h.cell[2];
    if (falling_at(src,x,z)) return false;
    // Replacing an isolated water cell consumes it immediately. For a
    // connected pool leave a dry sponge for the terrain worker to process.
    if (place && mat==SPONGE && src->block[z][x][y]==WATER) {
        mat=WET_SPONGE;
        for (int d=0;d<3;d++) for (int sign=-1;sign<=1;sign+=2) {
            int v[3]={x,y,z};
            v[d]+=sign;
            if (inside(v) && src->block[v[2]][v[0]][v[1]]==WATER) mat=SPONGE;
        }
    }
    const uint8_t *col=src->block[z][x];
    int top=y,bottom=y;
    if (!place) while (top+1<SY && gravity_block(col[top+1])) top++;
    if (gravity_block(mat) || top>y) {
        // Refuse incomplete columns at streaming boundaries. Never turn the
        // bottom of a transient window into a permanent invisible floor.
        if (top>y && top==SY-1 && !ceiling) return false;
        while (bottom>0 && (col[bottom-1]==AIR || liquid(col[bottom-1]))) bottom--;
        if (!bottom) return false;
    }
    if (place) h.cell[1]=bottom;
    memcpy(out->cell,h.cell,sizeof(h.cell));
    out->mat=mat;
    out->fall=(Fall){top-y,place?0:y-bottom,0};
    for (int i=0;i<top-y;i++)
        if (col[y+1+i]==GRAVEL) out->fall.gravel|=1u<<i;
    memcpy(stage->block,src->block,sizeof(stage->block));
    if (top>y) {
        uint8_t *dst=stage->block[z][x];
        memcpy(dst+bottom,col+y+1,top-y);
        memset(dst+bottom+top-y,AIR,y-bottom+1);
        return !blocked(stage,p->pos) && mesh_slide(stage,src,
            (SandSlide){x,bottom,z,top-y,y-bottom+1,0});
    }
    stage->block[z][x][bottom]=mat;
    if (gravity_block(mat) && bottom<y)
        return !blocked(stage,p->pos) && mesh_slide(stage,src,
            (SandSlide){x,bottom,z,1,y-bottom,0});
    return !blocked(stage,p->pos) && mesh_update(stage,src,h.cell);
}
