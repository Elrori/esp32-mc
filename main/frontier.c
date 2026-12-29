#ifndef ESP_PLATFORM
#define _POSIX_C_SOURCE 200809L
#endif
#include "frontier.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// Records are little endian, independent of structure padding and host ABI.
// Replay only the longest valid prefix. A partial tail is overwritten on retry.
enum { RECORD=24 };
static void put(uint8_t *b,uint32_t n)
{
    for (int i=0;i<4;i++) b[i]=(uint8_t)(n>>(8*i));
}

static uint32_t get(const uint8_t *b)
{
    uint32_t n=0;
    for (int i=3;i>=0;i--) n=(n<<8)|b[i];
    return n;
}

static uint32_t crc(const uint8_t *b)
{
    uint32_t c=~0u;
    for (int i=0;i<20;i++) {
        c^=b[i];
        for (int j=0;j<8;j++) c=(c>>1)^((c&1)?0xedb88320u:0u);
    }
    return ~c;
}

static bool valid(Change c)
{
    return c.x>=-LIMIT && c.x<=LIMIT && c.z>=-LIMIT && c.z<=LIMIT &&
           c.y>0 && c.y<SY && c.mat<MAT_COUNT;
}

bool frontier_open(Frontier *f,uint32_t seed,const char *directory)
{
    f->seed=seed;
    f->count=0;
    f->failed=false;
    f->path[0]=0;
    if (!directory) return true;
    f->failed=true;
    int len=snprintf(f->path,sizeof(f->path),"%s/%08x.MC1",directory,(unsigned)seed);
    if (len<0 || (unsigned)len>=sizeof(f->path)) return false;
    FILE *fp=fopen(f->path,"rb");
    if (!fp) {
        if (errno!=ENOENT) return false;
        f->failed=false;
        return true;
    }
    uint8_t b[RECORD];
    while (fread(b,1,RECORD,fp)==RECORD) {
        Change c={(int32_t)get(b+8),(int32_t)get(b+12),b[16],b[17]};
        if (get(b)!=seed || get(b+4)!=f->count || b[18]!='M' || b[19]!=1 ||
            crc(b)!=get(b+20) || !valid(c) || f->count>=MAX_CHANGES) {
            fclose(fp);
            return false; // Preserve corrupt or unsupported files for recovery.
        }
        f->log[f->count++]=c;
    }
    bool clean=!ferror(fp);
    f->failed=fclose(fp)!=0 || !clean;
    return !f->failed;
}

bool frontier_append(Frontier *f,Change c)
{
    if (f->failed || !valid(c) || f->count>=MAX_CHANGES) return false;
    if (*f->path) {
#ifdef ESP_PLATFORM
        extern void save_bus(bool enter);
        save_bus(true);
#endif
        uint8_t b[RECORD];
        put(b,f->seed); put(b+4,f->count); put(b+8,c.x); put(b+12,c.z);
        b[16]=c.y; b[17]=c.mat; b[18]='M'; b[19]=1;
        put(b+20,crc(b));
        FILE *fp=fopen(f->path,"r+b");
        if (!fp && !f->count && errno==ENOENT) fp=fopen(f->path,"wb");
        bool ok=fp && !fseek(fp,f->count*RECORD,SEEK_SET) &&
                fwrite(b,1,RECORD,fp)==RECORD && !fflush(fp) && !fsync(fileno(fp));
        if (fp && fclose(fp)) ok=false;
#ifdef ESP_PLATFORM
        save_bus(false);
#endif
        if (!ok) { f->failed=true; return false; }
    }
    f->log[f->count++]=c;
    return true;
}

static uint32_t hash(int x,int z,uint32_t seed)
{
    uint32_t n=(uint32_t)x*0x7feb352du+(uint32_t)z*0x846ca68bu+seed;
    n=(n^(n>>16))*0x45d9f3bu;
    return n^(n>>16);
}

// Integer interpolation on world coordinates, including negative tiles.
static int noise(int x,int z,int scale,uint32_t seed)
{
    int u=(unsigned)x&(scale-1),v=(unsigned)z&(scale-1);
    int a=(x-u)/scale,b=(z-v)/scale;
    int h=0;
    for (int i=0;i<2;i++) for (int j=0;j<2;j++)
        h+=(int)(hash(a+i,b+j,seed)%13)*(i?u:scale-u)*(j?v:scale-v);
    return h/(scale*scale);
}

static int ground(int x,int z,uint32_t seed)
{
    return 5+noise(x,z,16,seed)+noise(x,z,8,seed+17)/3;
}

bool frontier_load(const Frontier *f,World *dst,int ox,int oz)
{
    if (ox < -LIMIT || oz < -LIMIT || ox>LIMIT-SX || oz>LIMIT-SZ) return false;
    memset(dst->block,0,sizeof(dst->block));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        int h=ground(ox+x,oz+z,f->seed);
        uint8_t *col=dst->block[z][x];
        memset(col,ROCK,h-2);
        col[h-2]=EARTH;
        col[h-1]=h<10?SAND:h>17?SNOW:GRASS;
    }
    // Evaluate a canopy halo so that trunks outside the cache still cast leaves.
    for (int z=-2;z<SZ+2;z++) for (int x=-2;x<SX+2;x++) {
        int a=x+ox,b=z+oz;
        if (a%7 || b%7 || hash(a,b,f->seed)%3==0) continue;
        int h=ground(a,b,f->seed);
        if (h<10 || h>17) continue;
        if ((unsigned)x<SX && (unsigned)z<SZ)
            memset(dst->block[z][x]+h,LOG,4);
        for (int i=-2;i<=2;i++) for (int j=-2;j<=2;j++) {
            if ((unsigned)(x+i)>=SX || (unsigned)(z+j)>=SZ || i*i+j*j>5) continue;
            for (int dy=4;dy<=6;dy++) {
                uint8_t *m=&dst->block[z+j][x+i][h+dy];
                if (!*m && (dy!=6 || i*i+j*j<=2)) *m=PINE;
            }
        }
    }
    for (unsigned i=0;i<f->count;i++) {
        Change c=f->log[i];
        if ((unsigned)(c.x-ox)<SX && (unsigned)(c.z-oz)<SZ)
            dst->block[c.z-oz][c.x-ox][c.y]=c.mat;
    }
    return mesh_build(dst);
}

bool frontier_edit(Frontier *f,const World *src,World *dst,int x,int z,
                   const Player *p,bool place,uint8_t mat)
{
    Hit h;
    if (!pick(src,eyes(p),5.f,&h) || !edit(src,dst,p,place,mat)) return false;
    if (place) for (int i=0;i<3;i++) h.cell[i]+=h.normal[i];
    return frontier_append(f,(Change){x+h.cell[0],z+h.cell[2],h.cell[1],place?mat:AIR});
}

int frontier_shift(float pos)
{
    return pos<20?-SECTION:pos>=44?SECTION:0;
}
