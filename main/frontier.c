#ifndef ESP_PLATFORM
#define _POSIX_C_SOURCE 200809L
#endif
#include "survival.h"
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

_Static_assert(WORLD_HEIGHT==384 && SECTION==16 && MAT_COUNT<=128,"MC2 layout");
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

static uint32_t crc(const uint8_t *b,int bytes)
{
    uint32_t c=~0u;
    for (int i=0;i<bytes;i++) {
        c^=b[i];
        for (int j=0;j<8;j++) c=(c>>1)^((c&1)?0xedb88320u:0u);
    }
    return ~c;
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

static int floor16(int n) { return n-(int)((unsigned)n&15); }
static unsigned bucket(int x,int y,int z)
{
    return hash(floor16(x)/16,floor16(z)/16,(unsigned)floor16(y))%BUCKETS;
}

// Journal-only water codes. Never use these as block or texture indices.
enum { WATER_BASE=31, LAVA_BASE=39, FALLING=8, NO_FLOW=9 };
static int flow_level(int m)
{
    if (m>WATER_BASE && m<=WATER_BASE+FALLING) return m-WATER_BASE;
    if ((m>LAVA_BASE && m<=LAVA_BASE+3) || m==LAVA_BASE+FALLING) return m-LAVA_BASE;
    return 0;
}
static int material(int m)
{
    if (!flow_level(m)) return m;
    return m>LAVA_BASE?LAVA:WATER;
}

static bool valid(Change c)
{
    return c.x>=-LIMIT && c.x<LIMIT && c.z>=-LIMIT && c.z<LIMIT &&
           c.y>MIN_Y && c.y<=MAX_Y && valid_block(material(c.mat));
}

// Newest first. A zero link terminates a chain.
static void index_change(Frontier *f,Change c)
{
    unsigned k=bucket(c.x,c.y,c.z),i=f->count++;
    f->log[i]=c;
    f->next[i]=f->heads[k];
    f->heads[k]=i+1;
}

// The disk transaction contains the original removal and a contiguous
// falling run. Expand only after the complete record and capacity are valid.
static bool fits(const Frontier *f,Change c,Fall fall)
{
    unsigned span=1u+fall.count+fall.gap;
    return valid(c) && span<=SY && !(fall.gravel>>fall.count) && (!fall.gap || fall.count) &&
           (!fall.count || c.mat==AIR) && c.y-fall.gap>MIN_Y &&
           c.y+fall.count<=MAX_Y && f->count-f->legacy+span<=MAX_CHANGES;
}

static void publish(Frontier *f,Change c,Fall fall)
{
    if (!fall.count) { index_change(f,c); return; }
    c.y-=fall.gap;
    for (int i=0;i<=fall.count+fall.gap;i++,c.y++) {
        c.mat=i<fall.count?((fall.gravel>>i)&1?GRAVEL:SAND):AIR;
        index_change(f,c);
    }
}

static bool replay(Frontier *f,bool legacy)
{
    FILE *fp=fopen(f->path,"rb");
    if (!fp) return errno==ENOENT;
    if (legacy) f->classic=true;
    uint8_t b[RECORD];
    unsigned seq=0;
    bool ok=true;
    while (fread(b,1,RECORD,fp)==RECORD) {
        int x=(int32_t)get(b+8),z=(int32_t)get(b+12);
        Change c={0};
        Fall fall={0};
        bool mixed=false;
        if (legacy) {
            c=(Change){x,z,b[16],b[17]};
            ok=b[18]=='M' && b[19]==1 && c.y>0 && c.y<32 && c.mat<COPPER;
        } else {
            // Aligned X/Z origin and packed offsets: x4 z4 y9 material4 or material7.
            unsigned v=get(b+16);
            bool wide=(v>>24)==0xa5;
            mixed=(v>>27)==0x1d;
            bool column=mixed || (v>>27)==0x1c;
            if (column) fall=(Fall){(v>>17)&31,(v>>22)&31,mixed?get(b):0};
            ok=((column && fall.count) || wide || (v>>21)==0x4d2) && x==floor16(x) && z==floor16(z);
            if (wide && ((v>>17)&127)<16) ok=false;
            c=(Change){x+(int)(v&15),z+(int)((v>>4)&15),
                       MIN_Y+(int)((v>>8)&511),column?AIR:(v>>17)&(wide?127:15)};
        }
        if (!ok || (mixed?!fall.gravel:get(b)!=f->seed) || get(b+4)!=seq ||
            (crc(b,20)^(mixed?f->seed:0))!=get(b+20) ||
            !fits(f,c,fall) || seq>=MAX_CHANGES) { ok=false; break; }
        publish(f,c,fall);
        if (!legacy) f->records++;
        seq++;
    }
    ok=ok && !ferror(fp);
    return fclose(fp)==0 && ok;
}

bool frontier_open(Frontier *f,uint32_t seed,const char *directory)
{
    memset(f,0,sizeof(*f));
    f->seed=seed;
    if (!directory) return true;
    f->failed=true;
    int len=snprintf(f->path,sizeof(f->path),"%s/%08x.MC1",directory,(unsigned)seed);
    if (len<=0 || (unsigned)len>=sizeof(f->path) || !replay(f,true)) return false;
    f->legacy=f->count;
    f->path[len-1]='2';
    if (!replay(f,false)) return false;
    f->failed=false;
    return true;
}

static bool write_batch(Frontier *f,unsigned seq,const uint8_t *b,size_t size,unsigned n)
{
#ifdef ESP_PLATFORM
    extern void save_bus(bool enter);
    save_bus(true);
#endif
    FILE *fp=fopen(f->path,"r+b");
    if (!fp && !seq && errno==ENOENT) fp=fopen(f->path,"wb");
    bool ok=fp && !fseek(fp,seq*size,SEEK_SET) &&
        fwrite(b,size,n,fp)==n && !fflush(fp) && !fsync(fileno(fp));
    if (fp && fclose(fp)) ok=false;
#ifdef ESP_PLATFORM
    save_bus(false);
#endif
    return ok;
}

static void mc_record(uint8_t *b,const Frontier *f,unsigned seq,Change c,Fall fall)
{
    // Mixed columns store the material mask in the seed word. Bind the
    // record to its seed through the checksum without growing the journal.
    put(b,fall.gravel?fall.gravel:f->seed); put(b+4,seq);
    put(b+8,floor16(c.x)); put(b+12,floor16(c.z));
    // Preserve the old record byte-for-byte until a high ID is used.
    unsigned tag=c.mat<16?(0x4d2u<<21):(0xa5u<<24);
    if (fall.count) tag=((fall.gravel?0x1du:0x1cu)<<27)|((unsigned)fall.count<<17)|((unsigned)fall.gap<<22);
    put(b+16,tag|((unsigned)c.mat<<17)|((unsigned)(c.y-MIN_Y)<<8)|
             (((unsigned)c.z&15)<<4)|((unsigned)c.x&15));
    put(b+20,crc(b,20)^(fall.gravel?f->seed:0));
}

static bool append_edit(Frontier *f,Change c,Fall fall)
{
    unsigned seq=f->records;
    if (f->failed || !fits(f,c,fall) || seq>=MAX_CHANGES) return false;
    if (*f->path) {
        uint8_t b[RECORD];
        mc_record(b,f,seq,c,fall);
        bool ok=write_batch(f,seq,b,RECORD,1);
        if (!ok) { f->failed=true; return false; }
    }
    publish(f,c,fall);
    f->records++;
    return true;
}

bool frontier_append(Frontier *f,Change c)
{
    return append_edit(f,c,(Fall){0});
}

static int ground(const Frontier *f,int x,int z)
{
    int h=5+noise(x,z,16,f->seed)+noise(x,z,8,f->seed+17)/3;
    if (f->classic) return h;
    int radius=abs(x)>abs(z)?abs(x):abs(z);
    // Interpolate before squaring; a quantized ridge would form vertical cliffs.
    int u=(unsigned)x&127,v=(unsigned)z&127;
    int a=(x-u)/128,b=(z-v)/128,ridge=0;
    for (int i=0;i<2;i++) for (int j=0;j<2;j++)
        ridge+=((int)(hash(a+i,b+j,f->seed+59)%13)-6)*(i?u:128-u)*(j?v:128-v);
    ridge/=256;
    if (radius>48 && ridge>0) {
        int ramp=radius-48;
        if (ramp>192) ramp=192;
        h+=ridge*ridge*ramp/(32*64*64);
    }
    return h;
}

static int cell(int x,int y,int z) { return (z*16+x)*16+y; }

// Generate one tile in absolute space. Negative levels contain branching
// galleries connected by shafts. The lowest level is always solid.
static void generate(Frontier *f,int ox,int oy,int oz)
{
    uint8_t *data=f->scratch;
    memset(data,AIR,4096);
    if (oy>=240) return;
    for (int z=0;z<16;z++) for (int x=0;x<16;x++) {
        int a=ox+x,b=oz+z,h=ground(f,a,b);
        // Fill only natural lowlands, using absolute levels on both sides
        // of section seams. Keep the classic terrain generator unchanged.
        if (!f->classic && !oy)
            for (int y=h;y<7;y++) data[cell(x,y,z)]=WATER;
        if (h<=oy) continue;
        int band=oy<0?noise(a,b,8,f->seed+99):0;
        int gallery=oy<0?noise(a,b,16,f->seed+111):0;
        for (int y=0;y<16 && oy+y<h;y++) {
            int level=oy+y;
            int m=level==h-1?(h<10?SAND:h>17?SNOW:GRASS):level==h-2?EARTH:ROCK;
            if (!f->classic && level==h-3 && h<11 &&
                noise(a,b,4,f->seed+470)>=7) m=GRAVEL;
            if (level<0 && level>MIN_Y) {
                if ((gallery>=4 && gallery<=7 && y>=band && y<band+4) ||
                    (band==6 && gallery==6)) {
                    if (!f->classic && level<=-60) data[cell(x,y,z)]=LAVA;
                    continue;
                }
                if (hash(a,b,f->seed+(unsigned)level*137u)%128u<(level<-32?3u:1u)) m=COPPER;
            }
            data[cell(x,y,z)]=m;
        }
    }
    if (oy<0 || oy>16) return;
    for (int z=-2;z<18;z++) for (int x=-2;x<18;x++) {
        int a=ox+x,b=oz+z;
        if (a%7 || b%7 || hash(a,b,f->seed)%3==0) continue;
        int h=ground(f,a,b);
        if (h<10 || h>17) continue;
        for (int y=h;y<=h+6;y++) {
            if ((unsigned)(y-oy)>=16) continue;
            if (y<h+4) {
                if ((unsigned)x<16 && (unsigned)z<16) data[cell(x,y-oy,z)]=LOG;
                continue;
            }
            for (int i=-2;i<=2;i++) for (int j=-2;j<=2;j++) {
                if ((unsigned)(x+i)>=16 || (unsigned)(z+j)>=16 ||
                    i*i+j*j>(y==h+6?2:5)) continue;
                uint8_t *m=&data[cell(x+i,y-oy,z+j)];
                if (!*m) *m=PINE;
            }
        }
    }
}

// Cache immutable terrain only. Replay journal overlays after decoding so
// edits never need to invalidate a cached copy of a section.
static SectionEntry *oldest(Frontier *f)
{
    SectionEntry *p=f->cache;
    for (int i=1;i<CACHE_SLOTS;i++)
        if (f->cache[i].stamp<p->stamp) p=&f->cache[i];
    return p;
}

static void release(Frontier *f,SectionEntry *e)
{
    for (int i=0;i<e->bits;i++) {
        f->allocated[e->pages[i]]=0;
        f->used--;
    }
    e->bits=0;
    e->stamp=0;
}

static SectionEntry *fetch(Frontier *f,int x,int y,int z)
{
    for (int i=0;i<CACHE_SLOTS;i++) {
        SectionEntry *e=&f->cache[i];
        if (e->stamp && e->x==x && e->y==y && e->z==z) {
            e->stamp=++f->clock;
            f->hits++;
            return e;
        }
    }
    f->misses++;
    generate(f,x,y,z);
    SectionEntry *e=oldest(f);
    release(f,e);
    e->x=x; e->y=y; e->z=z;
    uint8_t map[MAT_COUNT]={0};
    unsigned n=0;
    for (int i=0;i<4096;i++) {
        unsigned m=f->scratch[i];
        if (!map[m]) {
            if (n==16) { n++; break; }
            e->palette[n]=m; map[m]=++n;
        }
    }
    const unsigned bits=n==1?0:n<=2?1:n<=4?2:n<=16?4:8;
    // A new entry isn't published until all pages are owned.
    while (f->used+bits>PAGES) {
        SectionEntry *p=NULL;
        for (int i=0;i<CACHE_SLOTS;i++) {
            SectionEntry *q=&f->cache[i];
            if (q->bits && (!p || q->stamp<p->stamp)) p=q;
        }
        release(f,p);
    }
    e->bits=bits;
    for (unsigned i=0,j=0;i<bits;i++) {
        while (f->allocated[j]) j++;
        e->pages[i]=j;
        f->allocated[j]=1;
        f->used++;
        memset(f->page[j],0,PAGE_SIZE);
    }
    if (bits==8) {
        for (int i=0;i<8;i++) memcpy(f->page[e->pages[i]],f->scratch+i*PAGE_SIZE,PAGE_SIZE);
    } else if (bits) for (int i=0;i<4096;i++) {
        unsigned k=i*bits;
        f->page[e->pages[k>>12]][(k>>3)&511]|=(map[f->scratch[i]]-1)<<(k&7);
    }
    e->stamp=++f->clock;
    return e;
}

static void expand(Frontier *f,World *w,int x,int y,int z,int ox,int oy,int oz)
{
    SectionEntry *e=fetch(f,x+ox,y+oy,z+oz);
    unsigned bits=e->bits,mask=(1u<<bits)-1;
    for (int j=0;j<16;j++) for (int i=0;i<16;i++) {
        uint8_t *col=w->block[z+j][x+i]+y;
        if (!bits) memset(col,e->palette[0],16);
        else if (bits==8) {
            unsigned pos=cell(i,0,j);
            memcpy(col,f->page[e->pages[pos/PAGE_SIZE]]+pos%PAGE_SIZE,16);
        } else for (int k=0;k<16;k++) {
            unsigned p=cell(i,k,j)*bits;
            unsigned b=f->page[e->pages[p>>12]][(p>>3)&511];
            col[k]=e->palette[(b>>(p&7))&mask];
        }
    }
    unsigned link=f->heads[bucket(x+ox,y+oy,z+oz)];
    if (!link) return;
    uint8_t seen[512]={0};
    for (;link;link=f->next[link-1]) {
        Change c=f->log[link-1];
        int a=c.x-(x+ox),b=c.y-(y+oy),d=c.z-(z+oz);
        if ((unsigned)a>=16 || (unsigned)b>=16 || (unsigned)d>=16) continue;
        unsigned pos=cell(a,b,d);
        if (seen[pos>>3]&(1u<<(pos&7))) continue;
        seen[pos>>3]|=1u<<(pos&7);
        w->block[z+d][x+a][y+b]=material(c.mat);
    }
}

// Determine whether each column is covered outside the active vertical window.
// Natural foliage transmits skylight. Logs and edited roofs block it.
static void overhead(Frontier *f,World *w,int ox,int top,int oz)
{
    memset(w->above,0,sizeof(w->above));
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) {
        int a=ox+x,b=oz+z;
        int h=ground(f,a,b);
        if (h>=10 && h<=17 && !(a%7) && !(b%7) && hash(a,b,f->seed)%3) h+=4;
        w->above[z][x]=h>top;
    }
    // Re-evaluate edited columns once, newest write wins at each height.
    for (unsigned i=0;i<f->count;i++) {
        Change c=f->log[i];
        int x=c.x-ox,z=c.z-oz;
        if ((unsigned)x>=SX || (unsigned)z>=SZ || c.y<top || w->above[z][x]>=2) continue;
        uint32_t edited[WORLD_HEIGHT/32]={0};
        bool covered=false;
        for (int base=top;base<=MAX_Y && !covered;base+=16) {
            unsigned link=f->heads[bucket(c.x,base,c.z)];
            for (;link;link=f->next[link-1]) {
                Change v=f->log[link-1];
                if (v.x!=c.x || v.z!=c.z || v.y<base || v.y>=base+16) continue;
                unsigned y=v.y-MIN_Y,bit=1u<<(y&31);
                if (edited[y/32]&bit) continue;
                edited[y/32]|=bit;
                if (!open_light(material(v.mat))) { covered=true; break; }
            }
        }
        int h=ground(f,c.x,c.z);
        if (h>=10 && h<=17 && !(c.x%7) && !(c.z%7) && hash(c.x,c.z,f->seed)%3) h+=4;
        for (int y=h-1;!covered && y>=top;y--) {
            int k=y-MIN_Y;
            if (edited[k/32]&(1u<<(k&31))) continue;
            if (y<0) {
                int band=noise(c.x,c.z,8,f->seed+99),g=noise(c.x,c.z,16,f->seed+111);
                if ((g>=4 && g<=7 && (y&15)>=band && (y&15)<band+4) || (band==6 && g==6)) continue;
            }
            covered=true;
        }
        w->above[z][x]=2+covered;
    }
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) w->above[z][x]&=1;
}

