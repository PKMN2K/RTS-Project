/* The map owns spell definitions. The game owns targeting, flight, effect order
 * and damage. A normal Channel alias supplies casting, orders, events and cost. */
#include "s_skills.h"

typedef struct {
    oreSpell_t def;
    orePlan_t plan;
    oreMedia_t media[ORE_MEDIA];
    const char *icon, *missile, *impact;
    AbilityData_t row;
    char description[256];
} authoredSpell_t;

static authoredSpell_t authored[ORE_SLOTS];
static bool book_active;
static const uint32_t authored_ids[ORE_SLOTS]={
    MAKEFOURCC('Z','s','0','1'), MAKEFOURCC('Z','s','0','2'),
    MAKEFOURCC('Z','s','0','3'), MAKEFOURCC('Z','s','0','4')
};

static const char *const spell_icon_path[]={
    "ReplaceableTextures\\CommandButtons\\BTNFireBolt.blp",
    "ReplaceableTextures\\CommandButtons\\BTNBreathOfFire.blp",
    "ReplaceableTextures\\CommandButtons\\BTNHealingWave.blp",
    "ReplaceableTextures\\CommandButtons\\BTNChainLightning.blp"
};
static const char *const spell_missile[]={
    "Abilities\\Weapons\\FireBallMissile\\FireBallMissile.mdx",
    "Abilities\\Weapons\\FarseerMissile\\FarseerMissile.mdx",
    "Abilities\\Spells\\Orc\\LightningBolt\\LightningBoltMissile.mdx"
};
static const char *const spell_impact[]={
    "Abilities\\Spells\\Other\\Incinerate\\FireLordDeathExplode.mdx",
    "Abilities\\Spells\\Human\\FlameStrike\\FlameStrike1.mdx",
    "Abilities\\Spells\\Orc\\HealingWave\\HealingWaveTarget.mdx",
    "Abilities\\Spells\\Human\\ThunderClap\\ThunderClapCaster.mdx"
};

static authoredSpell_t const *authored_find(uint32_t code) {
    if (book_active && (code&0xffffffu)==(authored_ids[0]&0xffffffu)) {
        FOR_LOOP(i,ORE_SLOTS)
            if (code==authored[i].row.id) return &authored[i];
    }
    return NULL;
}

AbilityData_t const *S_AuthoredRow(uint32_t code) {
    authoredSpell_t const *s=authored_find(code);
    return s ? &s->row : NULL;
}

bool S_AuthoredMissile(uint32_t code) {
    authoredSpell_t const *s=authored_find(code);
    return s && s->def.delivery!=ORE_INSTANT;
}

cstring_t S_AuthoredText(cstring_t category, cstring_t field) {
    static const char *positions[]={"0,2","1,2","2,2","3,2"};
    static const char *keys[]={"Q","W","E","R"};
    if (!book_active || !category || !field || strncmp(category,"Zs0",3) || strlen(category)!=4) return NULL;
    uint32_t code;
    memcpy(&code,category,4);
    authoredSpell_t const *s=authored_find(code);
    if (!s) return NULL;
    int i=s-authored;
    if (!strcmp(field,STR_TIP) || !strcmp(field,"Name")) return s->def.name;
    if (!strcmp(field,STR_UBERTIP)) return s->description;
    if (!strcmp(field,STR_ART)) return s->icon;
    if (!strcmp(field,STR_BUTTONPOS)) return positions[i];
    if (!strcmp(field,STR_HOTKEY)) return keys[i];
    return NULL;
}

