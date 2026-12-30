#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_shader.h"
#include "games/warcraft-3/renderer/mdx/r_mdx.h"

struct render_globals tr;
refImport_t ri;
mdlx_state_t mdlx;
mat4_t node_matrices[MDX_MAX_NODES];
static uint32_t drawn[16], draw_count;
static uint32_t depth_mask_calls;

/* Keep material evaluation and submission intact; capture only the GPU boundary. */
#undef R_Call
static void TestRCall(cstring_t name) {
    if (!strcmp(name, "glDepthMask")) depth_mask_calls++;
}
#define R_Call(func, ...) TestRCall(#func)
#include "games/warcraft-3/renderer/mdx/r_mdx_geoset.c"

texture_t const *R_FindTextureByID(uint32_t id) { (void)id; return NULL; }
void R_BindTexture(texture_t const *tex, uint32_t unit) { (void)tex; (void)unit; }
void R_SetAlphaKeyState(bool enabled) { (void)enabled; }
texture_t const *R_W3CliffReplacementAt(float x, float y) { (void)x; (void)y; return NULL; }
void R_UploadShader(shaderProg_t *prog, void const *state) { (void)prog; (void)state; }
void R_StatsDraw(GLenum mode, uint32_t count, uint32_t instances) {
    (void)mode; (void)instances; T_ASSERT(draw_count < sizeof(drawn) / sizeof(*drawn)); drawn[draw_count++] = count;
}
void MDLX_GetModelKeytrackValue(mdxModel_t const *model, mdxKeyTrack_t const *track, uint32_t time, handle_t out) {
    (void)model; (void)track; (void)time; (void)out; T_ASSERT(false);
}
void MDLX_GetAnimatedColorTrackValue(mdxModel_t const *model, mdxKeyTrack_t const *track, uint32_t time, vec3_t *out) {
    (void)model; (void)track; (void)time; (void)out; T_ASSERT(false);
}
void MDLX_GetGeosetAnimationStaticColor(mdxGeosetAnim_t const *anim, vec3_t *out) { *out = anim->staticColor; }

TEST(mdx_geoset, alpha_work_classifies_opaque_tinted_blended_and_ribbons) {
    mdxMaterialLayer_t layers[2] = { { .blendMode = BLEND_MODE_NONE },
                                    { .blendMode = BLEND_MODE_ALPHAKEY } };
    mdxMaterial_t first = { .num_layers = 2, .layers = layers }, second = { 0 };
    mdxGeoset_t geoset = { 0 };
    mdxRibbonEmitter_t ribbon = { 0 };
    mdxModel_t model = { .materials = &first, .geosets = &geoset };
    renderEntity_t entity = { 0 };

    T_ASSERT(!MDLX_ModelHasAlphaWork(NULL, &model));
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, NULL));
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint = (color32_t){ .a = 0 }; /* An unset zero tint defaults white. */
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint_valid = true;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint = (color32_t){ .r = 255, .g = 255, .b = 255, .a = 255 };
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint.a = 254; /* Nearly opaque still moves layers to alpha. */
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    entity.tint_valid = false;
    entity.tint.a = 0;

    first.next = &second;
    second.layers = (mdxMaterialLayer_t[]){ { .blendMode = BLEND_MODE_ADD } };
    second.num_layers = 1;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    second.layers[0].blendMode = BLEND_MODE_MODULATE;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    second.layers[0].blendMode = BLEND_MODE_NONE;
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
    first.layers[1].blendMode = BLEND_MODE_BLEND;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    first.layers[1].blendMode = BLEND_MODE_ALPHAKEY;

    model.ribbons = &ribbon;
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    model.ribbons = NULL;
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));
}

