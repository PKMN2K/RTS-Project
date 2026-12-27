/* A pending editor map is isolated from the running skirmish until all records validate. */
#include "rules.h"
#include <string.h>
static bwDesign_t draft;

/* A broken command poisons the draft so ignoring an error cannot start a partially loaded map. */
static int reject(void) { draft.bad=1; return BW_INVALID; }

int bw_edit(bwInput_t const *in) {
    if (in->op==BW_BEGIN) {
        draft=(bwDesign_t){.used=3};
        return BW_OK;
    }
    int x=in->x,y=in->y,t=in->mask,k=in->target;
    if (draft.bad || !draft.used || x<0 || y<0 || x>=BW_COLS || y>=BW_ROWS) return reject();
    if (in->op==BW_PAINT) {
        if (t<1 || t>BW_COLS-x || k<0 || k>5) return reject();
        memset(draft.tiles[y]+x,k,t);
        return BW_OK;
    }
    if (in->op!=BW_PLACE || k<0 || k>4 || t<0 || t>2 || (t==0)!=(k==4)) return reject();
    if (k==0 || k==4) {
        if (draft.present[t]) return reject();
        draft.present[t]=1;
        draft.actors[t]=(bwActor_t){t,k,x,y};
    } else {
        if (draft.used>=BZ_SLOTS || draft.count[t]>=BZ_LIMIT) return reject();
        draft.count[t]++;
        draft.actors[draft.used++]=(bwActor_t){t,k,x,y};
    }
    return BW_OK;
}

/* Require clear starting footprints, even when the caller bypasses the editor UI. */
int bw_commit(bwDesign_t *design) {
    if (draft.bad || !draft.present[0] || !draft.present[1] || !draft.present[2]) return BW_INVALID;
    for (int i=0;i<draft.used;i++) {
        bwActor_t a=draft.actors[i];
        int r=i<3 ? 2 : 1;
        if (a.x<r || a.x>=BW_COLS-r || a.y<r || a.y>=BW_ROWS-r) return BW_INVALID;
        if (a.kind!=BW_KESTREL) {
            for (int y=a.y-r;y<=a.y+r;y++) for (int x=a.x-r;x<=a.x+r;x++) {
                int tile=draft.tiles[y][x];
                if (tile==0 || tile==4) return BW_INVALID;
            }
        }
        for (int j=0;j<i;j++) {
            bwActor_t b=draft.actors[j];
            if ((a.kind==BW_KESTREL)!=(b.kind==BW_KESTREL)) continue;
            float d=(i==0 ? 2.25f : plans[a.kind].radius)+(j==0 ? 2.25f : plans[b.kind].radius);
            int x=a.x-b.x,y=a.y-b.y;
            if (x*x+y*y<d*d) return BW_INVALID;
        }
    }
    *design=draft;
    return BW_OK;
}
