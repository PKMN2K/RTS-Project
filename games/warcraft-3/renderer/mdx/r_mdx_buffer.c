#include "r_mdx.h"

typedef struct { uint32_t count; int first; } mdxPaletteError_t;

static uint8_t R_AddGeosetMatrixPaletteEntry(mdxGeoset_t *geoset, int matrix_id, mdxPaletteError_t *overflow) {
    if (matrix_id < 0) {
        matrix_id = 0;
    }
    FOR_LOOP(i, geoset->num_matrixPalette) {
        if (geoset->matrixPalette[i] == matrix_id) {
            return (uint8_t)i;
        }
    }
    if (geoset->num_matrixPalette >= MDX_MATRIX_PALETTE) {
        if (!overflow->count)
            overflow->first = matrix_id;
        overflow->count++;
        return 0;
    }
    geoset->matrixPalette[geoset->num_matrixPalette] = matrix_id;
    return (uint8_t)geoset->num_matrixPalette++;
}

/* Keep geoset-local palette indices while packing every stream into the shared vertex format. */
static void mdx_pack_vertices(mdxGeoset_t *geoset, vertex_t *vertices) {
    typedef uint8_t matrixGroup_t[MAX_SKIN_BONES];
    uint32_t matrixGroupCount = geoset->num_matrixGroupSizes > 0 && geoset->matrixGroupSizes && geoset->matrices
        ? (uint32_t)geoset->num_matrixGroupSizes
        : 1;
    matrixGroup_t *matrixGroups = ri.MemAlloc(sizeof(matrixGroup_t) * matrixGroupCount);
    uint32_t indexOffset = 0;
    mdxPaletteError_t overflow = {0};
    geoset->matrixPalette = ri.MemAlloc(sizeof(*geoset->matrixPalette) * MDX_MATRIX_PALETTE);
    geoset->num_matrixPalette = 0;

    FOR_LOOP(matrixGroupIndex, matrixGroupCount) {
        memset(&matrixGroups[matrixGroupIndex], 0x00, sizeof(matrixGroup_t));
        if (matrixGroupCount == 1 &&
            (!geoset->matrixGroupSizes || !geoset->matrices || geoset->num_matrixGroupSizes <= 0)) {
            matrixGroups[matrixGroupIndex][0] = R_AddGeosetMatrixPaletteEntry(geoset, 0, &overflow);
            continue;
        }
        uint32_t sourceGroupSize = geoset->matrixGroupSizes[matrixGroupIndex];
        uint32_t groupSize = MIN(sourceGroupSize, MAX_SKIN_BONES);
        if (indexOffset >= (uint32_t)geoset->num_matrices) {
            groupSize = 0;
        } else if (indexOffset + groupSize > (uint32_t)geoset->num_matrices) {
            groupSize = (uint32_t)geoset->num_matrices - indexOffset;
        }
        FOR_LOOP(matrixIndex, groupSize) {
            int matrix_id = geoset->matrices[indexOffset + matrixIndex];
            matrixGroups[matrixGroupIndex][matrixIndex] = R_AddGeosetMatrixPaletteEntry(geoset, matrix_id, &overflow);
        }
        /* Top-four filtering consumes four matrices but the next group still
           starts after the complete file-shaped group. */
        indexOffset += sourceGroupSize;
    }
    if (overflow.count) {
        fprintf(stderr,
                "MDX geoset uses more than %d unique matrices; %u matrix refs fell back to palette slot 0 (first node %d)\n",
                MDX_MATRIX_PALETTE,
                overflow.count,
                overflow.first);
    }

    FOR_LOOP(vertex, geoset->num_vertices) {
        vertices[vertex].position = geoset->vertices[vertex];
        vertices[vertex].normal = geoset->normals[vertex];
        vertices[vertex].texcoord = geoset->texcoord[vertex];
        vertices[vertex].color = COLOR32_WHITE;
        uint32_t matrixGroupIndex = 0;
        uint32_t matrixGroupSize = 1;
        uint8_t leftover = 0xff;
        uint8_t leftoversize = 1;
        if (geoset->vertexGroups && geoset->matrixGroupSizes && geoset->num_matrixGroupSizes > 0) {
            matrixGroupIndex = (uint8_t)geoset->vertexGroups[vertex];
            if (matrixGroupIndex >= matrixGroupCount) {
                matrixGroupIndex = matrixGroupCount - 1;
            }
            matrixGroupSize = MAX(1, geoset->matrixGroupSizes[matrixGroupIndex]);
            if (matrixGroupSize > MAX_SKIN_BONES) {
                matrixGroupSize = MAX_SKIN_BONES;
            }
            if (matrixGroupSize > geoset->num_matrices) {
                matrixGroupSize = geoset->num_matrices;
            }
            leftoversize = matrixGroupSize;
        }
        uint8_t *matrixGroup = matrixGroups[matrixGroupIndex];
        /* Distribute equal weights across all bones in the group, then keep
           the top 4 by weight (descending) and renormalize to sum=255. */
        uint8_t rawSkin[MAX_SKIN_BONES] = {0};
        uint8_t rawWeight[MAX_SKIN_BONES] = {0};
        memcpy(rawSkin, matrixGroup, MAX_SKIN_BONES);
        if (matrixGroupCount == 1 && matrixGroup[0] == 0) {
            rawWeight[0] = 255;
        } else {
            FOR_LOOP(matrixIndex, matrixGroupSize) {
                uint8_t value = (float)leftover / (float)leftoversize;
                rawWeight[matrixIndex] = value;
                leftover = MAX(0, leftover - value);
                leftoversize = MAX(1, leftoversize - 1);
            }
        }
        /* Insertion-sort top 4 (weight desc) into the 4-slot skin/boneWeight. */
        memset(vertices[vertex].skin, 0, 4);
        memset(vertices[vertex].boneWeight, 0, 4);
        FOR_LOOP(i, MAX_SKIN_BONES) {
            if (!rawWeight[i]) continue;
            FOR_LOOP(j, 4) {
                if (rawWeight[i] > vertices[vertex].boneWeight[j]) {
                    /* Shift lower entries down, dropping slot 3. */
                    for (int k = 3; k > (int)j; k--) {
                        vertices[vertex].skin[k] = vertices[vertex].skin[k - 1];
                        vertices[vertex].boneWeight[k] = vertices[vertex].boneWeight[k - 1];
                    }
                    vertices[vertex].skin[j] = rawSkin[i];
                    vertices[vertex].boneWeight[j] = rawWeight[i];
                    break;
                }
            }
        }
        /* Renormalize top-4 weights to sum=255. */
        uint32_t wsum = 0;
        FOR_LOOP(j, 4) wsum += vertices[vertex].boneWeight[j];
        if (wsum && wsum != 255) {
            uint32_t acc = 0;
            FOR_LOOP(j, 4) {
                uint32_t w = vertices[vertex].boneWeight[j] * 255 / wsum;
                vertices[vertex].boneWeight[j] = (uint8_t)w;
                acc += w;
            }
            /* Fix rounding remainder in the highest-weight slot. */
            if (acc < 255) vertices[vertex].boneWeight[0] += (uint8_t)(255 - acc);
        }
    }
    ri.MemFree(matrixGroups);
}

