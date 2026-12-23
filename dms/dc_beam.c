#include "dc_beam.h"
#include "dc_draw.h"
#include "dc_engine.h"
#include "dc_camera.h"
#include "main.h"
#include "dc_vram_tag.h"
#include "dc_model.h"
#include <kos.h>
#include <math.h>
#include <stdio.h>
#include <stdalign.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>

#define BEAMS    4
#define SIDES    32             /* round a cone */
#define PAST     0.15f          /* a cone starts this far past the sheet */
#define GLOW     256            /* the light across a beam: a picture this wide */
#define GLOW_AT  0.1f           /* drawn this far past the sheet */
#define GLOW_OVER 5.0f          /* its square this many times the light's: the whole view */

typedef struct {
    shz_vec3_t from, dir;
    float half, length;
} Beam;

typedef struct {
    shz_vec3_t from, dir;
    float r0, half, start, length, strength;
    uint32_t rgb;
} Shaft;

/* This frame's: what dc_beam_dark() and dc_beam() said, drawn at the flush */
static struct {
    DCCamera cam;
    float dark, near;
    int n;
    Beam b[BEAMS];
    DCCamera shaft_cam;
    int shafts;
    uint32_t shaft_frame;       /* the frame they are for */
    Shaft s[BEAMS];
} g;