bool frontier_window(Frontier *f,World *dst,int x,int y,int z)
{
    if (x < -LIMIT || z < -LIMIT || x>LIMIT-SX || z>LIMIT-SZ ||
        y<MIN_Y || y>MAX_Y+1-SY || x%16 || y%16 || z%16) return false;
    for (int k=0;k<SZ;k+=16) for (int i=0;i<SX;i+=16) for (int j=0;j<SY;j+=16)
        expand(f,dst,i,j,k,x,y,z);
    overhead(f,dst,x,y+SY,z);
    if (!mesh_window(dst)) return false;
    f->base_y=y;
    flow_scan(f,dst,x,z);
    return true;
}

// A dense build can exceed the fixed mesh budget. Try nearby surface
// windows without changing any blocks or discarding the player's journal.
bool frontier_start(Frontier *f,World *dst,Player *p,int *ox,int *oz)
{
    static const int8_t offsets[][2]={{0,0},{32,0},{-32,0},{0,32},{0,-32},
                                     {64,0},{-64,0},{0,64},{0,-64}};
    for (unsigned i=0;i<sizeof(offsets)/sizeof(*offsets);i++) {
        int x=-32+offsets[i][0],z=-32+offsets[i][1];
        if (!frontier_load(f,dst,x,z) || !spawn_player(dst,p)) continue;
        *ox=x; *oz=z;
        return true;
    }
    return false;
}

