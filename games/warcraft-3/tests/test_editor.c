/* Exercise the authoring document and native archive round trip without a display. */
#include "games/warcraft-3/editor/editor.h"
#include "common/mpq.h"
#include "games/warcraft-3/editor/terrain.h"
#include "../editor/media.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

/* Check the public game members independently of the editor document. */
static void check_native(const char *dir, bool tft) {
    char path[1024], script[4096] = {0};
    unsigned char grid[16 + SIDE*SIDE*16], info[4];
    handle_t arc, file;
    uint32_t got;
    snprintf(path, sizeof(path), "%s/Maps/Editor/River.%s", dir, tft ? "w3x" : "w3m");
    assert(SFileOpenArchive(path, 0, 0, &arc));
    assert(SFileOpenFileEx(arc, "war3map.w3i", 0, &file));
    assert(SFileReadFile(file, info, 4, &got, NULL) && got == 4);
    assert(info[0] == (tft ? 25 : 18) && !info[1] && !info[2] && !info[3]);
    SFileCloseFile(file);
    assert(SFileOpenFileEx(arc, "war3map.wpm", 0, &file));
    assert(SFileReadFile(file, grid, sizeof(grid), &got, NULL) && got == sizeof(grid));
    assert(!memcmp(grid,"MP3W",4));
    assert(grid[16 + (24*SIDE*16 + 24*4)] == 10); /* river */
    assert(grid[16 + (15*SIDE*16 + 24*4)] == 0);  /* ford */
    assert(grid[16 + (8*SIDE*16 + 10*4)] == 8);   /* edited rock */
    SFileCloseFile(file);
    assert(SFileOpenFileEx(arc, "war3map.j", 0, &file));
    uint32_t length = SFileGetFileSize(file, NULL);
    assert(length < sizeof(script) && SFileReadFile(file, script, length, &got, NULL) && got == length);
    assert(strstr(script, "SetPlayerRacePreference(Player(0), RACE_PREF_NIGHTELF)"));
    assert(strstr(script, "CreateUnit(Player(0), 'earc', -704.0, 64.0"));
    assert(strstr(script, "CreateUnit(Player(1), 'ogru'"));
    assert(strstr(script, "MeleeStartingUnits()") && strstr(script,"MeleeInitVictoryDefeat()"));
    SFileCloseFile(file);
    SFileCloseArchive(arc);
}

