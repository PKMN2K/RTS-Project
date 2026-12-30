/* Drive the native inspector through its public SDL entry points. No game
 * installation or window server is needed for the normal test run. */
#include "../editor/spell_panel.h"
#include <assert.h>
#include <stdio.h>

static SDL_Renderer *screen;

static spellResult_t send_event(SDL_Event e) {
    spells_draw(screen);
    return spells_event(&e);
}

static spellResult_t click(int x, int y) {
    return send_event((SDL_Event){.button={.type=SDL_MOUSEBUTTONDOWN,.button=SDL_BUTTON_LEFT,.x=x,.y=y}});
}

static spellResult_t key(int k, int mod) {
    return send_event((SDL_Event){.key={.type=SDL_KEYDOWN,.keysym={.sym=k,.mod=mod}}});
}

static void type_value(const char *text) {
    SDL_Event event={.text={.type=SDL_TEXTINPUT}};
    SDL_strlcpy(event.text.text,text,sizeof(event.text.text));
    send_event(event);
    key(SDLK_RETURN,0);
}

/* Link effects without changing the original art, detach, then verify the
 * command mapping after a native save, reopen, undo and redo. */
static void exercise(const char *dir, bool tft) {
    map_t map, saved;
    char error[ERROR_SIZE];
    static document_t doc;
    new_map(&doc,tft,true);
    spells_open(&doc.map.book);
    const oreBook_t *b=spells_draft();
    assert(ore_present(b) && !ore_validate(b));
    for (int i=0;i<ORE_SLOTS;i++) assert(!b->spell[i].bind);
    click(759,711);
    assert(ore_validate(b) && b->spell[0].bind && !b->spell[1].bind);
    click(423,279);
    click(778,379);
    assert(!ore_validate(b) && ore_resolve(b,0).step[0].kind==ORE_DAMAGE);
    key(SDLK_ESCAPE,0);
    assert(click(781,317)==SPELL_DISCARD);
    oreBook_t lab={0};
    for (int i=0;i<ORE_SLOTS;i++) ore_preset(&lab,i,i);
    spells_open(&lab);
    click(133,251);
    click(818,310);
    type_value("Storm Call");
    click(848,612);
    type_value("Strike, then stun.");
    click(1075,488);
    assert(!strcmp(b->spell[0].name,"Storm Call") && !strcmp(b->node[0].tip,"Strike, then stun."));
    assert(b->spell[0].art==3 && ore_look(b,0).impact==0);
    click(535,656);
    click(937,277);
    click(824,299);
    click(951,331);
    click(824,357);
    assert(ore_look(b,0).missile==1 && ore_look(b,0).impact==2);
    click(460,272);
    click(955,316);
    type_value("260");
    assert(ore_resolve(b,0).step[0].power==65);
    key(SDLK_ESCAPE,0);
    click(955,316);
    type_value("83");
    assert(ore_resolve(b,0).step[0].power==83);
    key(SDLK_z,KMOD_CTRL);
    assert(ore_resolve(b,0).step[0].power==65);
    key(SDLK_y,KMOD_CTRL);
    assert(ore_resolve(b,0).step[0].power==83);
    key(SDLK_r,0);
    click(1062,174);
    click(980,389);
    assert(ore_resolve(b,3).step[0].power==83 && ore_resolve(b,3).delivery==ORE_LINE);
    click(1114,308);
    assert(ore_resolve(b,0).step[0].power==84);
    click(1026,219);
    click(1114,308);
    assert(ore_resolve(b,0).step[0].power==84 && ore_resolve(b,3).step[0].power==85);
    click(916,726);
    assert(ore_resolve(b,3).step[2].power==85);
    click(727,728);
    assert(ore_resolve(b,3).step[1].power==85);
    click(815,728);
    click(1069,725);
    assert(!ore_resolve(b,3).step[2].kind);
    click(494,394);
    click(800,548);
    assert(ore_resolve(b,3).step[2].kind==ORE_BURN);
    click(129,577);
    click(1076,179);
    click(960,382);
    assert(ore_validate(b) && key(SDLK_F5,0)==SPELL_EDITING);
    click(100,412);
    click(1076,179);
    click(784,382);
    assert(!ore_validate(b) && b->node[3].ref[ORE_TARGET]!=b->node[0].ref[ORE_TARGET]);
    assert(b->node[3].ref[ORE_CAST]==b->node[0].ref[ORE_CAST]);
    assert(key(SDLK_F5,0)==SPELL_TEST);
    edit_book(&doc,b);
    assert(undo(&doc) && !ore_present(&doc.map.book));
    assert(redo(&doc) && ore_present(&doc.map.book));
    saved=doc.map;
    assert(save_map(dir,"AbilityTest",&saved,NULL,error));
    assert(load_map(dir,"AbilityTest",tft,&map,error));
    assert(!memcmp(&map,&saved,sizeof(map)));
    spells_open(&map.book);
    click(571,30);
    click(783,632);
    assert(ore_resolve(b,0).delivery==ORE_LINE && ore_resolve(b,3).delivery==ORE_HOMING);
    assert(key(SDLK_ESCAPE,0)==SPELL_EDITING);
    assert(click(781,317)==SPELL_DISCARD);
    spells_open(&map.book);
    assert(click(1079,29)==SPELL_APPLY);
    assert(!memcmp(b,&saved.book,sizeof(*b)));
}

int main(int argc, char **argv) {
    assert(argc==2);
    assert(!SDL_Init(SDL_INIT_VIDEO));
    SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,1184,844,32,SDL_PIXELFORMAT_ARGB8888);
    assert(surface);
    screen=SDL_CreateSoftwareRenderer(surface);
    char *root=SDL_GetBasePath();
    assert(root && screen && load_art(screen,root,argv[1]));
    SDL_SetRenderDrawBlendMode(screen,SDL_BLENDMODE_BLEND);
    exercise(argv[1],false);
    exercise(argv[1],true);
    SDL_free(root);
    SDL_DestroyRenderer(screen);
    SDL_FreeSurface(surface);
    SDL_Quit();
    puts("Ability panel input, links, draft history and map round trips passed.");
    return 0;
}