bool S_InstallBook(const oreBook_t *book) {
    book_active=false;
    memset(authored,0,sizeof(authored));
    if (!book) return true;
    if (!ore_present(book) || ore_validate(book)) return false;
    oreBook_t nodes=*book;
    ore_upgrade(&nodes);
    FOR_LOOP(i,ORE_SLOTS) {
        if (!book->spell[i].bind) continue;
        if (G_AbilityData(authored_ids[i])->id==authored_ids[i]) return false;
        authoredSpell_t *entry=authored+i;
        entry->def=ore_resolve(&nodes,i);
        const uint8_t *ref=nodes.node[i].ref;
        if (ore_plan(&entry->def,&nodes.graph[ref[ORE_EFFECTS]],&entry->plan)) return false;
        oreLook_t look=ore_look(&nodes,i);
        for (int k=0;k<ORE_MEDIA;k++) entry->media[k]=nodes.media[k==ORE_ICON ? i : ref[ORE_VISUAL]][k];
        const char *icon=entry->media[ORE_ICON].file, *shot=entry->media[ORE_SHOT].file, *hit=entry->media[ORE_HIT].file;
        entry->icon=*icon ? icon : spell_icon_path[entry->def.art];
        entry->missile=*shot ? shot : spell_missile[look.missile];
        entry->impact=*hit ? hit : spell_impact[look.impact];
        const oreSpell_t *s=&entry->def;
        entry->row.id=authored_ids[i];
        entry->row.code=MAKEFOURCC('A','N','c','l');
        entry->row.levels=1;
        abilityLevel_t *row=entry->row.level;
        row->cost=s->cost;
        row->cool=s->cooldown*0.1f;
        row->range=s->range*50;
        row->data[1].number=s->aim==ORE_SELF ? 0 : s->aim==ORE_UNIT ? 1 : 2;
        row->data[2].number=1;
        static const char *targets[][3]={
            {"air,ground,enemy","ground,enemy","air,enemy"},
            {"air,ground,friend","ground,friend","air,friend"},
            {"air,ground","ground","air"}
        };
        row->targs=targets[s->relation][s->layer];
        const char *modes[]={"Instant","Homing","Ballistic","Intercept"};
        const char *actions[]={"","Damage","Heal","Stun","Mana burn","Mana gain"};
        size_t used=snprintf(entry->description,sizeof(entry->description),
            "%s | Range %u | Cooldown %.1f s",modes[s->delivery],s->range*50,s->cooldown*0.1);
        FOR_LOOP(j,entry->plan.count) {
            const oreStep_t *e=&s->step[entry->plan.order[j]];
            if (!e->kind) continue;
            if (e->scope==ORE_RADIUS) row->area=MAX(row->area,e->radius*25);
            if (used<sizeof(entry->description))
                used+=snprintf(entry->description+used,sizeof(entry->description)-used,
                    "|n%s %g%s x%u",actions[e->kind],e->power*(e->kind==ORE_STUN?0.1:1.0),
                    e->kind==ORE_STUN?" s":"",e->repeat);
        }
        if (nodes.node[i].tip[0]) strcpy(entry->description,nodes.node[i].tip);
    }
    book_active=true;
    return true;
}

void S_LoadBook(void) {
    uint32_t length=0;
    S_InstallBook(NULL);
    void *bytes=Game_ReadMapFile(ORE_MEMBER,&length);
    if (!bytes) return;
    oreBook_t book;
    if (!ore_decode(&book,bytes,length) || !S_InstallBook(&book))
        fprintf(stderr,"World Editor: invalid spell definitions or conflicting Zs01-Zs04 IDs. Book disabled.\n");
    gi.MemFree(bytes);
}

