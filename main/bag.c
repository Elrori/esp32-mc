#include "survival.h"
#include <stdio.h>

// Five rows of three bits per symbol, most significant row first.
static const uint16_t font[]={
    075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
    025755,065656,074447,065556,074647,074644,074557,055755,072227,
    011157,055655,044447,057755,057775,075557,075744,075573,075765,
    074717,072222,055557,055552,055775,055255,055222,071247
};
static void rect(uint16_t *v,int w,int x,int y,int a,int b,uint16_t color)
{
    for (int j=y;j<y+b;j++) for (int i=x;i<x+a;i++) v[j*w+i]=color;
}
static void label(uint16_t *v,int w,int x,int y,const char *s,uint16_t color)
{
    for (;*s && x+3<=w;s++,x+=4) {
        int c=*s;
        if (c>='A' && c<='Z') c=c-'A'+10;
        else if (c>='0' && c<='9') c-='0';
        else continue;
        for (int j=0;j<5;j++) for (int i=0;i<3;i++)
            if (font[c]&(1u<<(14-j*3-i))) v[(y+j)*w+x+i]=color;
    }
}
static void kiln(char *buf,size_t n,const Pack *p)
{
    if (!p->product) snprintf(buf,n,"%s",p->qty[KILN]?"A START":"MAKE KILN FIRST");
    else if (p->ticks) snprintf(buf,n,"%s %u S",items[p->product].name,(p->ticks+19u)/20);
    else snprintf(buf,n,"A CLAIM %s",items[p->product].name);
}
void bag_screen(uint16_t *v,int w,const Pack *p,Menu m,int status)
{
    static const char *const tabs[]={"BAG","MAKE","FIRE"};
    char buf[48];
    rect(v,w,0,0,w,120,0x1083);
    for (int i=0;i<TABS;i++) {
        rect(v,w,i*w/3,0,w/3-1,13,i==m.tab?0x03ee:0x2146);
        label(v,w,i*w/3+8,4,tabs[i],0xffff);
    }
    int first=m.row>5?m.row-5:0;
    for (int j=0;j<6 && j+first<menu_count(m.tab);j++) {
        Menu line={m.tab,j+first};
        int id=menu_item(line),y=16+j*11;
        const Recipe *r=recipe_at(line);
        if (line.row==m.row) rect(v,w,2,y,w-4,10,0x324b);
        rect(v,w,5,y+2,6,6,items[id].color);
        label(v,w,15,y+2,items[id].name,0xffff);
        snprintf(buf,sizeof(buf),"%s%u",r?"X":"",r?r->num:p->qty[id]);
        label(v,w,w-19,y+2,buf,0xff6b);
    }
    const Recipe *r=recipe_at(m);
    int id=menu_item(m);
    if (r) {
        snprintf(buf,sizeof(buf),"%u %s   %u %s",r->na,items[r->a].name,
                 r->nb,r->nb?items[r->b].name:"");
        if (!r->nb) snprintf(buf,sizeof(buf),"%u %s",r->na,items[r->a].name);
    } else snprintf(buf,sizeof(buf),"ENERGY %u OF 12",p->food);
    label(v,w,5,85,buf,0xbffb);
    const char *hint=id==FRUIT || id==MEAL?"A EAT":id>=WOOD_PICK && id<=METAL_PICK?"USES LEFT":"B CLOSE";
    if (m.tab==MAKE) hint="A MAKE";
    if (m.tab==FIRE) { kiln(buf,sizeof(buf),p); hint=buf; }
    label(v,w,5,97,status?notices[status]:hint,status?0xfbc9:0x57ed);
    label(v,w,5,110,"LEFT RIGHT TABS    B BACK",0xbdd7);
}