bool frontier_load(Frontier *f,World *dst,int x,int z)
{
    return frontier_window(f,dst,x,0,z);
}

static void wake_column(Frontier *f,const World *w,int x,int z);

bool frontier_edit(Frontier *f,const World *src,World *dst,int x,int z,
                   const Player *p,bool place,uint8_t mat)
{
    EditResult edit;
    if (!stage_edit(src,dst,p,place,mat,f->base_y==MIN_Y,f->base_y+SY>MAX_Y,&edit)) return false;
    Change c={x+edit.cell[0],z+edit.cell[2],f->base_y+edit.cell[1],edit.mat};
    if (!append_edit(f,c,edit.fall)) return false;
    wake_column(f,dst,edit.cell[0],edit.cell[2]);
    return true;
}

int frontier_shift(float pos)
{
    return pos<20?-SECTION:pos>=44?SECTION:0;
}

int frontier_vertical(int base,float feet)
{
    if (feet<7 && base>MIN_Y) return -SECTION;
    if (feet>=24 && base<MAX_Y+1-SY) return SECTION;
    return 0;
}

// A survival transaction always includes the post-action pack. No MC2 side write.
enum { SV_SIZE=64, SV_END=60, SV_LIMIT=65536 };
_Static_assert(TORCH_ITEM==19 && GRAVEL==20 && SPONGE==21 && COBBLE==22 && OBSIDIAN==23 && WET_SPONGE==24 && ITEM_COUNT==25,"SV4 v7 inventory layout");