/* A non-square map with an opaque imported file and authored pathing flags. */
static void test_import(const char *dir, bool tft) {
    char path[1024], err[ERROR_SIZE];
    /* Turtle Rock lists 17 cliff types even though the vertex index is four bits. */
    int cliff_count=tft ? 17 : 0;
    int offset=29+cliff_count*4;
    uint8_t land[45+17*4+7*17*9] = {0}, pathing[16+16*16*8] = {0};
    memcpy(land, "W3E!", 4);
    land[4]=11; land[8]='L'; land[13]=2;
    memcpy(land+17, "LdrtLgrs", 8);
    land[25]=cliff_count;
    land[offset]=17; land[offset+4]=9;
    for (int i=offset+16; i<offset+16+7*17*9; i+=7) {
        land[i+1]=32; land[i+4]=0x20; land[i+5]=5; land[i+6]=2;
    }
    memcpy(pathing,"MP3W",4);
    pathing[8]=64; pathing[12]=32;
    memset(pathing+16, 0x84, sizeof(pathing)-16);
    const char *suffix = tft ? "w3x" : "w3m";
    snprintf(path,sizeof(path),"%s/test.%s",dir,suffix);
    handle_t arc, file;
    assert(SFileCreateArchive(path,0,16,&arc));
    assert(SFileAddFileFromBuffer(arc,"war3map.w3e",land,offset+16+7*17*9));
    assert(SFileAddFileFromBuffer(arc,"war3map.wpm",pathing,sizeof(pathing)));
    assert(SFileAddFileFromBuffer(arc,"war3map.j","original",8));
    assert(SFileAddFileFromBuffer(arc,"art/custom.blp","A\0B",3));
    assert(SFileCloseArchive(arc));
    terrain_t *m = terrain_open(path,NULL,tft,err);
    assert(m && !m->project && m->width==16 && m->height==8 && m->tiles==2);
    assert(!terrain_paint(m,-1,0,1) && !terrain_paint(m,16,1,1));
    assert(terrain_paint(m,4,3,1) && terrain_paint(m,5,3,1));
    terrain_end(m);
    assert(terrain_undo(m) && terrain_vertex(m,4,3)[4]==0x20);
    assert(terrain_redo(m) && terrain_vertex(m,5,3)[4]==0x21);
    assert(terrain_paint(m,4,3,T_RAISE) && !terrain_paint(m,4,3,T_RAISE));
    terrain_end(m);
    assert(terrain_paint(m,4,3,T_BLOCK));
    terrain_end(m);
    oreBook_t book={0};
    ore_preset(&book,1,1);
    ore_preset(&book,0,0);
    ore_link(&book,0,1,ORE_VISUAL);
    char local[1024];
    snprintf(local,sizeof(local),"%s/map-icon.tga",dir);
    uint8_t pixel[22]={0,0,2,0,0,0,0,0,0,0,0,0,1,0,1,0,32,40,42,130,20,255};
    FILE *asset=fopen(local,"wb");
    assert(asset && fwrite(pixel,1,sizeof(pixel),asset)==sizeof(pixel) && !fclose(asset));
    assert(media_assign(&book,0,(mediaInput_t){local,ORE_ICON,NULL},err));
    assert(!remove(local));
    book.spell[1].cost=31;
    book.spell[1].step[0].condition=ORE_HAS_MANA;
    terrain_edit_book(m,&book);
    assert(terrain_undo(m) && !ore_present(&m->book));
    assert(terrain_redo(m) && ore_present(&m->book));
    assert(terrain_save(m,dir,"Imported",false,err) && !terrain_dirty(m));
    assert(!terrain_save(m,dir,"Imported",false,err));
    assert(terrain_undo(m) && terrain_dirty(m) && terrain_redo(m) && !terrain_dirty(m));
    terrain_free(m);
    media_reset();
    snprintf(path,sizeof(path),"%s/Maps/Editor/Imported.%s",dir,suffix);
    m=terrain_open(path,NULL,tft,err);
    assert(m && m->project && !terrain_dirty(m));
    assert(ore_present(&m->book) && !memcmp(&book,&m->book,sizeof(book)));
    assert(terrain_vertex(m,4,3)[4]==0x21 && terrain_vertex(m,4,3)[0]==32);
    assert(terrain_vertex(m,4,3)[5]==5 && terrain_vertex(m,4,3)[6]==2);
    assert(SFileOpenArchive(path,0,0,&arc));
    uint32_t got;
    char bytes[8];
    assert(SFileOpenFileEx(arc,"war3map.wpm",0,&file));
    assert(SFileReadFile(file,pathing,sizeof(pathing),&got,NULL) && got==sizeof(pathing));
    SFileCloseFile(file);
    for(int y=0;y<32;y++) for(int x=0;x<64;x++)
        assert(pathing[16+y*64+x]==(x/4==4 && y/4==3 ? 0x86 : 0x84));
    assert(SFileOpenFileEx(arc,"art/custom.blp",0,&file));
    assert(SFileReadFile(file,bytes,3,&got,NULL) && got==3 && !memcmp(bytes,"A\0B",3));
    SFileCloseFile(file);
    assert(SFileOpenFileEx(arc,"war3map.j",0,&file));
    assert(SFileReadFile(file,bytes,8,&got,NULL) && got==8 && !memcmp(bytes,"original",8));
    SFileCloseFile(file);
    SFileCloseArchive(arc);
    uint32_t size;
    assert(media_bytes(book.media[0][ORE_ICON].file,&size) && size==sizeof(pixel));
    oreBook_t clean=book;
    clean.media[0][ORE_ICON]=(oreMedia_t){0};
    terrain_edit_book(m,&clean);
    assert(terrain_paint(m,4,3,T_ALLOW));
    assert(terrain_save(m,dir,"Imported",true,err));
    assert(SFileOpenArchive(path,0,0,&arc));
    assert(!SFileOpenFileEx(arc,book.media[0][ORE_ICON].file,0,&file));
    assert(SFileOpenFileEx(arc,"art/custom.blp",0,&file));
    SFileCloseFile(file);
    SFileCloseArchive(arc);
    FILE *changed=fopen(path,"ab");
    assert(changed && fputc(1,changed)==1);
    fclose(changed);
    assert(!terrain_save(m,dir,"Imported",true,err));
    terrain_free(m);
}