void bag_hud(uint16_t *v,int w,const Pack *p,int slot,int selected,int status)
{
    char buf[48];
    for (int i=0;i<BAR_SIZE;i++) {
        int x=(w-119)/2+i*17,id=i==slot?selected:hotbar[i];
        rect(v,w,x,107,16,12,i==slot?0xffec:0x2104);
        rect(v,w,x+1,108,14,10,0x1082);
        rect(v,w,x+2,110,4,6,items[id].color);
        snprintf(buf,sizeof(buf),"%u",p->qty[id]);
        label(v,w,x+7,110,buf,0xffff);
    }
    label(v,w,34,4,items[selected].name,0xffff);
    rect(v,w,w-39,2,37,7,0x1082);
    rect(v,w,w-38,3,p->food*3,5,p->food<4?0xf986:0xfde0);
    if (status || p->product) {
        kiln(buf,sizeof(buf),p);
        rect(v,w,2,96,w-4,9,0x1082);
        label(v,w,5,98,status?notices[status]:buf,0xffec);
    }
}

static const char *const names[MAT_COUNT]={"AIR","GRASS","SOIL","STONE","SAND",
    "LOG","PINE","LEAVES","WATER","BRICK","SNOW","ORE","KILN","SLAB","DOUBLE","TORCH","ICE","LAVA",[GRAVEL]="GRAVEL",[SPONGE]="SPONGE",[COBBLE]="COBBLE",[OBSIDIAN]="OBSIDIAN",[WET_SPONGE]="WET SPONGE"};
static const uint16_t swatch[MAT_COUNT]={0,0x9686,0xb389,0xb5da,0xf6ca,0xd449,
    0x344a,0xfce6,0x467f,0xf34a,0xffff,0xfca8,0x9cf3,0xbb47,0xf34a,0xffe7,0x965f,0xfac0,[GRAVEL]=0x942f,[SPONGE]=0xfec5,[COBBLE]=0x8410,[OBSIDIAN]=0x50d1,[WET_SPONGE]=0x9592};

void build_ui(uint16_t *v,int w,const BuildBar *bar,int row)
{
    if (row>=0) {
        rect(v,w,0,0,w,120,0x1083);
        label(v,w,5,5,"BUILD   LEFT RIGHT SLOT",0x6f79);
        int first=row>5?row-5:0;
        for (int i=0;i<6 && first+i<build_count();i++) {
            int id=build_choice(first+i),y=15+i*11;
            if (first+i==row) rect(v,w,2,y,w-4,10,0x324b);
            rect(v,w,6,y+2,6,6,swatch[id]);
            label(v,w,18,y+2,names[id],0xffff);
        }
        label(v,w,5,86,"UP DOWN BLOCK    A SET",0xffcb);
        label(v,w,5,96,"B CANCEL",0xbdd7);
    } else {
        rect(v,w,34,2,30,9,0x1083);
        label(v,w,36,4,names[bar->blocks[bar->slot]],0xffff);
    }
    for (int i=0;i<BAR_SIZE;i++) {
        int x=(w-119)/2+i*17;
        rect(v,w,x,107,16,12,i==bar->slot?0xffec:0x2104);
        rect(v,w,x+2,109,12,8,swatch[bar->blocks[i]]);
    }
}

void video_screen(uint16_t *v,int w,Video video,int row,int message)
{
    static const char *const lighting[]={"HIGH  4","AUTO","FAST  2"};
    static const char *const distance[]={"FULL","32","20"};
    static const char *const title[]={"TORCH LIGHT","VIEW RANGE","DISTANT FOG"};
    const char *value[]={lighting[video.light],distance[video.range],video.no_fog?"OFF":"ON"};
    rect(v,w,0,0,w,120,0x1083);
    rect(v,w,0,0,w,14,0x034b);
    label(v,w,6,5,"VIDEO",0xffff);
    label(v,w,w-55,5,"LEFT   RIGHT",0xa7fb);
    for (int i=0;i<3;i++) {
        int y=20+17*i;
        if (row==i) rect(v,w,3,y,w-6,14,0x324b);
        label(v,w,7,y+4,title[i],0xffff);
        label(v,w,w-43,y+4,value[i],row==i?0xffcb:0xa7fb);
    }
    label(v,w,6,77,video.light==LIGHT_AUTO?"2 LEVELS AT 32 TORCHES":
                    video.light==LIGHT_HIGH?"4 LEVELS AT ANY DENSITY":"2 LEVELS AT ANY DENSITY",0xbdd7);
    label(v,w,6,90,message==1?"MESH FULL  TRY FAST":message==2?"RAM ONLY  B TO EXIT":
                    "UP DOWN TO SELECT",message?0xfbc7:0xbdd7);
    label(v,w,6,106,"A APPLY    B BACK",0x6ff9);
}