/* Primary UVs stay in the shared packed vertex format; secondary channels occupy a compact separate stream. */
void MDX_PackModelGeometry(mdxModel_t *model, vertex_t *vertices, uint16_t *indices) {
    uint32_t base = 0, elems = 0;
    FOR_EACH_LIST(mdxGeoset_t, geo, model->geosets) {
        mdx_pack_vertices(geo, vertices + base);
        memcpy(indices + elems, geo->triangles, geo->num_triangles * sizeof(*indices));
        geo->indexofs = elems * sizeof(*indices);
        elems += geo->num_triangles; base += geo->num_vertices;
    }
}

/* Build index-only levels once at registration. Keep each authored vertex,
 * bone palette, material and UV stream intact. A vertex may collapse onto an
 * existing neighbour only when its entire incident fan is safe to retriangulate. */
enum { MDX_LOD_MIN_TRIS = 1200, MDX_LOD_MAX_FAN = 32, MDX_LOD_PASSES = 6 };
typedef struct {
    int head;
    uint16_t to;
    bool locked;
} mdxLodVertex_t;

typedef struct {
    uint16_t *indices;
    int *next;
    mdxLodVertex_t *vertices;
} mdxLodMesh_t;

static uint16_t mdx_corner(mdxLodMesh_t const *mesh, int i, int step) {
    return mesh->indices[i - i%3 + (i%3 + step)%3];
}

/* The ring must close in winding order. Open edges include split UVs and
 * hard normals. A bow tie has multiple cycles and must also stay intact. */