static float clampf(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
static shz_vec3_t add(shz_vec3_t a, shz_vec3_t b) { return shz_vec3_init(a.x + b.x, a.y + b.y, a.z + b.z); }
static shz_vec3_t scale(shz_vec3_t a, float k) { return shz_vec3_init(a.x * k, a.y * k, a.z * k); }
static shz_vec3_t cross(shz_vec3_t a, shz_vec3_t b) {
    return shz_vec3_init(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static shz_vec3_t unit(shz_vec3_t a) {
    float l = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
    return l > 1e-6f ? scale(a, 1.0f / l) : a;
}

/* A world point on the screen (x, y, 1/w), with the camera's matrix loaded
 * as dc_model_draw_volume has it. False behind the near plane. */
static bool project(const DCCamera* cam, shz_vec3_t p, float* out) {
    shz_vec4_t t = shz_vec4_swizzle(shz_xmtrx_transform_vec4(
        shz_vec4_init(p.x - cam->pos.x, p.y - cam->pos.y, -(p.z - cam->pos.z), 1.0f)), 1, 2, 3, 0);
    if (t.w < NEAR_Z) return false;
    float inv_w = shz_invf_fsrra(t.w);
    out[0] = t.x * inv_w;
    out[1] = t.y * inv_w;
    out[2] = inv_w;
    return true;
}

/* One modifier triangle: 64 bytes, two goes at the store queue */
static void volume_tri(pvr_dr_state_t* dr, const float* p) {
    uint32_t* w = (uint32_t*)pvr_dr_target(*dr);
    w[0] = PVR_CMD_VERTEX_EOL;
    for (int i = 0; i < 7; i++) ((float*)w)[1 + i] = p[i];
    pvr_dr_commit(w);
    w = (uint32_t*)pvr_dr_target(*dr);
    ((float*)w)[0] = p[7]; ((float*)w)[1] = p[8];
    for (int i = 2; i < 8; i++) w[i] = 0;
    pvr_dr_commit(w);
}

#define MOST_TRIS (1 + BEAMS * (2 * SIDES + 2 * (SIDES - 2)))

static float g_tris[MOST_TRIS][9];
static int g_ntris;

static void tri(const DCCamera* cam, shz_vec3_t a, shz_vec3_t b, shz_vec3_t c) {
    float* t = g_tris[g_ntris];
    /* One across the near plane is left out: rare, a beam goes the way the
     * camera looks */
    if (!project(cam, a, t) || !project(cam, b, t + 3) || !project(cam, c, t + 6)) return;
    g_ntris++;
}

static pvr_ptr_t g_glow;      /* the light's picture (glow_make) */

static void beam_draw(void* user) {
    (void)user;
    /* With the light's picture over the whole view, that is the dark too:
     * the volume's hard edge would only show against its soft one */
    if (g.n && g_glow) return;
    const DCCamera* cam = &g.cam;
    shz_xmtrx_load_4x4((shz_mat4x4_t*)dc_camera_get_pv(cam));
    g_ntris = 0;

    /* The sheet: wider than the view, just in front of the camera */
    shz_sincos_t y = shz_sincosf(cam->yaw), p = shz_sincosf(cam->pitch);
    shz_vec3_t f = shz_vec3_init(y.sin * p.cos, -p.sin, y.cos * p.cos);
    shz_vec3_t r = shz_vec3_init(-y.cos, 0.0f, y.sin);
    shz_vec3_t u = unit(cross(f, r));
    shz_vec3_t c = add(cam->pos, scale(f, g.near));
    /* One triangle, not two: where two meet, a line of pixels can be
     * counted twice and come out the wrong side */
    float k = g.near * 4.0f;
    tri(cam, add(c, add(scale(r, -2.0f * k), scale(u, -k))), add(c, add(scale(r, 2.0f * k), scale(u, -k))),
        add(c, scale(u, 2.0f * k)));

    /* Each cone, closed at both ends */
    for (int i = 0; i < g.n; i++) {
        const Beam* b = &g.b[i];
        shz_vec3_t d = b->dir;
        shz_vec3_t bu = unit(cross(d, fabsf(d.y) < 0.9f ? shz_vec3_init(0, 1, 0) : shz_vec3_init(1, 0, 0)));
        shz_vec3_t bv = cross(d, bu);
        /* Its flat sides outside the light's round rim, not across it */
        float t = tanf(b->half) / cosf(3.14159265f / SIDES);
        float start = g.near + PAST;
        shz_vec3_t near = add(b->from, scale(d, start)), far = add(b->from, scale(d, b->length));
        float r0 = start * t, r1 = b->length * t;
        shz_vec3_t ring0[SIDES], ring1[SIDES];
        for (int s = 0; s < SIDES; s++) {
            shz_sincos_t a = shz_sincosf(6.2831853f * s / SIDES);
            shz_vec3_t o = add(scale(bu, a.cos), scale(bv, a.sin));
            ring0[s] = add(near, scale(o, r0));
            ring1[s] = add(far, scale(o, r1));
        }
        for (int s = 0; s < SIDES; s++) {
            int s1 = (s + 1) % SIDES;
            tri(cam, ring0[s], ring1[s], ring1[s1]);
            tri(cam, ring0[s], ring1[s1], ring0[s1]);
        }
        for (int s = 1; s + 1 < SIDES; s++) {
            tri(cam, ring0[0], ring0[s], ring0[s + 1]);
            tri(cam, ring1[0], ring1[s + 1], ring1[s]);
        }
    }
    if (!g_ntris) return;

    /* Not while the chip draws the frame before (the manual: FPU_SHAD_SCALE
     * "must not be rewritten while drawing"), so only on a change, after it */
    static float scale_set = -1.0f;
    if (g.dark != scale_set) {
        pvr_wait_render_done();
        pvr_set_shadow_scale(true, g.dark);
        scale_set = g.dark;
    }
    pvr_dr_state_t* dr = dc_dr_state();
    alignas(32) pvr_poly_hdr_t hdr;
    /* All one volume: the last triangle closes it, under its own header */
    if (g_ntris > 1) {
        pvr_mod_compile((pvr_mod_hdr_t*)&hdr, PVR_LIST_OP_MOD, PVR_MODIFIER_OTHER_POLY, PVR_CULLING_NONE);
        dc_sq_copy32(pvr_dr_target(*dr), &hdr);
    }
    for (int i = 0; i < g_ntris; i++) {
        if (i == g_ntris - 1) {
            pvr_mod_compile((pvr_mod_hdr_t*)&hdr, PVR_LIST_OP_MOD, PVR_MODIFIER_INCLUDE_LAST_POLY,
                            PVR_CULLING_NONE);
            dc_sq_copy32(pvr_dr_target(*dr), &hdr);
        }
        volume_tri(dr, g_tris[i]);
    }
}

/* ================================================================
 * The light across a beam: a picture multiplied over what the beam falls on
 * (twice it, so it can brighten: 0.5 leaves it as it is), on a square
 * across the beam just past the sheet. Its middle is a hot spot up to twice
 * as bright, falling off softly to the darkness outside at its rim, with
 * the faint bright ring a torch's reflector throws. Seen from the beam's
 * start, a cone's edge lands on the same circle at every distance, so from
 * the camera the picture's rim is where the volume's edge is: no seam.
 * ================================================================ */

static alignas(32) pvr_poly_hdr_t g_glow_hdr;
static float g_glow_dark = -1.0f;   /* the darkness it was made for */

static uint16_t rgb565(float r, float g, float b) {
    int ir = (int)(clampf(r) * 31.0f + 0.5f), ig = (int)(clampf(g) * 63.0f + 0.5f),
        ib = (int)(clampf(b) * 31.0f + 0.5f);
    return (uint16_t)((ir << 11) | (ig << 5) | ib);
}

static bool glow_make(float dark) {
    if (g_glow && dark == g_glow_dark) return true;
    if (!g_glow) {
        DC_VRAM_TAG_TEX("beam light", GLOW, GLOW, "RGB565");
        g_glow = pvr_mem_malloc(GLOW * GLOW * 2);
        if (!g_glow) {
            printf("dc_beam: no VRAM for the light, a flat beam\n");
            g_glow_dark = dark;
            return false;
        }
        pvr_poly_cxt_t cxt;
        pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_RGB565 | PVR_TXRFMT_NONTWIDDLED,
                         GLOW, GLOW, g_glow, PVR_FILTER_BILINEAR);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.txr.env = PVR_TXRENV_MODULATE;
        cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
        /* src * dst + dst * src: the frame times twice the picture */
        cxt.blend.src = PVR_BLEND_DESTCOLOR;
        cxt.blend.dst = PVR_BLEND_DESTCOLOR;
        /* Only on what is behind it: not the gun, nearer than the sheet */
        cxt.depth.comparison = PVR_DEPTHCMP_GREATER;
        cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
        pvr_poly_compile(&g_glow_hdr, &cxt);
    }
    g_glow_dark = dark;

    /* Made once, so out of RAM only while it is */
    uint16_t* px = memalign(32, GLOW * GLOW * 2);
    if (!px) return false;
    for (int y = 0; y < GLOW; y++)
        for (int x = 0; x < GLOW; x++) {
            float fx = (x + 0.5f) / (GLOW / 2) - 1.0f, fy = (y + 0.5f) / (GLOW / 2) - 1.0f;
            float d = sqrtf(fx * fx + fy * fy);
            /* Outside: the dark, as far as the picture is stretched */
            float f = 0.0f, hot = 0.0f;
            if (d < 1.0f) {
                /* The body: one smooth fall from the middle to the dark by
                 * the rim, flat at both ends: no knee in it, which the eye
                 * takes for a line round the light */
                float s = clampf(d / 0.97f), u = s * s;
                float body = 1.0f - u * u * (3.0f - 2.0f * u);
                /* A hot spot the reflector focuses, whiter than the rest */
                hot = expf(-d * d * 12.0f);
                /* Faint rings round it, a reflector's, and a darker band
                 * just outside the hot spot */
                float ring = 0.025f * expf(-(d - 0.55f) * (d - 0.55f) * 300.0f)
                           - 0.02f * expf(-(d - 0.33f) * (d - 0.33f) * 200.0f);
                /* Streaks out from the middle, faint, gone by the rim */
                float a = atan2f(fy, fx);
                float streak = 0.05f * d * (1.0f - d) * sinf(a * 7.0f) * sinf(a * 11.0f + 1.3f);
                f = 0.8f * body + 0.2f * hot + (ring + streak) * body * 4.0f;
                if (f < 0.0f) f = 0.0f;
                if (f > 1.0f) f = 1.0f;
            }
            /* What it adds over the dark: white in the hot spot, warmer out
             * from it (the dark itself left grey, so the rim is outside's
             * in each colour) */
            float ex = (2.0f - dark) * f;
            float warm = 1.0f - hot;
            float r = dark + ex, gg = dark + ex * (1.0f - 0.07f * warm),
                  bb = dark + ex * (1.0f - 0.22f * warm);
            /* A pixel's own fraction of a step (5 bits are coarse): no bands
             * round the light, only where it adds anything */
            float dith = 0.0f;
            if (ex > 0.02f) {
                uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u;
                h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
                dith = ((float)(h & 1023) / 1023.0f - 0.5f) * (2.0f / 31.0f);
            }
            px[y * GLOW + x] = rgb565(r * 0.5f + dith, gg * 0.5f + dith * 0.5f, bb * 0.5f + dith);
        }
    pvr_txr_load(px, g_glow, GLOW * GLOW * 2);
    free(px);
    return true;
}

/* ================================================================
 * The light laid on the world (dc_beam_onto): the beam's triangles, cut
 * small enough that the picture, worked out at the corners, is near right
 * across them (the PVR's mapping is the camera's, not the lamp's). Drawn
 * twice the picture over the frame as above; each corner's colour is how
 * lit it is (facing the lamp, near it) and its offset colour the darkness
 * for the rest, so an unlit corner comes out as dark as outside the beam:
 * picture * lit + dark * (1 - lit).
 * ================================================================ */

#define SOURCE_MAX 1024         /* the world's triangles in a beam */
#define CELL_MAX   256          /* triangles in one grid cell */
#define SEEN_SIZE  4096         /* cells and triangles looked at, a beam */
#define LIGHT_MAX  1400         /* what they are cut into, drawn */

static ColWorld* g_col;
static alignas(32) pvr_poly_hdr_t g_light_hdr;
static bool g_light_hdr_made;

void dc_beam_onto(ColWorld* col) { g_col = col; }

typedef struct {
    const Beam* b;
    const DCCamera* cam;
    shz_vec3_t bu, bv, n;
    float t, dark;
    pvr_dr_state_t* dr;
    int left;
} Lay;

static float dot3(shz_vec3_t a, shz_vec3_t b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static shz_vec3_t sub(shz_vec3_t a, shz_vec3_t b) { return shz_vec3_init(a.x - b.x, a.y - b.y, a.z - b.z); }
static shz_vec3_t mid(shz_vec3_t a, shz_vec3_t b) {
    return shz_vec3_init((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f);
}
static uint32_t grey(float v) {
    uint32_t c = (uint32_t)(clampf(v) * 255.0f);
    return 0xFF000000u | (c << 16) | (c << 8) | c;
}

/* One corner: on the screen, where in the picture, how lit. False behind
 * the near plane. */
static bool lay_corner(const Lay* L, shz_vec3_t p, pvr_vertex_t* v) {
    float s[3];
    if (!project(L->cam, p, s)) return false;
    shz_vec3_t o = sub(p, L->b->from);
    float lz = dot3(o, L->b->dir);
    float z = lz > 0.05f ? lz : 0.05f;
    float k = 0.5f / (z * L->t);
    v->x = s[0]; v->y = s[1];
    v->z = s[2] * 1.0005f;                  /* on what it lights, just in front */
    v->u = 0.5f + dot3(o, L->bu) * k;
    v->v = 0.5f + dot3(o, L->bv) * k;
    float d = sqrtf(dot3(o, o));
    float face = d > 1e-4f ? -dot3(L->n, o) / d : 0.0f;
    /* A floor the light skims still takes it, as a road a headlight: the
     * pool reaches far along it */
    float lit = (face > 0.0f ? 0.5f + 0.5f * face : 0.0f) * clampf(1.4f - d / L->b->length);
    if (lz <= 0.0f) lit = 0.0f;
    v->argb = grey(lit);
    v->oargb = grey(L->dark * 0.5f * (1.0f - lit));
    return true;
}

static void lay_tri(Lay* L, shz_vec3_t a, shz_vec3_t b, shz_vec3_t c, int depth) {
    if (L->left <= 0) return;
    /* Not in the beam at all: every corner past the same side. Before any
     * cutting, or the floor round your feet uses up the lot. */
    shz_vec3_t p[3] = { a, b, c };
    int out[5] = { 0 };
    for (int i = 0; i < 3; i++) {
        shz_vec3_t o = sub(p[i], L->b->from);
        float lz = dot3(o, L->b->dir), r = lz * L->t * 1.05f;
        float lx = dot3(o, L->bu), ly = dot3(o, L->bv);
        out[0] += lx > r; out[1] += -lx > r; out[2] += ly > r; out[3] += -ly > r;
        out[4] += lz < 0.0f || lz > L->b->length;
    }
    for (int i = 0; i < 5; i++) if (out[i] == 3) return;

    /* Cut in two across its longest side until small for how near it is:
     * the picture changes fastest close to the lamp */
    float ab = dot3(sub(b, a), sub(b, a)), bc = dot3(sub(c, b), sub(c, b)), ca = dot3(sub(a, c), sub(a, c));
    float longest = ab > bc ? (ab > ca ? ab : ca) : (bc > ca ? bc : ca);
    float near = dot3(sub(a, L->b->from), L->b->dir);
    float nb = dot3(sub(b, L->b->from), L->b->dir), nc = dot3(sub(c, L->b->from), L->b->dir);
    if (nb < near) near = nb;
    if (nc < near) near = nc;
    float most = near < 3.0f ? 0.5f : near < 8.0f ? 1.0f : 2.0f;
    if (longest > most * most && depth < 7) {
        if (longest == ab) { shz_vec3_t m = mid(a, b); lay_tri(L, a, m, c, depth + 1); lay_tri(L, m, b, c, depth + 1); }
        else if (longest == bc) { shz_vec3_t m = mid(b, c); lay_tri(L, a, b, m, depth + 1); lay_tri(L, a, m, c, depth + 1); }
        else { shz_vec3_t m = mid(c, a); lay_tri(L, a, b, m, depth + 1); lay_tri(L, m, b, c, depth + 1); }
        return;
    }
    alignas(32) pvr_vertex_t v[3];
    for (int i = 0; i < 3; i++) if (!lay_corner(L, p[i], &v[i])) return;
    for (int i = 0; i < 3; i++) {
        pvr_vertex_t* w = (pvr_vertex_t*)pvr_dr_target(*L->dr);
        *w = v[i];
        w->flags = i == 2 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        pvr_dr_commit(w);
    }
    L->left--;
}

/* The same triangle found twice (it is in every cell it touches) would be
 * lit twice: a small table of the ones seen. Also of the cells. */
static bool seen_before(uint32_t* table, int size, const ColTri* t) {
    uint32_t h = 2166136261u, w[9];
    memcpy(w, t, sizeof w);         /* not through a pointer: the floats are floats */
    for (int i = 0; i < 9; i++) h = (h ^ w[i]) * 16777619u;
    if (!h) h = 1;
    for (int i = 0; i < size; i++) {
        uint32_t* slot = &table[(h + i) & (size - 1)];
        if (*slot == h) return true;
        if (!*slot) { *slot = h; return false; }
    }
    return true;
}

static void light_draw(void* user) {
    (void)user;
    const DCCamera* cam = &g.cam;
    if (!g.n || !g_glow || !g_col) return;
    if (!g_light_hdr_made) {
        pvr_poly_cxt_t cxt;
        pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_RGB565 | PVR_TXRFMT_NONTWIDDLED,
                         GLOW, GLOW, g_glow, PVR_FILTER_BILINEAR);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.gen.shading = PVR_SHADE_GOURAUD;
        cxt.gen.specular = PVR_SPECULAR_ENABLE;     /* the offset colour: the dark */
        cxt.txr.env = PVR_TXRENV_MODULATE;
        cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
        cxt.blend.src = PVR_BLEND_DESTCOLOR;
        cxt.blend.dst = PVR_BLEND_DESTCOLOR;
        cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
        pvr_poly_compile(&g_light_hdr, &cxt);
        g_light_hdr_made = true;
    }
    shz_xmtrx_load_4x4((shz_mat4x4_t*)dc_camera_get_pv(cam));
    pvr_dr_state_t* dr = dc_dr_state();
    dc_send_hdr(dr, &g_light_hdr);

    static ColTri tris[SOURCE_MAX], got[CELL_MAX];
    static uint32_t table[SEEN_SIZE], cells[SEEN_SIZE];
    Lay L = { .cam = cam, .dark = g.dark, .dr = dr, .left = LIGHT_MAX };
    for (int i = 0; i < g.n; i++) {
        const Beam* b = &g.b[i];
        L.b = b;
        L.t = tanf(b->half);
        L.bu = unit(cross(b->dir, fabsf(b->dir.y) < 0.9f ? shz_vec3_init(0, 1, 0) : shz_vec3_init(1, 0, 0)));
        L.bv = cross(b->dir, L.bu);

        /* The world's triangles in it: along it a cell at a time, the
         * grid's cells across it there, nearest first so that if there are
         * too many it is the far ones left out */
        memset(table, 0, sizeof table);
        memset(cells, 0, sizeof cells);
        int n = 0;
        ColWorld* w = g_col;
        for (float s = 0.0f; s < b->length && n < SOURCE_MAX; s += w->cell_size) {
            shz_vec3_t at = add(b->from, scale(b->dir, s));
            float r = s * L.t + w->cell_size;
            int x0, x1, z0, z1;
            col_cell_at(w, at.x - r, at.z - r, &x0, &z0);
            col_cell_at(w, at.x + r, at.z + r, &x1, &z1);
            for (int gz = z0; gz <= z1 && n < SOURCE_MAX; gz++)
                for (int gx = x0; gx <= x1 && n < SOURCE_MAX; gx++) {
                    ColTri key = { .v0 = shz_vec3_init((float)gx, (float)gz, 0.0f) };
                    if (seen_before(cells, SEEN_SIZE, &key)) continue;
                    int k = col_cell_tris(w, gx, gz, got, CELL_MAX);
                    for (int i = 0; i < k && n < SOURCE_MAX; i++) {
                        if (!seen_before(table, SEEN_SIZE, &got[i])) tris[n++] = got[i];
                    }
                }
        }

        for (int j = 0; j < n; j++) {
            const ColTri* t = &tris[j];
            shz_vec3_t a = t->v0, bb = add(t->v0, t->edge1), c = add(t->v0, t->edge2);
            /* Its face towards the camera (the lamp is with it): a wall's
             * back, seen through nothing, is not lit from in front */
            L.n = unit(cross(t->edge1, t->edge2));
            if (dot3(L.n, sub(cam->pos, a)) < 0.0f) L.n = scale(L.n, -1.0f);
            lay_tri(&L, a, bb, c, 0);
        }
    }
}

static void glow_draw(void* user) {
    (void)user;
    const DCCamera* cam = &g.cam;
    if (!g.n || !g_glow) return;
    pvr_dr_state_t* dr = dc_dr_state();
    dc_send_hdr(dr, &g_glow_hdr);
    shz_xmtrx_load_4x4((shz_mat4x4_t*)dc_camera_get_pv(cam));
    shz_xmtrx_translate(-cam->pos.x, -cam->pos.y, cam->pos.z);
    /* One triangle round the square, the last corner twice: a square's
     * two would meet along a seam across the view */
    static const float corner[4][2] = { { -1, -1 }, { 3, -1 }, { -1, 3 }, { -1, 3 } };
    alignas(32) DMSVertex q[BEAMS * 4];
    for (int i = 0; i < g.n; i++) {
        const Beam* b = &g.b[i];
        shz_vec3_t d = b->dir;
        shz_vec3_t bu = unit(cross(d, fabsf(d.y) < 0.9f ? shz_vec3_init(0, 1, 0) : shz_vec3_init(1, 0, 0)));
        shz_vec3_t bv = cross(d, bu);
        /* Its rim on the volume's edge: the light fades to the dark outside
         * just as the edge is reached, so the edge is not seen */
        float at = g.near + GLOW_AT, half = at * tanf(b->half) * GLOW_OVER;
        shz_vec3_t c = add(b->from, scale(d, at));
        DMSVertex* v = &q[i * 4];
        for (int k = 0; k < 4; k++) {
            shz_vec3_t p = add(c, add(scale(bu, corner[k][0] * half), scale(bv, corner[k][1] * half)));
            v[k].x = p.x; v[k].y = p.y; v[k].z = p.z;
            v[k].u = (corner[k][0] * GLOW_OVER + 1.0f) * 0.5f;
            v[k].v = (corner[k][1] * GLOW_OVER + 1.0f) * 0.5f;
            v[k].argb = 0xFFFFFFFF;
            v[k].flags = k == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        }
    }
    dc_model_submit_quads(q, g.n, dr);
}

/* ================================================================
 * Shafts: rings along it, each side's corners as bright as that side faces
 * the camera and as near the lamp as the ring is. Sent as squares the way
 * particles are.
 * ================================================================ */


/* ================================================================
 * Dust: motes fixed in the world, a few to a cell of a grid, drifting a
 * little where they are. Only those in a shaft are drawn, as bright as it
 * is there and brightest on its axis, twinkling, so the beam sweeping
 * through the air lights up different ones as it goes.
 * ================================================================ */

#define MOTE      16            /* a mote's picture, this wide */
#define DUST_CELL 0.7f          /* the grid's cells, metres */
#define DUST_NEAR 0.8f          /* none nearer the lamp than this */
#define DUST_FAR  6.0f          /* nor further */
#define DUST_SIZE 0.012f        /* half a mote, metres */
#define DUST_MOST 160           /* drawn a frame */

static float g_dust;
static pvr_ptr_t g_mote;
static alignas(32) pvr_poly_hdr_t g_mote_hdr;

void dc_beam_dust(float amount) { g_dust = amount < 0.0f ? 0.0f : amount; }

static bool mote_make(void) {
    if (g_mote) return true;
    static bool failed;
    if (failed) return false;
    DC_VRAM_TAG_TEX("beam dust", MOTE, MOTE, "ARGB4444");
    g_mote = pvr_mem_malloc(MOTE * MOTE * 2);
    if (!g_mote) { failed = true; return false; }
    alignas(32) static uint16_t px[MOTE * MOTE];
    for (int y = 0; y < MOTE; y++)
        for (int x = 0; x < MOTE; x++) {
            float fx = (x + 0.5f) / (MOTE / 2) - 1.0f, fy = (y + 0.5f) / (MOTE / 2) - 1.0f;
            float a = clampf(1.0f - (fx * fx + fy * fy));
            px[y * MOTE + x] = (uint16_t)(((int)(a * a * 15.0f + 0.5f) << 12) | 0x0FFF);
        }
    pvr_txr_load(px, g_mote, sizeof px);
    pvr_poly_cxt_t cxt;
    pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_ARGB4444 | PVR_TXRFMT_NONTWIDDLED,
                     MOTE, MOTE, g_mote, PVR_FILTER_BILINEAR);
    cxt.gen.culling = PVR_CULLING_NONE;
    cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
    cxt.blend.src = PVR_BLEND_SRCALPHA;
    cxt.blend.dst = PVR_BLEND_ONE;
    cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(&g_mote_hdr, &cxt);
    return true;
}

static uint32_t hash3(int x, int y, int z) {
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}

static void dust_draw(const DCCamera* cam, const Shaft* s, pvr_dr_state_t* dr) {
    float t = tanf(s->half), far = s->length < DUST_FAR ? s->length : DUST_FAR;
    float now = (float)(dc_time_ms() % 1000000u) * 0.001f;
    /* The cells round the part of the shaft with dust in it */
    shz_vec3_t a = add(s->from, scale(s->dir, DUST_NEAR)), b = add(s->from, scale(s->dir, far));
    float r = far * t;
    int lo[3], hi[3];
    float pa[3] = { a.x, a.y, a.z }, pb[3] = { b.x, b.y, b.z };
    for (int i = 0; i < 3; i++) {
        float mn = pa[i] < pb[i] ? pa[i] : pb[i], mx = pa[i] < pb[i] ? pb[i] : pa[i];
        lo[i] = (int)floorf((mn - r) / DUST_CELL);
        hi[i] = (int)floorf((mx + r) / DUST_CELL);
    }
    static alignas(32) DMSVertex q[DUST_MOST * 4];
    int n = 0;
    for (int gz = lo[2]; gz <= hi[2] && n < DUST_MOST; gz++)
        for (int gy = lo[1]; gy <= hi[1] && n < DUST_MOST; gy++)
            for (int gx = lo[0]; gx <= hi[0] && n < DUST_MOST; gx++) {
                uint32_t h = hash3(gx, gy, gz);
                if ((h & 3) == 0) continue;             /* not every cell has one */
                float ph = (float)((h >> 8) & 1023) * (6.2831853f / 1024.0f);
                float ox = (float)((h >> 2) & 63) / 63.0f, oy = (float)((h >> 18) & 63) / 63.0f,
                      oz = (float)((h >> 24) & 63) / 63.0f;
                /* Drifting slowly round where it lives */
                shz_vec3_t p = shz_vec3_init(
                    (gx + ox) * DUST_CELL + 0.12f * sinf(now * 0.23f + ph),
                    (gy + oy) * DUST_CELL + 0.08f * sinf(now * 0.17f + ph * 1.7f),
                    (gz + oz) * DUST_CELL + 0.12f * cosf(now * 0.19f + ph * 2.3f));
                shz_vec3_t o = shz_vec3_sub(p, s->from);
                float along = o.x * s->dir.x + o.y * s->dir.y + o.z * s->dir.z;
                if (along < DUST_NEAR || along > far) continue;
                float edge = along * t;
                float off = (o.x * o.x + o.y * o.y + o.z * o.z) - along * along;
                float in = off / (edge * edge);
                if (in >= 1.0f) continue;
                /* Brightest on the axis, in from nothing near the lamp, out
                 * by the far end, catching the light now and then */
                float fn = clampf((along - DUST_NEAR) / 1.0f), ff = 1.0f - along / far;
                float tw = 0.35f + 0.65f * (0.5f + 0.5f * sinf(now * (0.9f + ox) + ph));
                float lit = (1.0f - in) * (1.0f - in) * fn * fn * (3.0f - 2.0f * fn) * ff * tw * g_dust;
                if (lit < 0.03f) continue;
                /* Facing the camera */
                shz_vec3_t to = unit(shz_vec3_sub(cam->pos, p));
                shz_vec3_t ru = unit(cross(shz_vec3_init(0, 1, 0), to));
                shz_vec3_t up = cross(to, ru);
                uint32_t col = ((uint32_t)(clampf(lit) * 255.0f) << 24) | (s->rgb & 0xFFFFFF);
                static const float cu[4] = { -1, 1, -1, 1 }, cv[4] = { -1, -1, 1, 1 };
                DMSVertex* v = &q[n * 4];
                for (int k = 0; k < 4; k++) {
                    shz_vec3_t c = add(p, add(scale(ru, cu[k] * DUST_SIZE), scale(up, cv[k] * DUST_SIZE)));
                    v[k].x = c.x; v[k].y = c.y; v[k].z = c.z;
                    v[k].u = (cu[k] + 1.0f) * 0.5f;
                    v[k].v = (cv[k] + 1.0f) * 0.5f;
                    v[k].argb = col;
                    v[k].flags = k == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
                }
                n++;
            }
    if (!n) return;
    dc_send_hdr(dr, &g_mote_hdr);
    shz_xmtrx_load_4x4((shz_mat4x4_t*)dc_camera_get_pv(cam));
    shz_xmtrx_translate(-cam->pos.x, -cam->pos.y, cam->pos.z);
    dc_model_submit_quads(q, n, dr);
}

/* The haze in a shaft: soft round glows along its middle, each facing the
 * camera and as wide as the shaft there, added up. Seen from behind the
 * lamp they pile into a soft streak from it into the light, thickest along
 * the middle, as lit air is; a shell round it would show only its sides. */
#define HAZE     64             /* a glow's picture, this wide */
#define HAZES    10             /* glows along a shaft */

static pvr_ptr_t g_haze;
static alignas(32) pvr_poly_hdr_t g_haze_hdr;

static bool haze_make(void) {
    if (g_haze) return true;
    static bool failed;
    if (failed) return false;
    DC_VRAM_TAG_TEX("beam haze", HAZE, HAZE, "ARGB4444");
    g_haze = pvr_mem_malloc(HAZE * HAZE * 2);
    if (!g_haze) { failed = true; printf("dc_beam: no VRAM for the haze\n"); return false; }
    uint16_t* px = memalign(32, HAZE * HAZE * 2);
    if (!px) { pvr_mem_free(g_haze); g_haze = NULL; failed = true; return false; }
    for (int y = 0; y < HAZE; y++)
        for (int x = 0; x < HAZE; x++) {
            float fx = (x + 0.5f) / (HAZE / 2) - 1.0f, fy = (y + 0.5f) / (HAZE / 2) - 1.0f;
            float r2 = fx * fx + fy * fy;
            /* Soft all the way, nothing by the edge */
            float a = r2 < 1.0f ? expf(-r2 * 3.0f) * (1.0f - r2) * (1.0f - r2) : 0.0f;
            /* A pixel's own fraction of a step: 4 bits band */
            uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u;
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            float q = a * 15.0f + (a > 0.0f ? (float)(h & 255) / 255.0f - 0.5f : 0.0f);
            int ia = (int)(q + 0.5f);
            ia = ia < 0 ? 0 : ia > 15 ? 15 : ia;
            px[y * HAZE + x] = (uint16_t)((ia << 12) | 0x0FFF);
        }
    pvr_txr_load(px, g_haze, HAZE * HAZE * 2);
    free(px);
    pvr_poly_cxt_t cxt;
    pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_ARGB4444 | PVR_TXRFMT_NONTWIDDLED,
                     HAZE, HAZE, g_haze, PVR_FILTER_BILINEAR);
    cxt.gen.culling = PVR_CULLING_NONE;
    cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
    cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
    cxt.blend.src = PVR_BLEND_SRCALPHA;
    cxt.blend.dst = PVR_BLEND_ONE;
    cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(&g_haze_hdr, &cxt);
    return true;
}

static void shaft_draw(void* user) {
    (void)user;
    const DCCamera* cam = &g.shaft_cam;
    pvr_dr_state_t* dr = dc_dr_state();
    if (haze_make()) {
        dc_send_hdr(dr, &g_haze_hdr);
        shz_xmtrx_load_4x4((shz_mat4x4_t*)dc_camera_get_pv(cam));
        shz_xmtrx_translate(-cam->pos.x, -cam->pos.y, cam->pos.z);
        alignas(32) DMSVertex q[HAZES * 4];
        static const float cu[4] = { -1, 1, -1, 1 }, cv[4] = { -1, -1, 1, 1 };
        for (int i = 0; i < g.shafts; i++) {
            const Shaft* s = &g.s[i];
            float t = tanf(s->half);
            int n = 0;
            for (int k = 0; k < HAZES; k++) {
                /* Closer together near its start, where it changes most */
                float f = (k + 0.5f) / HAZES;
                float along = s->start + (s->length - s->start) * f * f;
                float rad = (s->r0 + along * t) * 0.8f;
                shz_vec3_t c = add(s->from, scale(s->dir, along));
                /* In from nothing at its start, gone by the end; each a
                 * share of the whole, the far ones (piled up where the
                 * light lands) less */
                float in = clampf(f * 3.0f);
                in = in * in * (3.0f - 2.0f * in);
                float a = s->strength * in * (1.0f - f) * (1.0f - f) * (0.7f / HAZES);
                if (a < 0.004f) continue;
                shz_vec3_t to = unit(shz_vec3_sub(cam->pos, c));
                shz_vec3_t ru = unit(cross(fabsf(to.y) < 0.95f ? shz_vec3_init(0, 1, 0)
                                                               : shz_vec3_init(1, 0, 0), to));
                shz_vec3_t up = cross(to, ru);
                uint32_t col = ((uint32_t)(clampf(a) * 255.0f) << 24) | (s->rgb & 0xFFFFFF);
                DMSVertex* v = &q[n * 4];
                for (int m = 0; m < 4; m++) {
                    shz_vec3_t p = add(c, add(scale(ru, cu[m] * rad), scale(up, cv[m] * rad)));
                    v[m].x = p.x; v[m].y = p.y; v[m].z = p.z;
                    v[m].u = (cu[m] + 1.0f) * 0.5f;
                    v[m].v = (cv[m] + 1.0f) * 0.5f;
                    v[m].argb = col;
                    v[m].flags = m == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
                }
                n++;
            }
            dc_model_submit_quads(q, n, dr);
        }
    }
    if (g_dust > 0.0f && mote_make())
        for (int i = 0; i < g.shafts; i++) dust_draw(cam, &g.s[i], dr);
}

void dc_beam_shaft(shz_vec3_t from, shz_vec3_t dir, float r0, float half_angle, float start,
                   float length, uint32_t rgb, float strength) {
    if (g.shaft_frame != dc_frame_count()) { g.shafts = 0; g.shaft_frame = dc_frame_count(); }
    if (g.shafts >= BEAMS || strength <= 0.0f) return;
    if (!g.shafts) {
        const DCCamera* cam = dc_get_camera();
        if (!cam) return;
        g.shaft_cam = *cam;
        dc_draw_call(PVR_LIST_TR_POLY, shaft_draw, NULL);
    }
    if (start < 0.0f) start = 0.0f;
    if (start >= length) return;
    g.s[g.shafts++] = (Shaft){ from, unit(dir), r0, half_angle, start, length, strength, rgb };
}

/* ================================================================
 * dc_beam_light: the world's triangles in the cone, cut to it, drawn again
 * as frame + frame * picture. A picture thrown by a lamp is not one the PVR
 * can map across a big triangle (its perspective is the camera's), so they
 * are sliced at set distances from the lamp, each LIGHT_SLICE times the one
 * before: across a slice it is near enough right, and two triangles with an
 * edge in common are cut at the same places along it.
 * ================================================================ */

#define POOL        64          /* the pool's picture, this wide */
#define POOL_NEAR   0.12f       /* nothing nearer the lamp is lit */
#define LIGHT_SLICE 1.5f
#define LIGHT_TRIS  256         /* the world's triangles under one light */
#define LIGHT_DRAWN 512         /* triangles drawn a frame */

typedef struct {
    shz_vec3_t from, dir;
    float half, length, strength;
    uint32_t rgb;
} Light;

static struct {
    DCCamera cam;
    uint32_t frame;
    int n;
    Light l[BEAMS];
} g_lights;

static pvr_ptr_t g_pool;
static alignas(32) pvr_poly_hdr_t g_pool_hdr;

static bool pool_make(void) {
    if (g_pool) return true;
    static bool failed;
    if (failed) return false;
    DC_VRAM_TAG_TEX("beam pool", POOL, POOL, "RGB565");
    g_pool = pvr_mem_malloc(POOL * POOL * 2);
    if (!g_pool) { failed = true; printf("dc_beam: no VRAM for the light\n"); return false; }
    alignas(32) static uint16_t px[POOL * POOL];
    for (int y = 0; y < POOL; y++)
        for (int x = 0; x < POOL; x++) {
            float fx = (x + 0.5f) / (POOL / 2) - 1.0f, fy = (y + 0.5f) / (POOL / 2) - 1.0f;
            float d = sqrtf(fx * fx + fy * fy);
            /* Even inside, a little more in the middle, and a clear rim:
             * black, so nothing added, before the picture's edge */
            float rim = clampf((0.95f - d) / 0.13f);
            rim = rim * rim * (3.0f - 2.0f * rim);
            float v = rim * (0.62f + 0.38f * expf(-d * d * 5.0f));
            px[y * POOL + x] = rgb565(v, v, v);
        }
    pvr_txr_load(px, g_pool, sizeof px);
    pvr_poly_cxt_t cxt;
    pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_RGB565 | PVR_TXRFMT_NONTWIDDLED,
                     POOL, POOL, g_pool, PVR_FILTER_BILINEAR);
    cxt.gen.culling = PVR_CULLING_NONE;
    cxt.gen.shading = PVR_SHADE_GOURAUD;
    cxt.txr.env = PVR_TXRENV_MODULATE;
    cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
    cxt.blend.src = PVR_BLEND_DESTCOLOR;
    cxt.blend.dst = PVR_BLEND_ONE;
    cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
    cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
    pvr_poly_compile(&g_pool_hdr, &cxt);
    return true;
}