void S_GrantBook(edict_t *unit) {
    if (!book_active || !unit || unit->s.player>=PLAYER_NEUTRAL_AGGRESSIVE) return;
    static const uint32_t units[][4]={
        {MAKEFOURCC('h','r','i','f'),MAKEFOURCC('o','h','u','n'),MAKEFOURCC('u','c','r','y'),MAKEFOURCC('e','s','e','n')},
        {MAKEFOURCC('h','f','o','o'),MAKEFOURCC('o','g','r','u'),MAKEFOURCC('u','g','h','o'),MAKEFOURCC('e','a','r','c')},
        {MAKEFOURCC('h','p','e','a'),MAKEFOURCC('o','p','e','o'),MAKEFOURCC('u','a','c','o'),MAKEFOURCC('e','w','s','p')}
    };
    FOR_LOOP(i,ORE_SLOTS) {
        int bind=authored[i].def.bind;
        bool grant=bind==ORE_HERO ? G_UnitIsHero(unit) :
                   bind==ORE_ANY_CASTER && unit->mana.max_value>0 && !G_UnitIsStructure(unit);
        if (bind>=ORE_RANGED && bind<=ORE_WORKER) {
            FOR_LOOP(k,4) if (unit->class_id==units[bind-ORE_RANGED][k]) grant=true;
        }
        if (grant && !G_ActorAddSkill(unit,authored_ids[i]))
            fprintf(stderr,"World Editor: cannot grant %s to %.4s\n",authored[i].def.name,(char *)&unit->class_id);
    }
}

static bool authored_valid(edict_t *caster, edict_t *target, int relation, int layer) {
    if (!S_SpellIsAliveTarget(target) || G_UnitIsStructure(target) || S_UnitIsCycloned(target) ||
        S_UnitInvulnerable(target) || S_UnitSpellImmune(target)) return false;
    if (layer!=ORE_BOTH && (G_UnitTargetType(target)==TARG_AIR)!=(layer==ORE_AIR)) return false;
    if (relation==ORE_ENEMY) return S_SpellIsEnemy(caster,target);
    if (relation==ORE_ALLY) return S_SpellIsFriend(caster,target);
    return true;
}

/* Re-evaluate before every effect. A prior row can change the outcome.
 * Skip ineligible candidates before spending any of the search budget. */
static bool authored_condition(const oreStep_t *e, edict_t *u) {
    switch (e->condition) {
    case ORE_ALWAYS: return true;
    case ORE_HURT: return u->health.value<u->health.max_value;
    case ORE_BELOW_HALF: return u->health.value*2<u->health.max_value;
    case ORE_FULL_HP: return u->health.value>=u->health.max_value;
    case ORE_HAS_MANA: return u->mana.value>0;
    case ORE_LOW_MANA: return u->mana.value<u->mana.max_value;
    case ORE_STUNNED: return unit_hasstatusstate(u,WC3_STATUS_STATE_STUNNED);
    case ORE_IS_HERO: return G_UnitIsHero(u);
    case ORE_NOT_HERO: return !G_UnitIsHero(u);
    default: return false;
    }
}

static void authored_apply(const oreStep_t *e, edict_t *caster, edict_t *target) {
    switch (e->kind) {
    case ORE_DAMAGE: S_SpellDamage(target,caster,e->power); break;
    case ORE_HEAL: S_SpellHeal(target,e->power); break;
    case ORE_STUN: S_SpellApplyStun(target,e->power*0.1f); break;
    case ORE_BURN: target->mana.value=MAX(0.0f,target->mana.value-e->power); break;
    case ORE_RESTORE: target->mana.value=MIN(target->mana.max_value,target->mana.value+e->power); break;
    default: break;
    }
}

/* Pick in stable edict order for equal distances. Select the whole pulse before
 * applying it so death triggers cannot change the chain mid-search. */