bool survival_open(Frontier *f,Survival *s,uint32_t seed,const char *directory)
{
    frontier_open(f,seed,NULL);
    *s=(Survival){.life={.hp=MAX_HP}};
    pack_start(&s->pack);
    if (!directory) return true;
    f->failed=true;
    int n=snprintf(f->path,sizeof(f->path),"%s/%08x.SV4",directory,(unsigned)seed);
    if (n<=0 || (unsigned)n>=sizeof(f->path)) return false;
    FILE *fp=fopen(f->path,"rb");
    if (!fp) {
        f->failed=errno!=ENOENT;
        return !f->failed;
    }
    uint8_t b[SV_SIZE];
    bool ok=true;
    while (fread(b,1,sizeof(b),fp)==sizeof(b)) {
        Pack p={.food=b[43],.effort=b[44],.product=b[45],.ticks=b[46]};
        memcpy(p.qty,b+24,19);
        if (b[3]==7) {
            p.qty[WET_SPONGE]=b[24+PINE];
            p.qty[PINE]=0;
        }
        if (b[3]>=6) {
            p.qty[COBBLE]=b[24]; p.qty[OBSIDIAN]=b[25];
            p.qty[AIR]=p.qty[GRASS]=0;
        }
        if (b[3]>=3) p.qty[TORCH_ITEM]=b[53];
        if (b[3]>=5) {
            p.qty[GRAVEL]=b[50]; p.qty[SPONGE]=b[55];
            if (b[23]>63 || (b[23] && !(b[23]&1)) || (!b[23] && get(b+56))) { ok=false; break; }
        }
        if (memcmp(b,"SV4",3) || (b[3]<1 || b[3]>7) || get(b+4)!=seed || get(b+8)!=s->seq ||
            s->seq>=SV_LIMIT || crc(b,SV_END)!=get(b+SV_END) || !pack_valid(&p) ||
            (b[3]<5 && b[23]>1)) { ok=false; break; }
        int slot=b[51],id=b[52];
        unsigned amount=b[3]>=3?b[54]:1;
        if (b[3]>=2) {
            unsigned clock=b[48]+256*b[49];
            if (!b[47] || b[47]>MAX_HP || clock>=DAY_TICKS || slot>MAX_DROPS ||
                (slot && (id>=ITEM_COUNT || (id && (!amount || amount>2 || (amount==2 && id!=BRICK) || !items[id].limit || !b[23] || b[22] ||
                s->drops[slot-1].mat)) || (!id && (!s->drops[slot-1].mat || b[23]))))) {
                ok=false; break;
            }
            s->life=(Vitals){clock,b[47]};
        } else slot=0;
        if (b[23]) {
            Change c={(int32_t)get(b+12),(int32_t)get(b+16),
                      MIN_Y+b[20]+256*b[21],b[22]};
            Fall fall=b[3]==4?(Fall){b[55],b[56],0}:(Fall){0};
            if (b[3]>=5) {
                uint32_t mask=get(b+56);
                fall.gap=b[23]>>1;
                if (mask) {
                    fall.count=31-__builtin_clz(mask);
                    if (!fall.count) { ok=false; break; }
                    fall.gravel=mask^(1u<<fall.count);
                }
            }
            if (!fits(f,c,fall)) { ok=false; break; }
            publish(f,c,fall);
            if (c.mat==FURNACE) s->kiln=c;
            if (!c.mat && s->kiln.x==c.x && s->kiln.y==c.y && s->kiln.z==c.z) s->kiln.mat=0;
            if (slot) { c.mat=id; s->drops[slot-1]=c; s->amounts[slot-1]=amount; }
        } else if (slot) s->drops[slot-1].mat=0;
        s->pack=p;
        s->seq++;
    }
    if (ferror(fp) || !feof(fp)) ok=false;
    if (fclose(fp)) ok=false;
    f->failed=!ok;
    return ok;
}