static int mdx_ring(mdxLodMesh_t const *m, uint16_t v, uint16_t *ring) {
    uint16_t end[MDX_LOD_MAX_FAN];
    int n = 0;
    for (int i=m->vertices[v].head; i>=0; i=m->next[i]) {
        if (n==MDX_LOD_MAX_FAN) return 0;
        ring[n]=mdx_corner(m,i,1);
        end[n++]=mdx_corner(m,i,2);
    }
    if (n<4) return 0;
    for (int i=1; i<n; i++) {
        if (end[i-1]==ring[0]) return 0;
        int j=i;
        while (j<n && ring[j]!=end[i-1]) j++;
        if (j==n) return 0;
        uint16_t a=ring[i], b=end[i];
        ring[i]=ring[j]; end[i]=end[j];
        ring[j]=a; end[j]=b;
    }
    return end[n-1]==ring[0] ? n : 0;
}

static float mdx_uv_area(vec2_t const *uv, int a, int b, int c) {
    return (uv[b].x-uv[a].x)*(uv[c].y-uv[a].y) - (uv[b].y-uv[a].y)*(uv[c].x-uv[a].x);
}

static bool mdx_lod_edge(mdxLodMesh_t const *m, mdxGeoset_t const *g, uint16_t v,
                         uint16_t const *ring, int n, int target) {
    int to=ring[target];
    /* Only the two opposite vertices of the disappearing faces may be shared. */
    int degree=0;
    for (int i=m->vertices[to].head; i>=0; i=m->next[i]) {
        if (++degree>MDX_LOD_MAX_FAN) return false;
        for (int k=2; k<n-1; k++) {
            int other=ring[(target+k)%n];
            if (other==mdx_corner(m,i,1) || other==mdx_corner(m,i,2)) return false;
        }
    }
    for (int k=0; k<n; k++) {
        int a=ring[k], b=ring[(k+1)%n];
        if (a==to || b==to) continue;
        vec3_t const *p=g->vertices;
        vec3_t edge=Vector3_sub(&p[b],&p[a]);
        vec3_t before=Vector3_sub(&p[v],&p[a]), after=Vector3_sub(&p[to],&p[a]);
        vec3_t old=Vector3_cross(&edge,&before), now=Vector3_cross(&edge,&after);
        float dot=Vector3_dot(&old,&now);
        if (!(dot>0 && dot*dot>=0.75f*Vector3_dot(&old,&old)*Vector3_dot(&now,&now))) return false;
        FOR_LOOP(channel, MAX(1,g->num_texcoordChannels)) {
            vec2_t const *uv=g->texcoord+channel*g->num_vertices;
            float orig=mdx_uv_area(uv,v,a,b), area=mdx_uv_area(uv,to,a,b);
            if (fabsf(orig)>1e-10f && (orig*area<=0 || fabsf(area)>4*fabsf(orig))) return false;
        }
    }
    return true;
}

/* Independent edge collapses. Lock the one-ring for this pass so each
 * surviving triangle has at most one displaced corner. */
static int mdx_lod_pass(mdxLodMesh_t *m, mdxGeoset_t const *g, int count, int goal, float limit) {
    mdxLodVertex_t *v=m->vertices;
    for (int i=0; i<g->num_vertices; i++) v[i]=(mdxLodVertex_t){.head=-1,.to=(uint16_t)i};
    for (int i=0; i<count; i++) {
        int id=m->indices[i];
        m->next[i]=v[id].head;
        v[id].head=i;
    }
    int left=count;
    for (int i=0; i<g->num_vertices && left>goal; i++) {
        if (v[i].locked || v[i].head<0) continue;
        uint16_t ring[MDX_LOD_MAX_FAN];
        int n=mdx_ring(m,i,ring), best=-1;
        float min_cost=limit*limit;
        for (int k=0; k<n; k++) {
            int j=ring[k];
            if (v[j].locked || (g->vertexGroups && g->vertexGroups[i]!=g->vertexGroups[j])) continue;
            vec3_t delta=Vector3_sub(g->vertices+i,g->vertices+j);
            float cost=Vector3_dot(&delta,&delta);
            if (!(cost<min_cost && Vector3_dot(g->normals+i,g->normals+j)>0.90f)) continue;
            if (!mdx_lod_edge(m,g,i,ring,n,k)) continue;
            min_cost=cost; best=j;
        }
        if (best<0) continue;
        v[i].to=best; v[i].locked=true;
        for (int k=0; k<n; k++) v[ring[k]].locked=true;
        left-=6;
    }
    if (left==count) return count;
    int out=0;
    for (int i=0; i<count; i+=3) {
        uint16_t a=v[m->indices[i]].to, b=v[m->indices[i+1]].to, c=v[m->indices[i+2]].to;
        if (a==b || b==c || c==a) continue;
        m->indices[out++]=a; m->indices[out++]=b; m->indices[out++]=c;
    }
    return out;
}

