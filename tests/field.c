// Seed-731 integration fixture. Position the ray above each real column;
// movement is tested separately. Run only in a fresh temporary directory.
#include "survival.h"
#include <stdio.h>
#include <assert.h>
static Frontier f;
static Survival s;
static World w,spare;
static World *src=&w,*dst=&spare;
static void dig(int x,int z,int end) {
    int base=end<0?-16:0;
    assert(frontier_window(&f,src,-32,base,-32));
    for (int y=29;y>=end-base;y--) {
        int m=src->block[32+z][32+x][y];
        if (!m) continue;
        Player p={.pos={32+x+.5f,y+1,32+z+.5f},.pitch=-1.48f};
        int rc=survival_edit(&f,&s,src,dst,-32,-32,&p,false,AIR);
        if (rc) printf("failed at %d,%d,%d m%d %s\n",x,y+base,z,m,notices[rc]);
        assert(rc==OKAY);
        World *t=src;src=dst;dst=t;
    }
}
static void act(int tab,int row) {
    int rc=survival_action(&f,&s,(Menu){tab,row});
    if (rc) printf("failed tab=%d row=%d %s\n",tab,row,notices[rc]);
    assert(!rc);
}
int main(void){
    assert(survival_open(&f,&s,731,"field"));
    dig(0,7,11);
    dig(0,-14,11);
    act(MAKE,0);
    dig(0,-2,1);
    dig(1,-3,1);
    act(MAKE,1);
    act(MAKE,2);
    dig(0,-2,-11);
    dig(1,-3,-7);
    for(int i=0;i<3;i++){
        act(FIRE,1);
        s.pack.ticks=0; // Advance directly to collection.
        act(FINISH,0);
    }
    act(MAKE,3);
    assert(survival_open(&f,&s,731,"field"));
    assert(s.pack.qty[METAL_PICK]==96 && s.pack.qty[KILN] && !s.pack.product);
    printf("%u transactions / %u actual voxel edits / %u copper pick uses\n",s.seq,f.count,s.pack.qty[METAL_PICK]);
}