/* Optional installed-data run. The caller provides an empty temporary directory.
 * terrain_save compares every emitted member with its source or edited payload. */
static int check_installation(const char *dir, const char *data) {
    static catalog_item_t items[1024];
    int count=terrain_catalog(data,items,1024), passed=0;
    if (!count || count==1024) {
        fprintf(stderr,"Missing or oversized map catalog in %s\n",data);
        return 1;
    }
    for (int i=0;i<count;i++) {
        const catalog_item_t *item=&items[i];
        bool tft=!strcasecmp(strrchr(item->path,'.'),".w3x");
        char file[1200], err[ERROR_SIZE];
        snprintf(file,sizeof(file),"%s/%s",data,item->pack);
        terrain_t *m=terrain_open(file,item->path,tft,err);
        if (!m) {
            fprintf(stderr,"%s: %s\n",item->path,err);
            continue;
        }
        int x=m->width/2, y=m->height/2;
        const uint8_t *v=terrain_vertex(m,x,y);
        int before=v[0]+256*v[1];
        int delta=before>65503 ? -32 : 32;
        assert(terrain_paint(m,x,y,delta<0 ? T_LOWER : T_RAISE));
        assert(v[0]+256*v[1]==before+delta);
        if (terrain_save(m,dir,"TestCopy",false,err)) {
            snprintf(file,sizeof(file),"%s/Maps/Editor/TestCopy.%s",dir,tft ? "w3x" : "w3m");
            terrain_t *copy=terrain_open(file,NULL,tft,err);
            if (copy && copy->project && m->members==copy->members &&
                copy->width==m->width && copy->height==m->height &&
                !memcmp(copy->vertices,m->vertices,(m->width+1)*(m->height+1)*7) &&
                !memcmp(copy->path,m->path,m->width*m->height*16)) passed++;
            else fprintf(stderr,"Round trip failed for %s. %s\n",item->path,err);
            terrain_free(copy);
            assert(!remove(file));
        } else fprintf(stderr,"%s: %s\n",item->path,err);
        terrain_free(m);
    }
    printf("Edited, verified and reopened %d of %d installed maps.\n",passed,count);
    return passed==count ? 0 : 1;
}

/* Links address shared records, never another link. Even the original user
 * can leave a group without rewriting the remaining buttons. */
static void test_modules(void) {
    oreBook_t b={0}, copy;
    for (int i=0;i<ORE_SLOTS;i++) ore_preset(&b,i,i);
    assert(!ore_validate(&b));
    assert(ore_size(&b)==sizeof(b));
    ore_link(&b,3,0,ORE_CAST);
    int bad=-1;
    assert(ore_problem(&b,&bad) && bad==3);
    ore_link(&b,3,0,ORE_TARGET);
    ore_link(&b,3,0,ORE_EFFECTS);
    ore_link(&b,3,0,ORE_VISUAL);
    assert(!ore_validate(&b));
    assert(ore_resolve(&b,3).art==3 && ore_resolve(&b,3).delivery==ORE_HOMING);
    assert(ore_look(&b,3).impact==0);
    b.spell[0].step[0].power=92;
    assert(ore_resolve(&b,3).step[0].power==92);
    ore_link(&b,1,3,ORE_EFFECTS);
    ore_copy(&b,0,0,ORE_EFFECTS);
    b.spell[b.node[0].ref[ORE_EFFECTS]].step[0].power=40;
    assert(ore_resolve(&b,0).step[0].power==40 && ore_resolve(&b,1).step[0].power==92);
    ore_preset(&b,0,2);
    assert(ore_resolve(&b,3).aim==ORE_UNIT && ore_resolve(&b,3).relation==ORE_ENEMY);
    assert(ore_look(&b,3).impact==0 && ore_look(&b,0).impact==2);
    ore_copy(&b,1,2,ORE_EFFECTS);
    assert(ore_resolve(&b,1).step[0].kind==ORE_HEAL);
    assert(ore_decode(&copy,&b,sizeof(b)) && !memcmp(&b,&copy,sizeof(b)));
    assert(!ore_decode(&copy,&b,sizeof(b)-1) && !ore_decode(&copy,&b,ORE_V1_SIZE));
    copy=b;
    copy.node[1].ref[ORE_CAST]=ORE_SLOTS;
    assert(ore_validate(&copy));
    copy=b;
    copy.node[3].look.impact=255;
    assert(ore_validate(&copy));
    copy=b;
    copy.node[0].look.missile=255;
    assert(ore_validate(&copy));
    copy=b;
    memset(copy.node[0].tip,'A',sizeof(copy.node[0].tip));
    assert(ore_validate(&copy));
    oreBook_t old={0};
    for (int i=0;i<ORE_SLOTS;i++) ore_preset(&old,i,i);
    memcpy(old.version,"OSP1",4);
    assert(!ore_decode(&copy,&old,sizeof(old)));
    assert(ore_decode(&copy,&old,ORE_V1_SIZE) && ore_size(&copy)==344);
    assert(!ore_validate(&copy));
    ore_upgrade(&copy);
    for (int i=0;i<ORE_SLOTS;i++) {
        oreSpell_t s=ore_resolve(&copy,i);
        assert(!memcmp(&s,&old.spell[i],sizeof(s)));
        assert(ore_look(&copy,i).impact==i);
    }
}