static void sv_record(uint8_t *b,const Frontier *f,const Survival *s,unsigned seq,
                      Pack p,const Change *c,int slot,int drop,int amount,Fall fall)
{
    memset(b,0,SV_SIZE);
    memcpy(b,"SV4\3",4);
    b[3]=7;
    b[50]=p.qty[GRAVEL]; b[55]=p.qty[SPONGE];
    // Highest set bit marks the run length. Lower bits preserve gravel order.
    if (fall.count) put(b+56,(1u<<fall.count)|fall.gravel);
    b[47]=s->life.hp;
    b[48]=s->life.clock;
    b[49]=s->life.clock>>8;
    b[51]=slot+1;
    b[52]=drop;
    put(b+4,f->seed);
    put(b+8,seq);
    if (c) {
        put(b+12,c->x);
        put(b+16,c->z);
        put(b+20,(unsigned)(c->y-MIN_Y));
        b[22]=c->mat;
        b[23]=1|(fall.gap<<1);
    }
    memcpy(b+24,p.qty,19);
    // AIR and GRASS have no inventory slots. Reuse their bytes in v6.
    b[24]=p.qty[COBBLE]; b[25]=p.qty[OBSIDIAN];
    b[24+PINE]=p.qty[WET_SPONGE]; // Foliage drops berries, never PINE.
    b[43]=p.food; b[44]=p.effort; b[45]=p.product; b[46]=p.ticks;
    b[53]=p.qty[TORCH_ITEM]; b[54]=amount;
    put(b+SV_END,crc(b,SV_END));
}

static int commit_pack(Frontier *f,Survival *s,Pack p,const Change *c,int slot,int drop,int amount,Fall fall)
{
    if (f->failed || s->seq>=SV_LIMIT || !pack_valid(&p) ||
        (c && !fits(f,*c,fall))) return STORAGE;
    if (*f->path) {
        uint8_t b[SV_SIZE];
        sv_record(b,f,s,s->seq,p,c,slot,drop,amount,fall);
        if (!write_batch(f,s->seq,b,sizeof(b),1)) {
            f->failed=true;
            return STORAGE;
        }
    }
    if (c) {
        publish(f,*c,fall);
        if (c->mat==FURNACE) s->kiln=*c;
        if (!c->mat && s->kiln.x==c->x && s->kiln.y==c->y && s->kiln.z==c->z) s->kiln.mat=0;
    }
    if (slot>=0) {
        if (c) s->drops[slot]=*c;
        s->drops[slot].mat=drop;
        s->amounts[slot]=amount;
    }
    s->seq++;
    s->pack=p;
    return OKAY;
}

int survival_action(Frontier *f,Survival *s,Menu m)
{
    Pack next=s->pack;
    if (m.tab==PICKUP) {
        if ((unsigned)m.row>=MAX_DROPS || !s->drops[m.row].mat) return UNUSABLE;
        int id=s->drops[m.row].mat;
        if (next.qty[id]+s->amounts[m.row]>items[id].limit) return FULL;
        next.qty[id]+=s->amounts[m.row];
        return commit_pack(f,s,next,NULL,m.row,0,0,(Fall){0});
    }
    if (m.tab==CHECKPOINT) return commit_pack(f,s,next,NULL,-1,0,0,(Fall){0});
    int rc=pack_action(&next,m);
    if (rc) return rc;
    unsigned before=s->life.hp;
    if (m.tab==BAG) {
        int hp=before+(menu_item(m)==MEAL?6:2);
        s->life.hp=hp>MAX_HP?MAX_HP:hp;
    }
    rc=commit_pack(f,s,next,NULL,-1,0,0,(Fall){0});
    if (rc) s->life.hp=before;
    return rc;
}

int survival_edit(Frontier *f,Survival *s,const World *src,World *dst,
                  int ox,int oz,const Player *p,bool place,unsigned mat)
{
    Hit h;
    if (!pick(src,eyes(p),5,&h)) return RANGE_ERR;
    Pack next=s->pack;
    int slot=-1,drop=0,amount=0;
    if (place && mat==KILN) {
        if (!next.qty[KILN]) return NEED;
        if (s->kiln.mat) return OCCUPIED;
        mat=FURNACE;
    } else if (!place && h.material==FURNACE) {
        if (next.product) return WAIT;
    } else {
        int rc=pack_edit(&next,place?mat:h.material,place);
        if (rc) return rc;
    }
    EditResult edit;
    if (!stage_edit(src,dst,p,place,mat,f->base_y==MIN_Y,f->base_y+SY>MAX_Y,&edit))
        return OCCUPIED;
    Change c={ox+edit.cell[0],oz+edit.cell[2],f->base_y+edit.cell[1],edit.mat};
    if (!place && h.material!=FURNACE && !nearby(&(Change){c.x,c.z,c.y,1},p,ox,f->base_y,oz,2.25f)) {
        for (int i=1;i<ITEM_COUNT;i++) if (next.qty[i]>s->pack.qty[i]) drop=i;
        if (!drop) return UNUSABLE;
        for (int i=0;i<MAX_DROPS;i++) if (!s->drops[i].mat) { slot=i; break; }
        if (slot<0) return FULL;
        amount=next.qty[drop]-s->pack.qty[drop];
        next.qty[drop]-=amount;
    }
    int rc=commit_pack(f,s,next,&c,slot,drop,amount,edit.fall);
    if (rc==OKAY) {
        wake_column(f,dst,edit.cell[0],edit.cell[2]);
    }
    return rc;
}