/* A corner as the lamp sees it: across, up, out from it; and out from the camera */
typedef struct { float x, y, z, cam; } Corner;
#define CORNERS 12

/* What of a polygon is on the side of a plane where a.x*x + .. + d >= 0 */
static int cut(const Corner* in, int n, Corner* out, float ax, float ay, float az, float ac, float d) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const Corner *p = &in[i], *q = &in[i + 1 < n ? i + 1 : 0];
        float dp = p->x * ax + p->y * ay + p->z * az + p->cam * ac + d;
        float dq = q->x * ax + q->y * ay + q->z * az + q->cam * ac + d;
        if (dp >= 0.0f && m < CORNERS) out[m++] = *p;
        if ((dp >= 0.0f) != (dq >= 0.0f) && m < CORNERS) {
            float t = dp / (dp - dq);
            out[m++] = (Corner){ p->x + (q->x - p->x) * t, p->y + (q->y - p->y) * t,
                                 p->z + (q->z - p->z) * t, p->cam + (q->cam - p->cam) * t };
        }
    }
    return m;
}

static void lights_draw(void* user) {
    (void)user;
    if (!g_col || !pool_make()) return;
    const DCCamera* cam = &g_lights.cam;
    pvr_dr_state_t* dr = dc_dr_state();
    dc_send_hdr(dr, &g_pool_hdr);
    shz_xmtrx_load_4x4((shz_mat4x4_t*)dc_camera_get_pv(cam));
    shz_sincos_t cy = shz_sincosf(cam->yaw), cp = shz_sincosf(cam->pitch);
    shz_vec3_t ahead = shz_vec3_init(cy.sin * cp.cos, -cp.sin, cy.cos * cp.cos);
    static ColTri tris[LIGHT_TRIS];
    int left = LIGHT_DRAWN;

    for (int i = 0; i < g_lights.n; i++) {
        const Light* l = &g_lights.l[i];
        float t = tanf(l->half);
        shz_vec3_t bu = unit(cross(l->dir, fabsf(l->dir.y) < 0.9f ? shz_vec3_init(0, 1, 0) : shz_vec3_init(1, 0, 0)));
        shz_vec3_t bv = cross(l->dir, bu);
        float cr = ((l->rgb >> 16) & 255) * l->strength, cg = ((l->rgb >> 8) & 255) * l->strength,
              cb = (l->rgb & 255) * l->strength;
        int n = col_tris_under_cone(g_col, l->from, l->dir, t, l->length, tris, LIGHT_TRIS);
        for (int j = 0; j < n; j++) {
            const ColTri* tr = &tris[j];
            shz_vec3_t o = sub(tr->v0, l->from);
            /* Lit from the side the camera sees */
            shz_vec3_t nrm = cross(tr->edge1, tr->edge2);
            if ((dot3(nrm, o) < 0.0f) != (dot3(nrm, sub(tr->v0, cam->pos)) < 0.0f)) continue;
            shz_vec3_t p[3] = { o, add(o, tr->edge1), add(o, tr->edge2) };
            shz_vec3_t to_cam = sub(l->from, cam->pos);
            Corner a[CORNERS], b[CORNERS];
            int out[6] = { 0 };
            for (int k = 0; k < 3; k++) {
                Corner c = { dot3(p[k], bu), dot3(p[k], bv), dot3(p[k], l->dir), dot3(add(p[k], to_cam), ahead) };
                float r = c.z * t;
                out[0] += c.x > r; out[1] += -c.x > r; out[2] += c.y > r; out[3] += -c.y > r;
                out[4] += c.z > l->length; out[5] += c.z < POOL_NEAR;
                a[k] = c;
            }
            if (out[0] == 3 || out[1] == 3 || out[2] == 3 || out[3] == 3 || out[4] == 3 || out[5] == 3) continue;
            int m = 3;
            m = cut(a, m, b, -1, 0, t, 0, 0);  m = cut(b, m, a, 1, 0, t, 0, 0);
            m = cut(a, m, b, 0, -1, t, 0, 0);  m = cut(b, m, a, 0, 1, t, 0, 0);
            m = cut(a, m, b, 0, 0, 0, 1, NEAR_Z * 2.0f * -1.0f);
            if (m < 3) continue;

            float lo = b[0].z, hi = b[0].z;
            for (int k = 1; k < m; k++) { if (b[k].z < lo) lo = b[k].z; if (b[k].z > hi) hi = b[k].z; }
            if (hi > l->length) hi = l->length;
            for (float z0 = POOL_NEAR; z0 < hi; z0 *= LIGHT_SLICE) {
                float z1 = z0 * LIGHT_SLICE < l->length ? z0 * LIGHT_SLICE : l->length;
                if (z1 <= lo) continue;
                Corner c[CORNERS], s[CORNERS];
                int k = cut(b, m, c, 0, 0, 1, 0, -z0);
                k = cut(c, k, s, 0, 0, -1, 0, z1);
                if (k < 3) continue;
                if ((left -= k - 2) < 0) return;
                pvr_vertex_t v[CORNERS];
                bool seen = true;
                for (int q = 0; q < k && seen; q++) {
                    shz_vec3_t w = add(l->from, add(add(scale(bu, s[q].x), scale(bv, s[q].y)), scale(l->dir, s[q].z)));
                    float at[3];
                    seen = project(cam, w, at);
                    if (!seen) break;
                    float u = 0.5f / (s[q].z * t), fade = 1.0f - s[q].z / l->length;
                    fade = clampf(fade * 3.0f);         /* full for two thirds of the way */
                    v[q].x = at[0]; v[q].y = at[1]; v[q].z = at[2] * 1.001f;
                    v[q].u = 0.5f + s[q].x * u; v[q].v = 0.5f + s[q].y * u;
                    v[q].argb = 0xFF000000u | (uint32_t)(cr * fade) << 16 | (uint32_t)(cg * fade) << 8 | (uint32_t)(cb * fade);
                    v[q].oargb = 0;
                }
                if (!seen) continue;
                /* The polygon as a strip: from both ends of its edge inwards */
                for (int q = 0; q < k; q++) {
                    int from = q & 1 ? k - 1 - q / 2 : q / 2;
                    pvr_vertex_t* w = (pvr_vertex_t*)pvr_dr_target(*dr);
                    *w = v[from];
                    w->flags = q == k - 1 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
                    pvr_dr_commit(w);
                }
            }
        }
    }
}