/* Real uncompressed TGA, plus a model container with a relative texture.
 * Loading again after both sources vanish must populate a fresh cache. */
static void test_media(const char *dir, bool tft) {
    char icon[1024], model[1024], err[ERROR_SIZE];
    snprintf(icon,sizeof(icon),"%s/pixel.tga",dir);
    snprintf(model,sizeof(model),"%s/test.mdx",dir);
    uint8_t tga[22]={0,0,2,0,0,0,0,0,0,0,0,0,1,0,1,0,32,40,55,120,210,255};
    FILE *file=fopen(icon,"wb");
    assert(file && fwrite(tga,1,sizeof(tga),file)==sizeof(tga) && !fclose(file));
    oreBook_t b={0};
    ore_preset(&b,0,0);
    ore_preset(&b,1,1);
    oreMedia_t *m=b.media[0];
    assert(!media_import(m+1,(mediaInput_t){icon,ORE_SHOT,NULL},err));
    assert(media_import(m,(mediaInput_t){icon,ORE_ICON,NULL},err));
    uint8_t mdx[4+12+380+276+387]={0};
    memcpy(mdx,"MDLXVERS\x04\0\0\0\x20\x03\0\0MODL\x74\x01",22);
    memcpy(mdx+396,"TEXS\x0c\x01",6);
    memcpy(mdx+408,"pixel.tga",9);
    memcpy(mdx+672,"PRE2\x7b\x01\0\0\x7b\x01",10);
    file=fopen(model,"wb");
    assert(file && fwrite(mdx,1,sizeof(mdx),file)==sizeof(mdx) && !fclose(file));
    assert(media_import(m+1,(mediaInput_t){model,ORE_SHOT,NULL},err));
    m[2]=m[1];
    ore_link(&b,1,0,ORE_VISUAL);
    ore_copy(&b,1,1,ORE_VISUAL);
    assert(!strcmp(b.media[1][1].file,m[1].file));
    assert(!remove(icon));
    oreMedia_t prev=m[1];
    assert(!media_import(m+1,(mediaInput_t){model,ORE_SHOT,NULL},err));
    assert(!memcmp(&prev,m+1,sizeof(prev)));
    /* The malformed container must leave both the active reference and old
     * texture data intact, even when it has a matching extension. */
    file=fopen(model,"wb");
    assert(file && fwrite(mdx,1,sizeof(mdx)-1,file)==sizeof(mdx)-1 && !fclose(file));
    assert(!media_import(m+1,(mediaInput_t){model,ORE_SHOT,NULL},err));
    assert(!memcmp(&prev,m+1,sizeof(prev)));
    assert(!remove(model));
    static document_t doc;
    new_map(&doc,tft,true);
    b.graph[0]=(oreGraph_t){.wired=1,.prev={ORE_ROOT,1},.x={5,46},.y={8,54}};
    edit_book(&doc,&b);
    assert(save_map(dir,"Wired",&doc.map,NULL,err));
    media_reset();
    map_t check;
    assert(load_map(dir,"Wired",tft,&check,err) && !memcmp(&check,&doc.map,sizeof(check)));
    uint32_t size;
    const uint8_t *bytes=media_bytes(m[1].file,&size);
    assert(bytes && size==sizeof(mdx) && !strcmp((const char *)bytes+408,m[0].file));
    assert(save_map(dir,"Wired",&doc.map,&check,err));
    /* A cached model must never hide a damaged or missing archive member. */
    char damaged[1024];
    snprintf(damaged,sizeof(damaged),"%s/broken.mpq",dir);
    handle_t arc;
    assert(SFileCreateArchive(damaged,0,16,&arc));
    assert(SFileAddFileFromBuffer(arc,m[0].file,tga,sizeof(tga)));
    assert(SFileAddFileFromBuffer(arc,m[1].file,mdx,sizeof(mdx)));
    assert(SFileCloseArchive(arc) && SFileOpenArchive(damaged,0,0,&arc));
    mediaList_t list;
    assert(!media_read(arc,&b,&list));
    assert(SFileCloseArchive(arc) && !remove(damaged));
    assert(undo(&doc) && !ore_present(&doc.map.book));
    assert(redo(&doc) && !ore_validate(&doc.map.book));
    media_reset();
}