// A separate, optional per-card layout. Never parse it as a world journal.
bool build_load(BuildBar *bar,const char *path)
{
    FILE *fp=fopen(path,"rb");
    if (!fp) return errno==ENOENT;
    uint8_t b[16];
    bool ok=fread(b,1,16,fp)==16 && fgetc(fp)==EOF && !ferror(fp);
    if (fclose(fp) || !ok || memcmp(b,"BAR1",4) || crc(b,12)!=get(b+12) ||
        b[11]>=BAR_SIZE) return false;
    BuildBar next={0};
    for (int i=0;i<BAR_SIZE;i++) {
        next.slot=i;
        if (!build_assign(&next,b[4+i])) return false;
    }
    next.slot=b[11];
    *bar=next;
    return true;
}

bool build_save(const BuildBar *bar,const char *path)
{
    _Static_assert(BAR_SIZE==7,"BAR1 format");
    uint8_t b[16]="BAR1";
    memcpy(b+4,bar->blocks,BAR_SIZE);
    b[11]=bar->slot;
    put(b+12,crc(b,12));
    FILE *fp=fopen(path,"wb");
    if (!fp) return false;
    bool ok=fwrite(b,1,16,fp)==16 && !fflush(fp) && !fsync(fileno(fp));
    return fclose(fp)==0 && ok;
}

// Independent of the seed and the survival journal. Invalid files never
// modify the caller's settings.
bool video_load(Video *video,const char *path)
{
    FILE *fp=fopen(path,"rb");
    if (!fp) return errno==ENOENT;
    uint8_t b[12];
    bool ok=fread(b,1,sizeof(b),fp)==sizeof(b) && fgetc(fp)==EOF && !ferror(fp);
    if (fclose(fp) || !ok || memcmp(b,"VID1",4) || b[7] || get(b+8)!=crc(b,8)) return false;
    Video v={b[4],b[5],b[6]};
    if (!video_valid(v)) return false;
    *video=v;
    return true;
}

bool video_save(Video v,const char *path)
{
    if (!video_valid(v)) return false;
    uint8_t b[12]={'V','I','D','1',v.light,v.range,v.no_fog,0};
    put(b+8,crc(b,8));
    FILE *fp=fopen(path,"wb");
    if (!fp) return false;
    bool ok=fwrite(b,1,sizeof(b),fp)==sizeof(b) && !fflush(fp) && !fsync(fileno(fp));
    return fclose(fp)==0 && ok;
}

// Fluid work belongs to the terrain worker. A pending bit means "recheck
// this destination", not a promised write. Rebuild it from settled blocks
// after streaming so no local coordinates survive a change of origin.
_Static_assert(SY==32 && MAX_GROUPS<=32,"fluid masks");
static const int8_t sides[5][3]={{-1,0,0},{1,0,0},{0,0,-1},{0,0,1},{0,-1,0}};

static bool in_window(int x,int y,int z)
{
    return (unsigned)x<SX && (unsigned)y<SY && (unsigned)z<SZ;
}

// Shortest descending routes. Each BFS entry carries the union of first
// moves on shortest paths to it, so equal outlets split the stream.
static unsigned outlets(const Flow *q,const World *w,int x,int y,int z,int remaining)
{
    if (!y || !w->block[z][x][y-1]) return 15;
    enum { R=4, DIAM=2*R+1, CELLS=1+2*R*(R+1) };
    uint8_t moves[DIAM*DIAM]={0},dist[DIAM*DIAM]={0},queue[CELLS];
    int head=0,tail=1;
    queue[0]=R*DIAM+R;
    for (int depth=1;depth<=R && depth<=remaining && head<tail;depth++) {
        int end=tail;
        unsigned found=0;
        while (head<end) {
            int v=queue[head++];
            for (int k=0;k<4;k++) {
                int next=v+sides[k][0]+DIAM*sides[k][2];
                if (next==queue[0] || (dist[next] && dist[next]!=depth)) continue;
                int a=x+next%DIAM-R,b=z+next/DIAM-R;
                if (!in_window(a,y,b)) continue;
                int m=w->block[b][a][y];
                if (m && (m!=WATER || !q->level[b][a][y])) continue;
                if (!dist[next]) { dist[next]=depth; queue[tail++]=next; }
                moves[next]|=depth==1?1u<<k:moves[v];
                int below=w->block[b][a][y-1];
                if (!below || (below==WATER && q->level[b][a][y-1]==FALLING))
                    found|=moves[next];
            }
        }
        if (found) return found;
    }
    return 15;
}

// Sources never decay. A falling column starts a new horizontal run only
// where it lands. A fluid cell cannot use its own previous level as supply.
static int supply(Flow *q,const World *w,int x,int y,int z,int fluid)
{
    int best=NO_FLOW,sources=0,range=fluid==WATER?7:3;
    for (int k=0;k<4;k++) {
        int a=x+sides[k][0],b=z+sides[k][2];
        if (!in_window(a,y,b) || w->block[b][a][y]!=fluid) continue;
        int level=q->level[b][a][y];
        if (!level) sources++;
        else {
            int below=y?w->block[b][a][y-1]:AIR;
            if (!below || (liquid(below) && (below!=fluid || level==FALLING))) continue;
            if (level==FALLING) level=0;
        }
        if (level>=range || level+1>=best) continue;
        if (fluid==WATER) {
            unsigned key=1+((b*SX+a)*SY+y);
            unsigned slot=(key*2654435761u)>>24;
            unsigned entry=q->routes[slot];
            if ((entry>>4)!=key)
                entry=q->routes[slot]=(key<<4)|outlets(q,w,a,y,b,range-level);
            if (!(entry&(1u<<(k^1)))) continue;
        }
        best=level+1;
    }
    // Only horizontal springs count. Don't promote a suspended waterfall,
    // a torch, a lower slab, or a cell with an unknown floor.
    if (fluid==WATER && sources>=2 && y>0) {
        int below=w->block[z][x][y-1];
        if (below==WATER ? !q->level[z][x][y-1] :
            below!=AIR && below!=LAVA && below!=TORCH && below!=SLAB) return 0;
    }
    if (y+1<SY && w->block[z][x][y+1]==fluid) return FALLING;
    return best;
}