void dc_beam_light(shz_vec3_t from, shz_vec3_t dir, float half_angle, float length,
                   uint32_t rgb, float strength) {
    if (g_lights.frame != dc_frame_count()) { g_lights.n = 0; g_lights.frame = dc_frame_count(); }
    if (!g_col || g_lights.n >= BEAMS || strength <= 0.0f) return;
    if (!g_lights.n) {
        const DCCamera* cam = dc_get_camera();
        if (!cam) return;
        g_lights.cam = *cam;
        dc_draw_call(PVR_LIST_TR_POLY, lights_draw, NULL);
    }
    g_lights.l[g_lights.n++] = (Light){ from, unit(dir), half_angle, length, clampf(strength), rgb };
}

void dc_beam_dark(float dark, float near) {
    g.n = 0;
    g.shafts = 0;
    if (!dc_beams_enabled()) {
        static bool said;
        if (!said) printf("dc_beam: needs dc_init(.beams = true)\n");
        said = true;
        return;
    }
    const DCCamera* cam = dc_get_camera();
    g.dark = 1.0f;
    if (!cam || dark >= 1.0f) return;
    g.cam = *cam;
    /* Snapped to what the picture's rim can hold exactly (5 bits, at half,
     * as the PVR widens it to 8) and the shadow scale too (8 bits): else the
     * rim comes out darker or lighter than outside, a ring round the light */
    int q = (int)((dark < 0.0f ? 0.0f : dark) * 0.5f * 31.0f + 0.5f);
    int e = (q << 3) | (q >> 2);
    g.dark = (2.0f * e + 0.5f) / 255.0f;
    g.near = near > NEAR_Z * 1.5f ? near : NEAR_Z * 1.5f;
    dc_draw_call(PVR_LIST_OP_MOD, beam_draw, NULL);
}

void dc_beam(shz_vec3_t from, shz_vec3_t dir, float half_angle, float length) {
    if (g.n >= BEAMS || !dc_beams_enabled() || g.dark >= 1.0f) return;
    /* The light across it, once a frame with the first */
    if (!g.n && glow_make(g.dark))
        dc_draw_call(PVR_LIST_TR_POLY, g_col ? light_draw : glow_draw, NULL);
    g.b[g.n++] = (Beam){ from, unit(dir), half_angle, length };
}