static void authored_pulse(const authoredSpell_t *entry, const oreStep_t *e, edict_t *caster,
                           edict_t *primary, vec2_t center) {
    const oreSpell_t *s=&entry->def;
    edict_t *picked[24];
    uint32_t births[24],count=0;
    if (e->scope==ORE_PRIMARY || e->scope==ORE_CASTER) {
        edict_t *one=e->scope==ORE_CASTER ? caster : primary;
        if (authored_valid(caster,one,e->relation,e->scope==ORE_CASTER ? ORE_BOTH:s->layer) &&
            authored_condition(e,one)) authored_apply(e,caster,one);
        return;
    }
    while (count<e->limit) {
        edict_t *best=NULL;
        float distance=e->radius*25;
        FILTER_EDICTS(u,u->inuse && (u->svflags & SVF_MONSTER)) {
            float d=Vector2_distance(&u->s.origin2,&center);
            if (d>distance || (best && d==distance) || S_SpellTargetVisited(picked,count,u)) continue;
            if (!authored_valid(caster,u,e->relation,s->layer) || !authored_condition(e,u)) continue;
            best=u; distance=d;
        }
        if (!best) break;
        picked[count]=best;
        births[count++]=best->spawn_time;
        if (e->scope==ORE_CHAIN) center=best->s.origin2;
    }
    FOR_LOOP(i,count) {
        edict_t *u=picked[i];
        if (u->spawn_time!=births[i] || !authored_valid(caster,u,e->relation,s->layer) ||
            !authored_condition(e,u)) continue;
        if (e->scope==ORE_CHAIN)
            G_SpawnModelEffect(entry->impact,&u->s.origin2,NULL,NULL,true);
        authored_apply(e,caster,u);
    }
}

/* Sweep the entire simulation step against circular unit footprints. */
static edict_t *authored_intercept(const oreSpell_t *s, edict_t *caster, vec2_t a, vec2_t *b) {
    vec2_t delta=Vector2_sub(b,&a);
    float length2=delta.x*delta.x+delta.y*delta.y;
    if (length2<=0) return NULL;
    edict_t *first=NULL;
    float fraction=2;
    FILTER_EDICTS(u,u!=caster && u->inuse && (u->svflags & SVF_MONSTER)) {
        vec2_t off=Vector2_sub(&u->s.origin2,&a);
        float radius=MAX(16.0f,u->collision)+10.0f;
        float dot=off.x*delta.x+off.y*delta.y;
        float d=dot*dot-length2*(off.x*off.x+off.y*off.y-radius*radius);
        if (d<0) continue;
        float root=sqrtf(d);
        if (dot+root<0) continue;
        float at=MAX(0.0f,(dot-root)/length2);
        if (at<=1 && at<fraction && authored_valid(caster,u,s->relation,s->layer)) {
            first=u; fraction=at;
        }
    }
    if (first) *b=Vector2_mad(&a,fraction,&delta);
    return first;
}

static bool authored_travel(edict_t *fx, const oreSpell_t *s, channel_t *state, edict_t *caster) {
    uint32_t now=G_Time();
    edict_t *primary=S_SpellProjectileTarget(fx);
    vec2_t from=fx->s.origin2;
    if (s->delivery==ORE_HOMING) {
        if (!authored_valid(caster,primary,s->relation,s->layer)) { G_FreeEdict(fx); return false; }
        state->spell_aim=primary->s.origin2;
    }
    vec2_t to=state->spell_aim;
    float remaining=Vector2_distance(&from,&to);
    float distance=(now-state->spell_last)*s->speed*0.1f;
    state->spell_last=now;
    bool arrived=s->delivery==ORE_INSTANT || remaining<=distance;
    vec2_t dir=Vector2_sub(&to,&from);
    if (!arrived) to=Vector2_mad(&from,distance/remaining,&dir);
    if (s->delivery==ORE_LINE) {
        primary=authored_intercept(s,caster,from,&to);
        if (primary) arrived=true;
    }
    fx->s.origin2=to;
    if (!arrived) {
        if (now-state->spell_start>30000) { G_FreeEdict(fx); return false; }
        float total=Vector2_distance(&state->origin,&state->spell_aim);
        float t=total>0 ? 1-MIN(1.0f,Vector2_distance(&to,&state->spell_aim)/total) : 1;
        fx->s.angle=atan2f(dir.y,dir.x);
        fx->s.origin.z=CM_GetHeightAtPoint(to.x,to.y)+60;
        if (s->delivery==ORE_ARC) fx->s.origin.z+=4*t*(1-t)*s->arc*25;
        G_AdvanceProjectilePresentation(fx);
        gi.LinkEntity(fx);
        return false;
    }
    if (s->delivery==ORE_ARC && primary &&
        Vector2_distance(&to,&primary->s.origin2)>MAX(16.0f,primary->collision)+10) primary=NULL;
    if (primary && s->delivery!=ORE_INSTANT && S_TryBlockSpellShield(caster,fx->class_id,primary)) {
        G_FreeEdict(fx);
        return false;
    }
    fx->goalentity=primary;
    state->target_spawn_time=primary ? primary->spawn_time : 0;
    state->spell_aim=to;
    state->spell_impact=now;
    fx->s.model=0;
    fx->svflags|=SVF_NOCLIENT;
    return true;
}