static void schedule(Flow *q,int t,int x,int y,int z)
{
    uint32_t *word=&q->bits[t][z*SX+x],bit=1u<<y;
    if (!(*word&bit)) { *word|=bit; q->count[t]++; }
}

// The contacted cell owns the reaction, independent of which fluid
// woke it. Only full-face contacts count, including a level-7 water edge.
static int cooling(const Flow *q,const World *w,int x,int y,int z)
{
    int m=w->block[z][x][y];
    if (m==WATER) return y+1<SY && w->block[z][x][y+1]==LAVA ? ROCK:AIR;
    if (m!=LAVA) return AIR;
    for (int k=0;k<5;k++) {
        int a=x-sides[k][0],b=y-sides[k][1],c=z-sides[k][2];
        if (in_window(a,b,c) && w->block[c][a][b]==WATER)
            return q->level[z][x][y]?COBBLE:OBSIDIAN;
    }
    return AIR;
}

static void refresh(Flow *q,const World *w,int x,int y,int z)
{
    if (!in_window(x,y,z)) return;
    int old=w->block[z][x][y];
    if (old==SPONGE) {
        for (int k=0;k<6;k++) {
            int a=x+(k==0)-(k==1),b=y+(k==2)-(k==3),c=z+(k==4)-(k==5);
            if (in_window(a,b,c) && w->block[c][a][b]==WATER) {
                schedule(q,2,x,y,z);
                break;
            }
        }
        return;
    }
    if (old && !liquid(old)) return;
    if (old && cooling(q,w,x,y,z)) {
        schedule(q,old==WATER,x,y,z);
        return;
    }
    for (int t=0;t<2;t++) {
        int fluid=t?LAVA:WATER;
        if (old && old!=fluid) continue;
        int current=old?q->level[z][x][y]:NO_FLOW;
        if (!current || (q->bits[t][z*SX+x]&(1u<<y))) continue;
        if (supply(q,w,x,y,z,fluid)!=current) schedule(q,t,x,y,z);
    }
}

static void wake(Flow *q,const World *w,int x,int y,int z)
{
    refresh(q,w,x,y,z);
    for (int k=0;k<5;k++)
        refresh(q,w,x+sides[k][0],y+sides[k][1],z+sides[k][2]);
    // A new floor may enable renewal above it or redirect a waterfall.
    if (y+1<SY) {
        refresh(q,w,x,y+1,z);
        if (liquid(w->block[z][x][y+1]))
            for (int k=0;k<4;k++) refresh(q,w,x+sides[k][0],y+1,z+sides[k][2]);
    }
}

static void wake_column(Frontier *f,const World *w,int x,int z)
{
    memset(f->flow.routes,0,sizeof(f->flow.routes));
    for (int y=0;y<SY;y++)
        if (!liquid(w->block[z][x][y])) f->flow.level[z][x][y]=0;
    for (int y=0;y<SY;y++) wake(&f->flow,w,x,y,z);
    // A newly opened or blocked exit can reroute an already settled source.
    for (int a=x-4;a<=x+4;a++) for (int b=z-4;b<=z+4;b++) {
        if (!in_window(a,0,b) || abs(x-a)+abs(z-b)>4) continue;
        for (int y=0;y<SY;y++) if (w->block[b][a][y]==WATER)
            for (int k=0;k<4;k++) refresh(&f->flow,w,a+sides[k][0],y,b+sides[k][2]);
    }
}

// A single six-connected flood per sponge, using the staged blocks as
// the visited set. The first record wets the sponge even on prefix replay.
static int absorb(Frontier *f,World *w,int x,int y,int z,Change *edits,uint32_t *mask)
{
    Flow *q=&f->flow;
    if (w->block[z][x][y]!=SPONGE) return 0;
    edits[0]=(Change){x+q->ox,z+q->oz,y+f->base_y,WET_SPONGE};
    int head=0,n=1;
    for (int d=0;d<SPONGE_DEPTH && head<n;d++) {
        int end=n;
        while (head<end) {
            Change c=edits[head++];
            for (int k=0;k<6 && n<=SPONGE_LIMIT;k++) {
                int a=c.x-q->ox+(k==0)-(k==1),b=c.y-f->base_y+(k==2)-(k==3);
                int h=c.z-q->oz+(k==4)-(k==5);
                if (!in_window(a,b,h) || b+f->base_y<=MIN_Y || w->block[h][a][b]!=WATER) continue;
                w->block[h][a][b]=AIR;
                edits[n++]=(Change){a+q->ox,h+q->oz,b+f->base_y,AIR};
                *mask|=mesh_neighbours(a,b,h);
            }
        }
    }
    if (n==1) return 0;
    w->block[z][x][y]=WET_SPONGE;
    *mask|=mesh_neighbours(x,y,z);
    return n;
}

