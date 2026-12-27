/* The shared pathfinder compiles in the game module with that game's edict and terrain policies. */
#include "games/starcraft-2/game/g_sc2_local.h"
#include "rules.h"
#include <stdlib.h>

#define BZ_WIDTH 50 // playfield columns with a one-cell ocean rim
#define BZ_DEPTH 28 // playfield rows

handle_t MemAlloc(long size) {
    handle_t ptr=calloc(1,size);
    if (!ptr) abort();
    return ptr;
}
void MemFree(handle_t ptr) { free(ptr); }
float SC2_MapHeightAtPoint(float x, float y) { return 0; }
float SC2_MapAirHeightAtPoint(float x, float y) { return 0; }
vec2_t CM_GetNormalizedMapPosition(float x, float y) { return (vec2_t){x/BZ_WIDTH+.5f,y/BZ_DEPTH+.5f}; }
vec2_t CM_GetDenormalizedMapPosition(float x, float y) { return (vec2_t){(x-.5f)*BZ_WIDTH,(y-.5f)*BZ_DEPTH}; }
box2_t CM_GetWorldBounds(void) { return (box2_t){{-BZ_WIDTH/2,-BZ_DEPTH/2},{BZ_WIDTH/2,BZ_DEPTH/2}}; }
static bool entity_is_live_walkable_surface(edict_t const *unit) { return false; }
static uint8_t entity_dynamic_pathing_flags(edict_t const *unit,uint8_t flags) { return CM_PATHING_UNWALKABLE; }
static void entity_pathtex_transform(pathTexTransformParams_t const *p,pathTexTransform_t *out) {
    *out=(pathTexTransform_t){.width=p->pathtex->width,.height=p->pathtex->height};
}
#include "server/sv_routing.c"

/* Same footprint in the client mesh and the server's terrain grid. */
static bool on_land(bwState_t const *s, float x, float y) {
    bool in=false;
    for (int i=0,j=BZ_COAST-1; i<BZ_COAST; j=i++) {
        bwPoint_t a=s->shore[i],b=s->shore[j];
        if ((a.y>y)!=(b.y>y) && x < a.x+(y-a.y)*(b.x-a.x)/(b.y-a.y)) in=!in;
    }
    for (int i=0;i<BZ_ROCKS;i++) {
        bwPoint_t r=s->rocks[i];
        if (hypotf(x-r.x,y-r.y)<r.r) return false;
    }
    return in;
}

void bw_island(bwState_t *s,bwDesign_t const *map) {
    uint8_t cells[BZ_WIDTH*BZ_DEPTH];
    bwPoint_t rocks[BZ_ROCKS]={{-5.5f,-4,1.78f},{5.5f,4,1.78f},{-10,7,1.35f},{10,-7,1.35f}};
    memcpy(s->rocks,rocks,sizeof(rocks));
    for (int i=0;i<BZ_COAST;i++) {
        float a=2*M_PI*i/BZ_COAST, x=cosf(a),y=sinf(a);
        float d=1+.04f*cosf(a*10)+.03f*sinf(a*18)+.019f*cosf(a*24);
        s->shore[i]=(bwPoint_t){22.4f*copysignf(powf(fabsf(x),.63f),x)*d,
                                10.65f*copysignf(powf(fabsf(y),.73f),y)*d,0};
    }
    for (int y=0;y<BZ_DEPTH;y++) for (int x=0;x<BZ_WIDTH;x++) {
        bool land;
        if (map) {
            int col=x-(BZ_WIDTH-BW_COLS)/2,row=y-(BZ_DEPTH-BW_ROWS)/2;
            int t=col<0 || col>=BW_COLS || row<0 || row>=BW_ROWS ? 0 : map->tiles[row][col];
            land=t>0 && t!=4;
        } else land=on_land(s,x+.5f-BZ_WIDTH/2,y+.5f-BZ_DEPTH/2);
        cells[x+y*BZ_WIDTH]=land ? 0 : CM_PATHING_UNWALKABLE;
    }
    CM_SetupPathMap(BZ_WIDTH,BZ_DEPTH,cells);
    CM_BakeStaticObstacles();
}