void S_AuthoredThink(edict_t *fx) {
    channel_t *state=G_GetChannel(fx);
    edict_t *caster=S_SpellProjectileOwner(fx);
    const authoredSpell_t *entry=authored_find(fx->class_id);
    if (!state || !caster || !entry) { G_FreeEdict(fx); return; }
    const oreSpell_t *s=&entry->def;
    /* The high bit marks arrival, including immediate casts at time zero.
     * Each effect keeps a four-bit pulse count. */
    if (!(state->spell_pulses & (1u<<31))) {
        if (!authored_travel(fx,s,state,caster)) return;
        state->spell_pulses|=1u<<31;
    }
    uint32_t elapsed=G_Time()-state->spell_impact;
    /* A long frame can cross multiple deadlines. Run the earliest outstanding
     * pulse first. Ties follow wiring, then editor order. At most 50 pulses. */
    bool visual=false;
    for (;;) {
        int next=-1;
        uint32_t deadline=UINT32_MAX;
        FOR_LOOP(k,entry->plan.count) {
            int i=entry->plan.order[k];
            const oreStep_t *e=s->step+i;
            uint32_t done=(state->spell_pulses>>(4*i))&15;
            if (!e->kind || done>=e->repeat) continue;
            uint32_t due=(entry->plan.start[i]+done*e->interval)*100u;
            if (due<deadline) { deadline=due; next=i; }
        }
        if (next<0) { G_FreeEdict(fx); return; }
        if (deadline>elapsed) return;
        const oreStep_t *e=s->step+next;
        state->spell_pulses+=1u<<(4*next);
        if (!visual && e->scope!=ORE_CHAIN) {
            G_SpawnModelEffect(entry->impact,&state->spell_aim,NULL,NULL,true);
            visual=true;
        }
        authored_pulse(entry,e,caster,S_SpellProjectileTarget(fx),state->spell_aim);
        if (!fx->inuse || S_SpellProjectileOwner(fx)!=caster) return;
    }
}

void S_AuthoredCast(edict_t *caster, uint32_t code, spellTarget_t target) {
    const authoredSpell_t *entry=authored_find(code);
    if (!entry) return;
    const oreSpell_t *s=&entry->def;
    edict_t *unit=target.type==SPELL_TARGET_UNIT ? target.entity : s->aim==ORE_SELF ? caster : NULL;
    edict_t *fx=S_SpellIdentityThinker(caster,code,unit);
    if (!fx) return;
    channel_t *state=G_GetChannel(fx);
    state->origin=caster->s.origin2;
    state->spell_aim=unit ? unit->s.origin2 : target.point;
    state->spell_start=state->spell_last=G_Time();
    fx->s.origin=caster->s.origin;
    fx->s.origin.z+=60;
    fx->s.player=caster->s.player;
    fx->think=S_AuthoredThink;
    if (s->delivery!=ORE_INSTANT) {
        fx->s.model=G_RegisterModel(entry->missile);
        G_InheritUnitTeamColor(fx,caster);
        G_StartProjectilePresentation(fx);
    }
    S_AuthoredThink(fx);
}