TEST(mdx_geoset, portal_base_blends_before_additive_texture_at_same_priority) {
    /* ShimmeringPortal has filters 4, 3, 2 in this file order; the final filter-2
     * white disk must be drawn first or it hides the textured planes and cylinder. */
    BLEND_MODE modes[] = { BLEND_MODE_ADDALPHA, BLEND_MODE_ADD, BLEND_MODE_BLEND };
    mdxMaterialLayer_t layers[3]; mdxMaterial_t mats[3]; mdxGeoset_t geos[3];
    mdxTexture_t texture = {0}; modelProg_t shader = {0};
    mdxModel_t model = { .materials = mats, .geosets = geos, .textures = &texture, .num_textures = 1 };
    renderEntity_t entity = {0}; uint32_t vao = 1;
    FOR_LOOP(i, 3) {
        layers[i] = (mdxMaterialLayer_t){ .blendMode = modes[i], .staticAlpha = 1, .transformId = UINT32_MAX };
        mats[i] = (mdxMaterial_t){ .layers = &layers[i], .num_layers = 1, .next = i < 2 ? &mats[i+1] : NULL };
        geos[i] = (mdxGeoset_t){ .materialID = i, .num_triangles = i+1, .num_texcoordChannels = 1,
            .vaos = &vao, .vaos_count = 1, .next = i < 2 ? &geos[i+1] : NULL };
    }
    tr.render_phase = RENDER_PHASE_ALPHA; mdlx.shader = &shader; draw_count = 0; depth_mask_calls = 0;
    MDLX_RenderGeosets(&entity, &model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 3); T_EQ(drawn[1], 2); T_EQ(drawn[2], 1);
    T_EQ(depth_mask_calls, 7); /* Six layer-state calls plus one model-level reset. */

    /* Authored priority still dominates filter order. Equal filters keep file order. */
    mats[0].priority = -1; layers[1].blendMode = BLEND_MODE_BLEND; draw_count = 0;
    MDLX_RenderGeosets(&entity, &model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 1); T_EQ(drawn[1], 2); T_EQ(drawn[2], 3);
    /* Sort individual layers of mixed materials, rather than using one material filter. */
    mdxMaterialLayer_t mixed[2] = { layers[0], layers[2] };
    mats[0].priority = 0; mats[0].layers = mixed; mats[0].num_layers = 2;
    layers[1].blendMode = BLEND_MODE_ADD; draw_count = 0;
    MDLX_RenderGeosets(&entity, &model);
    T_EQ(draw_count, 4); T_EQ(drawn[0], 1); T_EQ(drawn[1], 3); T_EQ(drawn[2], 2); T_EQ(drawn[3], 1);

    /* Opaque layers retain their solid-pass ownership when a material also has an overlay. */
    mixed[1].blendMode = BLEND_MODE_NONE; tr.render_phase = RENDER_PHASE_SOLID; draw_count = 0;
    MDLX_RenderGeosets(&entity, &model);
    T_EQ(draw_count, 1); T_EQ(drawn[0], 1);
    tr.render_phase = RENDER_PHASE_ALPHA; draw_count = 0;
    MDLX_RenderGeosets(&entity, &model);
    T_EQ(draw_count, 3); T_EQ(drawn[0], 3); T_EQ(drawn[1], 2); T_EQ(drawn[2], 1);
    mdlx.shader = NULL;
}

TEST(mdx_geoset, projected_detail_tracks_zoom_scale_and_render_pass) {
    modelProg_t shader = {0};
    mdxMaterialLayer_t layers[] = {
        { .blendMode=BLEND_MODE_NONE, .staticAlpha=1 },
        { .blendMode=BLEND_MODE_BLEND, .staticAlpha=1 },
    };
    mdxMaterial_t mat = {.layers=layers, .num_layers=2};
    uint32_t vao=42;
    mdxGeoset_t geo = {.material=&mat, .num_triangles=24000, .vaos=&vao, .vaos_count=1,
                       .lod={{12000,48000},{6000,72000}}, .lod_span=1};
    mdxTexture_t texture={0};
    mdxModel_t model={.geosets=&geo,.materials=&mat,.textures=&texture,.num_textures=1};
    renderEntity_t entity={.scale=1};
    mdlx.shader=&shader;
    Matrix4_identity(&shader.state.model);
    Matrix4_identity(&tr.viewDef.viewProjectionMatrix);
    tr.drawableSize=(size2_t){1000,1000};
    tr.viewDef.viewport=(rect_t){0,0,1,1};
    tr.render_phase=RENDER_PHASE_SOLID;
    draw_count=0;
    MDLX_RenderGeosets(&entity,&model);
    T_EQ(draw_count,1); T_EQ(drawn[0],24000);
    tr.viewDef.viewProjectionMatrix.v[15]=5;
    MDLX_RenderGeosets(&entity,&model);
    T_EQ(drawn[1],12000);
    tr.viewDef.viewProjectionMatrix.v[15]=12;
    MDLX_RenderGeosets(&entity,&model);
    T_EQ(drawn[2],6000);
    tr.render_phase=RENDER_PHASE_ALPHA;
    MDLX_RenderGeosets(&entity,&model);
    T_EQ(drawn[3],6000);
    tr.viewDef.rdflags=RDF_USE_ENTITY_CAMERA;
    MDLX_RenderGeosets(&entity,&model);
    T_EQ(drawn[4],24000);
    tr.viewDef.rdflags=0;
    shader.state.model.v[0]=5;
    MDLX_RenderGeosets(&entity,&model);
    T_EQ(drawn[5],24000);
    T_EQ(draw_count,6);
    tr=(struct render_globals){0};
    mdlx.shader=NULL;
}

void R_GetEntityMatrix(renderEntity_t const *entity, mat4_t *matrix) {
    (void)entity; Matrix4_identity(matrix);
}

TEST(mdx_geoset, picking_uses_full_unsigned_vertex_indices) {
    uint16_t indices[]={32768,32769,32770};
    vec3_t *positions=calloc(32771,sizeof(*positions));
    positions[32769].x=1;
    positions[32770].y=1;
    mdxGeoset_t geo={.num_vertices=32771,.vertices=positions,.triangles=indices,.num_triangles=3,
        .default_bounds.box={.min={0,0,-1},.max={1,1,1}},.lod={{0,6},{0,6}}};
    mdxModel_t mesh={.geosets=&geo};
    model_t model={.mdx=&mesh};
    renderEntity_t ent={.model=&model};
    line3_t line={.a={0.25f,0.25f,2},.b={0.25f,0.25f,-2}};
    vec3_t point;
    T_ASSERT(MDLX_TraceModelMesh(&ent,&line,&point));
    T_FEQ(point.z,0,0.001f);
    free(positions);
}
