/* Fixed size, single-player snapshot. Wire values are integers to avoid locale-dependent JSON. */
#include "rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdarg.h>

static char json[16384];
static size_t used;
static void emit(char const *fmt,...) {
    va_list args;
    va_start(args,fmt);
    int n=vsnprintf(json+used,sizeof(json)-used,fmt,args);
    va_end(args);
    if (n<0 || n>=sizeof(json)-used) abort();
    used+=n;
}
static int cm(float n) { return (int)roundf(n*100); }
static void points(bwPoint_t const *arr,int count) {
    for (int i=0;i<count;i++) {
        bwPoint_t p=arr[i];
        emit("%s[%d,%d,%d]",i ? "," : "",cm(p.x),cm(p.y),cm(p.r));
    }
}
/* The immutable map travels exactly once. A frame includes hits since the last dispatch. */
char const *bw_snapshot(int const a[5]) {
    bwInput_t in={a[0],a[1],a[2],a[3],a[4]};
    bwState_t const *s=bw_dispatch(&in);
    used=0;
    if (in.op>=BW_BEGIN && in.op<=BW_PLACE) {
        emit("{\"result\":%d}",s->result);
        return json;
    }
    if (in.op==BW_MAP) {
        emit("{\"rules\":{\"limit\":%d,\"slots\":%d,\"capture\":%d,\"radius\":%d,",BZ_LIMIT,BZ_QUEUE,BZ_CAPTURE,cm(BZ_RADIUS));
        emit("\"first\":%d,\"interval\":%d,\"base\":%d,\"bonus\":%d,",BZ_FIRST_WAVE,BZ_INTERVAL,BZ_BASE_ALLOY,BZ_BONUS_ALLOY);
        emit("\"cost\":[0");
        for (int i=1;i<BW_KINDS;i++) emit(",%d",plans[i].cost);
        emit("],\"time\":[0");
        for (int i=1;i<BW_KINDS;i++) emit(",%d",plans[i].ticks);
        emit("]},");
        emit("\"shore\":[");
        points(s->shore,BZ_COAST);
        emit("],\"rocks\":[");
        points(s->rocks,BZ_ROCKS);
        emit("]}");
        return json;
    }
    emit("{\"tick\":%d,\"gold\":%d,\"power\":%d,\"held\":%d,\"winner\":%d,",s->tick,s->credits,s->power,s->held,s->winner);
    emit("\"kills\":%d,\"pop\":%d,\"wave\":%d,\"result\":%d,",s->kills,s->count[1],s->wave,s->result);
    emit("\"left\":%d,\"queue\":[",s->left);
    for (int i=0;i<s->queued;i++) emit("%s%d",i ? "," : "",s->queue[i]);
    emit("],\"units\":[");
    for (int i=1;i<BZ_SLOTS;i++) {
        bwUnit_t u=s->units[i];
        if (!u.serial) break;
        emit("%s[%d,%d,%d,%d,%d,%d,",i==1 ? "" : ",",i,u.serial,u.team,u.kind,cm(u.x),cm(u.y));
        emit("%d,%d,%d,%d,%d,%d]",(int)roundf(u.angle*1000),u.hp,u.max_hp,u.moving,u.victim,cm(u.altitude));
    }
    emit("]}");
    return json;
}