static void test_wires(void) {
    oreBook_t b={0}, copy;
    ore_preset(&b,0,0);
    ore_preset(&b,3,3);
    /* OSP2 files expand with implicit parallel roots and no visual overrides. */
    memcpy(b.version,"OSP2",4);
    assert(ore_size(&b)==624 && ore_decode(&copy,&b,624));
    assert(!ore_decode(&copy,&b,sizeof(b)));
    ore_upgrade(&b);
    oreGraph_t *g=&b.graph[0];
    oreSpell_t *s=b.spell;
    orePlan_t plan;
    assert(!ore_plan(s,g,&plan) && plan.start[0]==0 && plan.start[1]==0);
    s->step[2]=s->step[3]=s->step[0];
    s->step[3].repeat=3;
    s->step[3].interval=255;
    s->step[2].delay=51;
    s->step[1].delay=3;
    *g=(oreGraph_t){.wired=1,.prev={2,12,ORE_ROOT,ORE_ROOT}};
    assert(!ore_plan(s,g,&plan) && plan.start[1]==513 && plan.start[0]==513);
    assert(plan.order[2]==1 && plan.order[3]==0);
    assert(!ore_validate(&b));
    ore_link(&b,3,0,ORE_EFFECTS);
    ore_copy(&b,3,3,ORE_EFFECTS);
    assert(!memcmp(g,&b.graph[b.node[3].ref[ORE_EFFECTS]],sizeof(*g)));
    g->prev[2]=1;
    assert(ore_validate(&b));
    g->prev[2]=0;
    assert(ore_validate(&b));
    g->prev[2]=16;
    assert(ore_validate(&b));
    g->prev[2]=0x80;
    assert(ore_validate(&b));
    g->prev[2]=ORE_ROOT;
    assert(!ore_validate(&b));
    strcpy(b.media[0][ORE_ICON].file,"../other.tga");
    assert(ore_validate(&b));
    ore_preset(&b,0,1);
    assert(!ore_validate(&b) && !b.graph[0].wired);
}