void flow_scan(Frontier *f,World *w,int ox,int oz)
{
    Flow *q=&f->flow;
    memset(q,0,sizeof(*q));
    q->ox=ox; q->oz=oz;
    surface_copy(w,NULL);
    // Replay in chronological order. A later source, drain or solid wins.
    for (unsigned i=0;i<f->count;i++) {
        Change c=f->log[i];
        int x=c.x-ox,y=c.y-f->base_y,z=c.z-oz;
        if (in_window(x,y,z)) {
            q->level[z][x][y]=flow_level(c.mat);
            surface_set(w,x,y,z,material(c.mat)==WATER?flow_level(c.mat):0);
        }
    }
    for (int z=0;z<SZ;z++) for (int x=0;x<SX;x++) for (int y=0;y<SY;y++) {
        if (!liquid(w->block[z][x][y])) continue;
        wake(q,w,x,y,z);
    }
}

unsigned flow_pending(const Frontier *f)
{
    const Flow *q=&f->flow;
    if (q->stopped || f->failed) return 0;
    if (q->count[2]) return FLOW_DRAIN;
    return (q->count[0]?FLOW_WATER:0)|(q->count[1]?FLOW_LAVA:0);
}

// Returns number of writes, 0 for stale/blocked work, -1 for a suspended
// simulation. New targets are offered only after a successful batch.
int flow_step(Frontier *f,Survival *s,const World *src,World *dst,
              const Player *player,unsigned due)
{
    Flow *q=&f->flow;
    due&=flow_pending(f);
    if (!due || src==dst) return 0;
    unsigned reserve=(due==FLOW_DRAIN?SPONGE_LIMIT+1:FLOW_BATCH)+FLOW_RESERVE;
    if (f->count-f->legacy+reserve>MAX_CHANGES ||
        (s && (s->seq+reserve>SV_LIMIT || !pack_valid(&s->pack)))) {
        q->stopped=true;
        return -1;
    }
    Change edits[SPONGE_LIMIT+1];
    int n=0,first[3]={0};
    bool stone=false;
    uint32_t mask=0;
    memcpy(dst->block,src->block,sizeof(src->block));
    for (int t=2;t>=0;t--) {
        if (!(due&(1u<<t))) continue;
        int fluid=t?LAVA:WATER;
        int budget=t==2?1:due==(FLOW_WATER|FLOW_LAVA)?FLOW_BATCH/2:FLOW_BATCH;
        // Visit each column at most once. The cursor rotates even when a
        // source is obstructed by the player or a previous batch.
        for (int j=0;j<SX*SZ && q->count[t] && budget;j++) {
            unsigned i=q->cursor[t];
            q->cursor[t]=(i+1)%(SX*SZ);
            int x=i%SX,z=i/SX;
            uint32_t bits=q->bits[t][i];
            while (bits && budget) {
                int y=__builtin_ctz(bits);
                uint32_t bit=1u<<y;
                bits&=~bit;
                budget--;
                int old=dst->block[z][x][y];
                int product=t!=2 && liquid(old)?cooling(q,src,x,y,z):AIR;
                if (product && old!=fluid && player &&
                    player->pos[0]>x-.31f && player->pos[0]<x+1.31f &&
                    player->pos[2]>z-.31f && player->pos[2]<z+1.31f &&
                    player->pos[1]>y-1.76f && player->pos[1]<y+1) continue;
                q->bits[t][i]&=~bit;
                q->count[t]--;
                if (old!=src->block[z][x][y] || y+f->base_y<=MIN_Y) continue;
                int mat=AIR;
                if (t==2) {
                    n=absorb(f,dst,x,y,z,edits,&mask);
                    first[0]=x; first[1]=y; first[2]=z;
                    continue;
                } else if (product) {
                    // Suppress stale same-fluid decay while cooling is pending.
                    if (old==fluid) continue;
                    mat=product;
                    stone=true;
                } else {
                    if (old && old!=fluid) continue;
                    int current=old?q->level[z][x][y]:NO_FLOW;
                    if (!current) continue;
                    int next=supply(q,src,x,y,z,fluid);
                    if (next==current) continue;
                    if (!next) mat=fluid;
                    else if (next!=NO_FLOW) mat=(t?LAVA_BASE:WATER_BASE)+next;
                }
                dst->block[z][x][y]=material(mat);
                if (!n) { first[0]=x; first[1]=y; first[2]=z; }
                edits[n++]=(Change){q->ox+x,q->oz+z,f->base_y+y,mat};
                mask|=mesh_neighbours(x,y,z);
            }
        }
    }
    if (!n) return 0;
    memcpy(dst->above,src->above,sizeof(dst->above));
    // Only stone changes transmission. Plain flow reuses the lighting
    // caches and only invalidates sections touching changed faces.
    if (!mesh_patch(dst,src,mask,stone?NULL:first)) {
        q->stopped=true;
        return -1;
    }
    if (*f->path) {
        // Reuse the terrain generator's scratch after meshing. One flush per
        // batch, individually CRC-protected records allow replay of a prefix.
        _Static_assert((SPONGE_LIMIT+1)*SV_SIZE<=sizeof(f->scratch),"flow scratch");
        unsigned size=s?SV_SIZE:RECORD,seq=s?s->seq:f->records;
        for (int i=0;i<n;i++) {
            uint8_t *b=f->scratch+i*size;
            if (s) sv_record(b,f,s,seq+i,s->pack,&edits[i],-1,0,0,(Fall){0});
            else mc_record(b,f,seq+i,edits[i],(Fall){0});
        }
        if (!write_batch(f,seq,f->scratch,size,n)) {
            f->failed=true;
            return -1;
        }
    }
    for (int i=0;i<n;i++) {
        Change c=edits[i];
        index_change(f,c);
        surface_set(dst,c.x-q->ox,c.y-f->base_y,c.z-q->oz,material(c.mat)==WATER?flow_level(c.mat):0);
        q->level[c.z-q->oz][c.x-q->ox][c.y-f->base_y]=flow_level(c.mat);
    }
    memset(q->routes,0,sizeof(q->routes));
    for (int i=0;i<n;i++) {
        Change c=edits[i];
        wake(q,dst,c.x-q->ox,c.y-f->base_y,c.z-q->oz);
    }
    if (s) s->seq+=n;
    else f->records+=n;
    return n;
}