// Layered pixel landscape, drawn directly at game resolution. No world or SD
// content is required to navigate the title screen.
void title_screen(uint16_t *v,int w,int row,bool paused,bool loading,bool failed,bool card)
{
    static const uint16_t sky[]={0x2476,0x3d19,0x5dba,0x867b,0xb73c,0xff78};
    for (int y=0;y<60;y++) rect(v,w,0,y,w,1,sky[y/10]);
    rect(v,w,w-24,34,12,12,0xffda);
    for (int x=0;x<w;x++) {
        int t=(x/3+6)%24,u=(x/4+1)%19;
        int ridge=32+(t<12?t:24-t)*2;
        int hill=48+(u<10?u:19-u)*2;
        rect(v,w,x,ridge,1,66-ridge,ridge<38?0xd75c:0x6414);
        rect(v,w,x,hill,1,68-hill,0x2baf);
        for (int y=68;y<120;y++)
            v[y*w+x]=y<88?(((x/4+y*7)%13==0)?0x5595:0x2493):0x196a;
    }
    for (int side=0;side<2;side++) for (int i=0;i<4;i++) {
        int x=7+i*9,y=43+((i*17+side*9)%27);
        if (side) x=w-8-i*9;
        rect(v,w,x-1,y,3,90-y,0x1946);
        for (int k=0;k<5;k++) {
            int r=k+2;
            rect(v,w,x-r,y+k*5,2*r+1,7,0x1249);
            rect(v,w,x-r,y+k*5,r,3,0x246b);
        }
    }
    for (int x=0;x<w;x++) {
        int edge=x<w/2?x:w-1-x,y=81+(edge/9)*4;
        rect(v,w,x,y,1,120-y,0x10e5);
        rect(v,w,x,y,1,3,0x3429);
    }
    const char *name="ESPMC";
    for (int layer=0;layer<3;layer++) for (int n=0;n<5;n++) {
        unsigned glyph=font[name[n]-'A'+10];
        for (int j=0;j<5;j++) for (int i=0;i<3;i++) if (glyph&(1u<<(14-j*3-i))) {
            int x=w/2-40+16*n+i*4+(n>=3?4:0),y=10+j*4;
            if (!layer) rect(v,w,x-1,y-1,6,9,0x10c5);
            else if (layer==1) rect(v,w,x,y+2,4,4,n<3?0x642f:0x9445);
            else rect(v,w,x,y,4,4,n<3?0xefde:0xff2b);
        }
    }
    static const char *const names[]={"SURVIVAL","CREATIVE","SETTINGS","RESUME","MAIN MENU","SETTINGS"};
    for (int i=0;i<3;i++) {
        int y=43+17*i,x=w/2-40;
        bool sel=i==row;
        rect(v,w,x,y,80,15,0x1084);
        rect(v,w,x+1,y+1,78,12,sel?0xb7d0:0x6bd0);
        rect(v,w,x+1,y+2,78,11,sel?0x2c8b:0x2148);
        const char *s=names[i+(paused?3:0)];
        if (sel && loading) s="LOADING";
        int len=0;
        while (s[len]) len++;
        label(v,w,w/2-2*len,y+5,s,0xffff);
        if (sel) for (int k=0;k<3;k++) rect(v,w,x+6+k,y+5+k,1,5-2*k,0xffed);
    }
    rect(v,w,w/2-38,96,76,10,0x10e5);
    label(v,w,w/2-34,98,"UP DOWN  A SELECT",0xefde);
    if (failed) label(v,w,w/2-22,109,"LOAD FAILED",0xfc08);
    else if (!card) label(v,w,w/2-28,109,"NO SD  RAM ONLY",0xfe0a);
}