int main(int argc, char **argv) {
    test_wires();
    test_modules();
    if (argc==3) return check_installation(argv[1],argv[2]);
    char err[256];
    assert(argc == 2);
    for (int tft = 0; tft < 2; ++tft) {
        document_t doc = {0};
        map_t before, loaded;
        new_map(&doc, tft, true);
        before = doc.map;
        assert(!validate(&doc.map));
        assert(!paint(&doc, 0, BRUSH_WATER));
        assert(paint(&doc, 8 * SIDE + 10, BRUSH_ROCK));
        assert(paint(&doc, 8 * SIDE + 11, BRUSH_ROCK));
        end_stroke(&doc);
        assert(undo(&doc) && !memcmp(&doc.map, &before, sizeof(before)));
        assert(!undo(&doc) && redo(&doc));
        assert(doc.map.ground[8 * SIDE + 11] == BRUSH_ROCK);
        int start = find_start(&doc.map, 0);
        assert(start >= 0 && paint(&doc, start, BRUSH_ERASE));
        end_stroke(&doc);
        assert(validate(&doc.map) && undo(&doc));
        assert(!validate(&doc.map));
        assert(paint(&doc, 24 * SIDE + 18, BRUSH_FIGHTER));
        end_stroke(&doc);
        assert(!redo(&doc));
        assert(!paint(&doc, 24 * SIDE + 18, BRUSH_WATER));
        assert(!paint(&doc, -1, BRUSH_TREE) && !paint(&doc, CELLS, BRUSH_MINE));
        assert(!valid_name("../escape") && !valid_name("q;exit") && !valid_name("") && valid_name("AlderFord"));
        assert(save_map(argv[1], "River", &doc.map, NULL, err));
        assert(!save_map(argv[1], "River", &doc.map, NULL, err));
        assert(load_map(argv[1], "River", tft, &loaded, err));
        assert(!memcmp(&loaded, &doc.map, sizeof(loaded)));
        doc.map.race[0] = 3;
        assert(save_map(argv[1], "River", &doc.map, &loaded, err));
        assert(!save_map(argv[1], "River", &doc.map, &loaded, err));
        assert(load_map(argv[1], "River", tft, &loaded, err) && loaded.race[0] == 3);
        check_native(argv[1], tft);
        ore_preset(&doc.map.book,0,0);
        memset(doc.map.book.node,0,sizeof(doc.map.book.node));
        memcpy(doc.map.book.version,"OSP1",4);
        assert(save_map(argv[1],"River",&doc.map,&loaded,err));
        assert(load_map(argv[1],"River",tft,&loaded,err) && ore_size(&loaded.book)==ORE_V1_SIZE);
        ore_upgrade(&doc.map.book);
        ore_preset(&doc.map.book,3,3);
        ore_link(&doc.map.book,3,0,ORE_EFFECTS);
        memcpy(doc.map.book.version,"OSP2",4);
        assert(save_map(argv[1],"River",&doc.map,&loaded,err));
        assert(load_map(argv[1],"River",tft,&loaded,err) && ore_size(&loaded.book)==ORE_V2_SIZE);
        ore_upgrade(&doc.map.book);
        assert(doc.map.book.node[3].ref[ORE_EFFECTS]==0 && !doc.map.book.graph[0].wired);
        doc.map.book.spell[0].cost=37;
        assert(save_map(argv[1],"River",&doc.map,&loaded,err));
        assert(load_map(argv[1],"River",tft,&loaded,err));
        assert(loaded.book.spell[0].cost==37 && ore_resolve(&loaded.book,3).step[0].power==65);
        doc.map.book.spell[0].step[0].repeat=255;
        assert(!save_map(argv[1],"River",&doc.map,&loaded,err));
        assert(load_map(argv[1],"River",tft,&loaded,err) && loaded.book.spell[0].step[0].repeat==1);
        test_import(argv[1], tft);
        test_media(argv[1],tft);
        new_map(&doc, tft, false);
        doc.player = 1;
        int old = find_start(&doc.map, 1);
        assert(paint(&doc, 30 * SIDE + 34, BRUSH_START));
        assert(!doc.map.object[old] && find_start(&doc.map, 1) == 30 * SIDE + 34);
        assert(undo(&doc) && find_start(&doc.map, 1) == old);
        cycle_race(&doc);
        assert(doc.map.race[1] == 2 && undo(&doc) && doc.map.race[1] == 1);
        for (int i = 0; i < HISTORY+4; ++i) cycle_race(&doc);
        for (int i = 0; i < HISTORY; ++i) assert(undo(&doc));
        assert(!undo(&doc));
        assert(!validate(&doc.map));
        for (int y = BORDER; y < SIDE - BORDER; y++)
            paint(&doc, y * SIDE + 24, BRUSH_WATER);
        assert(validate(&doc.map));
        assert(!save_map(argv[1], "River", &doc.map, &loaded, err));
        assert(load_map(argv[1], "River", tft, &loaded, err) && loaded.race[0] == 3);
    }
    puts("Editor document, terrain, placements, history, connectivity, native terrain and archive checks passed.");
}