typedef struct {
    uint16_t *data;
    uint32_t used, capacity;
} mdxIndexBuffer_t;

static void mdx_append_lods(mdxGeoset_t *g, mdxIndexBuffer_t *buffer, bool stats) {
    int count=g->num_triangles;
    if (count<3*MDX_LOD_MIN_TRIS || count%3 || g->num_vertices<3 || g->num_vertices>65536 ||
        g->num_normals!=g->num_vertices || g->num_texcoord!=g->num_vertices ||
        (g->vertexGroups && g->num_vertexGroups!=g->num_vertices)) return;
    vec3_t lo=*g->vertices, hi=lo;
    for (int i=1; i<g->num_vertices; i++) {
        vec3_t p=g->vertices[i];
        lo.x=MIN(lo.x,p.x); lo.y=MIN(lo.y,p.y); lo.z=MIN(lo.z,p.z);
        hi.x=MAX(hi.x,p.x); hi.y=MAX(hi.y,p.y); hi.z=MAX(hi.z,p.z);
    }
    float span=MAX(hi.x-lo.x,MAX(hi.y-lo.y,hi.z-lo.z));
    if (!(span>0 && isfinite(span))) return;
    for (int i=0; i<count; i++) if (g->triangles[i]>=g->num_vertices) return;
    mdxLodMesh_t m={
        .vertices=ri.MemAlloc(sizeof(*m.vertices)*g->num_vertices),
        .indices=ri.MemAlloc(sizeof(*m.indices)*count),
        .next=ri.MemAlloc(sizeof(*m.next)*count)
    };
    memcpy(m.indices,g->triangles,sizeof(*m.indices)*count);
    int previous=count;
    FOR_LOOP(level,2) {
        int goal=g->num_triangles/(level ? 4:2);
        float limit=span*(level ? 0.075f:0.045f);
        for (int pass=0; pass<MDX_LOD_PASSES && count>goal; pass++) {
            int reduced=mdx_lod_pass(&m,g,count,goal,limit);
            if (reduced==count) break;
            count=reduced;
        }
        if (!count || count>previous-previous/10) continue;
        if (buffer->used+count>buffer->capacity) {
            buffer->capacity=MAX(buffer->used+count,buffer->capacity+buffer->capacity/2);
            uint16_t *grown=ri.MemAlloc(sizeof(*grown)*buffer->capacity);
            memcpy(grown,buffer->data,buffer->used*sizeof(*grown));
            ri.MemFree(buffer->data);
            buffer->data=grown;
        }
        g->lod_span=span;
        g->lod[level]=(drawElements_t){.count=count,.offset=buffer->used*sizeof(*buffer->data)};
        memcpy(buffer->data+buffer->used,m.indices,count*sizeof(*m.indices));
        buffer->used+=count;
        previous=count;
    }
    if (stats) fprintf(stderr,"[MDX_LOD] triangles full=%d medium=%u far=%u\n",
                       g->num_triangles/3,g->lod[0].count/3,g->lod[1].count/3);
    ri.MemFree(m.next); ri.MemFree(m.indices); ri.MemFree(m.vertices);
}

/* Build compact model-owned GPU storage after all geoset blocks have been parsed. */
void MDX_BuildBuffers(mdxModel_t *model) {
    static const struct { GLuint attr; GLint size; GLenum type; GLboolean norm; size_t ofs; } attrs[] = {
        { attrib_position, 3, GL_FLOAT, GL_FALSE, offsetof(vertex_t, position) },
        { attrib_texcoord, 2, GL_FLOAT, GL_FALSE, offsetof(vertex_t, texcoord) },
        { attrib_normal, 3, GL_FLOAT, GL_FALSE, offsetof(vertex_t, normal) },
        { attrib_color, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(vertex_t, color) },
        { attrib_skin1, 4, GL_UNSIGNED_BYTE, GL_FALSE, offsetof(vertex_t, skin) },
        { attrib_boneWeight1, 4, GL_UNSIGNED_BYTE, GL_TRUE, offsetof(vertex_t, boneWeight) },
    };
    uint32_t verts = 0, elems = 0, base = 0, uvcount = 0, uvbase = 0;
    FOR_EACH_LIST(mdxGeoset_t, geo, model->geosets) {
        verts += geo->num_vertices;
        elems += geo->num_triangles;
        uvcount += MAX(0, geo->num_texcoordChannels - 1) * geo->num_vertices;
    }
    if (!model->geosets) return;
    vertex_t *vertices = ri.MemAlloc(verts * sizeof(*vertices));
    uint16_t *indices = ri.MemAlloc(elems * sizeof(*indices));
    MDX_PackModelGeometry(model, vertices, indices);
    mdxIndexBuffer_t buffer={indices,elems,elems};
    if (R_CvarEnabled("r_mdx_lod","1")) {
        bool stats=ri.CvarString && atoi(ri.CvarString("r_stats","0"));
        FOR_EACH_LIST(mdxGeoset_t, geo, model->geosets)
            mdx_append_lods(geo,&buffer,stats);
    }
    indices=buffer.data;
    elems=buffer.used;
    R_Call(glGenBuffers, uvcount ? BZ_MDX_BUFFER_COUNT : BZ_MDX_UV_BUFFER, model->buffers);
    R_Call(glBindBuffer, GL_ARRAY_BUFFER, model->buffers[BZ_MDX_VERTEX_BUFFER]);
    R_Call(glBufferData, GL_ARRAY_BUFFER, verts * sizeof(*vertices), vertices, GL_STATIC_DRAW);
    if (uvcount) {
        vec2_t *uvs = ri.MemAlloc(uvcount * sizeof(*uvs));
        FOR_EACH_LIST(mdxGeoset_t, geo, model->geosets) {
            uint32_t count = MAX(0, geo->num_texcoordChannels - 1) * geo->num_vertices;
            if (count) memcpy(uvs + uvbase, geo->texcoord + geo->num_texcoord, count * sizeof(*uvs));
            uvbase += count;
        }
        R_Call(glBindBuffer, GL_ARRAY_BUFFER, model->buffers[BZ_MDX_UV_BUFFER]);
        R_Call(glBufferData, GL_ARRAY_BUFFER, uvcount * sizeof(*uvs), uvs, GL_STATIC_DRAW);
        ri.MemFree(uvs);
    }
    uvbase = 0;
    base = 0;
    FOR_EACH_LIST(mdxGeoset_t, geo, model->geosets) {
        ARRAY_COUNT(geo->vaos) = MAX(1, geo->num_texcoordChannels);
        geo->vaos = ri.MemAlloc(ARRAY_COUNT(geo->vaos) * sizeof(*geo->vaos));
        R_Call(glGenVertexArrays, ARRAY_COUNT(geo->vaos), geo->vaos);
        FOR_LOOP(channel, ARRAY_COUNT(geo->vaos)) {
            R_Call(glBindVertexArray, geo->vaos[channel]);
            R_Call(glBindBuffer, GL_ELEMENT_ARRAY_BUFFER, model->buffers[BZ_MDX_INDEX_BUFFER]);
            R_Call(glBindBuffer, GL_ARRAY_BUFFER, model->buffers[BZ_MDX_VERTEX_BUFFER]);
            FOR_LOOP(i, sizeof(attrs) / sizeof(*attrs)) {
                R_Call(glEnableVertexAttribArray, attrs[i].attr);
                R_Call(glVertexAttribPointer, attrs[i].attr, attrs[i].size, attrs[i].type, attrs[i].norm, sizeof(vertex_t), (void *)(base * sizeof(vertex_t) + attrs[i].ofs));
            }
            if (channel) {
                R_Call(glBindBuffer, GL_ARRAY_BUFFER, model->buffers[BZ_MDX_UV_BUFFER]);
                R_Call(glVertexAttribPointer, attrib_texcoord, 2, GL_FLOAT, GL_FALSE, sizeof(vec2_t), (void *)((uintptr_t)(uvbase + (channel - 1) * geo->num_vertices) * sizeof(vec2_t)));
            }
        }
        uvbase += MAX(0, geo->num_texcoordChannels - 1) * geo->num_vertices;
        base += geo->num_vertices;
    }
    /* Upload once after binding a VAO: core GL owns the element-buffer binding in the VAO. */
    R_Call(glBufferData, GL_ELEMENT_ARRAY_BUFFER, elems * sizeof(*indices), indices, GL_STATIC_DRAW);
    ri.MemFree(indices); ri.MemFree(vertices);
}
