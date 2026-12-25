/* The crypt, past the toy box: seven stone angels. One that is out of sight
 * comes for him; one in sight is stone. One of them is real, and only the torch
 * says which: where the beam falls the stone goes clear, and what is inside
 * shows. The club on the real one ends it. Part of main.c; the room is
 * entrance.py's, in the toy box's metres.
 *
 * The clear stone is this file's own drawing, a vertex at a time: how far into
 * the beam it is says how clear, and edges on to the camera stay, as on glass.
 * No modifier volume, so no texture RAM for one. */
#define ANGELS        7
#define CRYPT_IN      130.0f
#define CRYPT_WAKE    133.0f    /* past this they come */
#define CRYPT_END     214.0f
#define CRYPT_HALF    15.0f
#define CRYPT_WINDOW  139.0f    /* the first, and one every */
#define CRYPT_EVERY   14.0f
#define CRYPT_WINDOWS 6
#define ANGEL_SPEED   1.0f      /* and this much more for each wrong guess: */
#define ANGEL_ANGRY   0.5f
#define ANGEL_FAR     0.05f     /* and for each metre off it is, so a look back shows it */
#define ANGEL_LUNGE   4.0f      /* nearer by this too, in the dark */
#define ANGEL_R       0.5f
#define ANGEL_REACH   1.0f      /* this near, he is caught */
#define ANGEL_BEHIND  1.7f      /* or this near the camera, from behind it: in view it would stop */
#define ANGEL_BLOW    1.0f      /* the club gets one this near its head */
#define ANGEL_TINT    0xA4AEC4
#define XRAY_WIDE     1.6f      /* the stone clears this much wider than the beam looks */
#define BLINK         0.45f

static const float angel_spots[ANGELS][2] = { {-6, 150}, {10, 157}, {-2, 167}, {5.5f, 176}, {-11, 184}, {11, 193}, {-2, 204} };
static const float crypt_pillars[10][2] = { {-8, 146}, {8, 146}, {-8, 160}, {8, 160}, {-8, 174}, {8, 174}, {-8, 188}, {8, 188}, {-8, 202}, {8, 202} };

typedef struct { shz_vec3_t pos; float yaw, gone; bool dust; } Angel;     /* gone: seconds until it falls to dust; 0 not going */
typedef struct { float x, y, z, u, v, nx, ny, nz; uint32_t flags; } StoneVertex;
typedef struct { float x, y, w; uint32_t argb; } StoneOut;

static struct {
    bool     live;
    Angel    is[ANGELS];
    int      real, wrong;
    bool     found, won, struck;
    float    won_time, blink, t;
    shz_vec3_t star;
    DCSceneObject *angel, *bones;
    StoneVertex* stone;         /* the angel's vertices, to draw it clear */
    StoneOut* out;              /* and a strip of them on the screen */
    int      stones;
    pvr_poly_hdr_t hdr __attribute__((aligned(32)));
    shz_vec3_t lens, dir;       /* the torch now, */
    float    glow;              /* and how bright: 0 off */
    DCParticles* dust;
} tomb;

static bool crypt_near(void) { return tomb.live && toy_z() > CRYPT_IN - 14.0f; }
static bool angel_here(const Angel* a) { return !a->dust; }

static void crypt_reset(void) {
    for (int i = 0; i < ANGELS; i++) {
        Angel* a = &tomb.is[i];
        *a = (Angel){ .pos = toy_at(angel_spots[i][0], 0.0f, angel_spots[i][1]) };
        a->yaw = SHZ_F_PI + (rand() % 100 - 50) * 0.012f;
    }
    tomb.real = rand() % ANGELS;
    tomb.wrong = 0;
    tomb.found = tomb.won = tomb.struck = false;
    tomb.won_time = 0.0f;
    tomb.live = true;
}

static void crypt_load(DCScene* scene) {
    tomb.angel = dc_scene_find(scene, "Angel");
    tomb.bones = dc_scene_find(scene, "Bones");
    tomb.dust = dc_particles_create(150, &(DCParticleOpts){
        .spread = shz_vec3_init(0.35f, 0.9f, 0.35f), .speed = shz_vec3_init(0.0f, 0.4f, 0.0f), .speed_spread = shz_vec3_init(1.0f, 0.8f, 1.0f),
        .gravity = 2.0f, .life = 1.3f, .life_spread = 0.5f, .size = 0.30f, .size_spread = 0.15f, .grow = 1.6f, .start = 0x707888, .middle = 0x303848 });
    DMSModel* m = tomb.angel ? tomb.angel->m : NULL;
    if (!m || !m->mesh_count) return;
    const DMSMesh* mesh = &m->meshes[0];
    int n = 0;
    for (uint32_t k = 0; k < m->mesh_count; k++) n += (int)m->meshes[k].vertex_count;      /* it comes in pieces */
    if (mesh->texture_id < 0 || !(tomb.stone = malloc(n * sizeof(StoneVertex)))) return;
    if (!(tomb.out = malloc(n * sizeof(StoneOut)))) { free(tomb.stone); tomb.stone = NULL; return; }
    for (uint32_t k = 0; k < m->mesh_count; k++)
        for (uint32_t i = 0; i < m->meshes[k].vertex_count; i++) {
            const DMSVertex* v = &m->meshes[k].vertices[i];
            const float* f = (const float*)v;       /* packed: x y z u v, then the way it faces */
            StoneVertex* s = &tomb.stone[tomb.stones++];
            *s = (StoneVertex){ v->x, v->y, v->z, v->u, v->v, v->nx / 127.0f, v->ny / 127.0f, v->nz / 127.0f,
                                dms_strip_end(&m->meshes[k], i) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX };
            if (m->meshes[k].packed) { s->nx = f[5]; s->ny = f[6]; s->nz = f[7]; }
            float l = 1.0f / (sqrtf(s->nx * s->nx + s->ny * s->ny + s->nz * s->nz) + 1e-6f);
            s->nx *= l; s->ny *= l; s->nz *= l;
        }
    const dttex_info_t* t = &m->textures[mesh->texture_id];
    pvr_poly_cxt_t cxt;
    pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, t->pvrformat, t->width, t->height, t->ptr, PVR_FILTER_BILINEAR);
    cxt.gen.culling = PVR_CULLING_CW;       /* as dc_model_compile_header has it */
    cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
    cxt.blend.src = PVR_BLEND_SRCALPHA;
    cxt.blend.dst = PVR_BLEND_INVSRCALPHA;
    pvr_poly_compile(&tomb.hdr, &cxt);
}
static void crypt_free(void) {
    if (tomb.dust) dc_particles_free(tomb.dust);
    free(tomb.stone);
    free(tomb.out);
}

/* Kept out of them: from go() */
static void crypt_push(shz_vec3_t* p) {
    if (!crypt_near()) return;
    for (int i = 0; i < ANGELS; i++) {
        const Angel* a = &tomb.is[i];
        float x = p->x - a->pos.x, z = p->z - a->pos.z, far = hypotf(x, z), out = ANGEL_R + RADIUS;
        if (angel_here(a) && far < out && far > 1e-3f) { p->x += x / far * (out - far); p->z += z / far * (out - far); }
    }
}

/* How much of the torch is on the point, 0 to 1 */
static float in_torch(shz_vec3_t p) {
    if (tomb.glow <= 0.0f) return 0.0f;
    shz_vec3_t d = shz_vec3_sub(p, tomb.lens);
    float along = shz_vec3_dot(d, tomb.dir);
    if (along < 0.05f || along > TORCH_REACH) return 0.0f;
    float off = sqrtf(fmaxf(shz_vec3_dot(d, d) - along * along, 0.0f)), wide = along * TORCH_SPREAD * XRAY_WIDE + 0.05f;
    float k = clampf((1.0f - off / wide) * 3.0f, 0.0f, 1.0f);
    return k * clampf((TORCH_REACH - along) * 0.6f, 0.0f, 1.0f) * tomb.glow;
}
/* Anywhere near it? To within a metre or so of its middle */
static bool angel_lit(const Angel* a) {
    if (tomb.glow <= 0.0f) return false;
    shz_vec3_t d = shz_vec3_sub(shz_vec3_add(a->pos, shz_vec3_init(0.0f, 1.1f, 0.0f)), tomb.lens);
    float along = shz_vec3_dot(d, tomb.dir);
    if (along < -1.2f || along > TORCH_REACH + 1.2f) return false;
    return sqrtf(fmaxf(shz_vec3_dot(d, d) - along * along, 0.0f)) < fmaxf(along, 0.0f) * TORCH_SPREAD * XRAY_WIDE + 1.3f;
}

/* A puff where one stood */
static void angel_dust(Angel* a, int n) {
    if (!tomb.dust) return;
    dc_particles_move(tomb.dust, shz_vec3_add(a->pos, shz_vec3_init(0.0f, 1.1f, 0.0f)));
    dc_particles_burst(tomb.dust, n);
}

/* They come, while no one looks. Returns whether one has him */
static bool angels_come(float speed, float dt) {
    bool caught = false;
    for (int i = 0; i < ANGELS; i++) {
        Angel* a = &tomb.is[i];
        if (!angel_here(a)) continue;
        if (dc_frustum_cull_sphere(&camera, shz_vec3_add(a->pos, shz_vec3_init(0.0f, 1.1f, 0.0f)), 1.25f) != -1 && speed < 20.0f) continue;
        float x = me.pos.x - a->pos.x, z = me.pos.z - a->pos.z, far = hypotf(x, z);
        a->yaw = atan2f(x, z);
        float step = (speed < 20.0f ? speed + ANGEL_FAR * far : speed) * dt, stop = speed < 20.0f ? 0.0f : 2.2f;     /* a lunge never lands on him */
        if (far - step < stop) step = fmaxf(far - stop, 0.0f);
        float cx = a->pos.x - camera.pos.x, cz = a->pos.z - camera.pos.z, back = hypotf(cx, cz);
        if (speed >= 20.0f && back < ANGEL_LUNGE + ANGEL_BEHIND + 1.0f) step = 0.0f;
        a->pos.x += x / (far + 1e-3f) * step;
        a->pos.z += z / (far + 1e-3f) * step;
        for (int j = 0; j < ANGELS + COUNT(crypt_pillars); j++) {      /* round each other, and the pillars */
            if (j == i || (j < ANGELS && !angel_here(&tomb.is[j]))) continue;
            shz_vec3_t o = j < ANGELS ? tomb.is[j].pos : toy_at(crypt_pillars[j - ANGELS][0], 0.0f, crypt_pillars[j - ANGELS][1]);
            float ox = a->pos.x - o.x, oz = a->pos.z - o.z, gap = hypotf(ox, oz), out = j < ANGELS ? 1.3f : 1.6f;
            if (gap >= out || gap < 1e-3f) continue;
            a->pos.x += (ox + oz * 0.3f) / gap * (out - gap);
            a->pos.z += (oz - ox * 0.3f) / gap * (out - gap);
        }
        a->pos.x = clampf(a->pos.x, LANDING_X - CRYPT_HALF + 0.9f, LANDING_X + CRYPT_HALF - 0.9f);
        a->pos.z = clampf(a->pos.z, LANDING_Z + CRYPT_IN + 0.9f, LANDING_Z + CRYPT_END - 0.9f);
        if (speed < 20.0f && (far < ANGEL_REACH || back < ANGEL_BEHIND)) caught = true;
    }
    return caught;
}

/* The club, on whichever is in front of him */
static void crypt_hit(void) {
    shz_sincos_t s = shz_sincosf(me.yaw);
    float hx = me.pos.x + s.sin * 0.9f, hz = me.pos.z + s.cos * 0.9f, best = ANGEL_BLOW;
    int on = -1;
    for (int i = 0; i < ANGELS; i++) {
        float far = hypotf(tomb.is[i].pos.x - hx, tomb.is[i].pos.z - hz);
        if (angel_here(&tomb.is[i]) && far < best) { best = far; on = i; }
    }
    if (on < 0) return;
    if (toys.spark) { dc_particles_move(toys.spark, shz_vec3_init(hx, me.pos.y + 1.1f, hz)); dc_particles_burst(toys.spark, 18); }
    if (on == tomb.real) {             /* it first, then the rest, one after another */
        tomb.found = true;
        tomb.star = tomb.is[on].pos;
        for (int i = 0; i < ANGELS; i++) tomb.is[i].gone = i == on ? 0.01f : 0.6f + 0.25f * i;
    } else {                            /* the lights go, and they are nearer */
        tomb.wrong++;
        tomb.blink = BLINK;
        angels_come(ANGEL_LUNGE * 60.0f, 1.0f / 60.0f);
    }
}

static void crypt_update(float dt) {
    if (slide.where != BELOW) { tomb.live = false; return; }
    if (!tomb.live) crypt_reset();
    tomb.t += dt;
    tomb.blink = toward(tomb.blink, 0.0f, dt);
    float z = toy_z();
    if (z < TOY_OUT) return;
    if (me.state != AIR && z < CRYPT_IN) {
        me.safe = toy_at(0.0f, 0.0f, 128.6f);
    }
    if (me.state != SWING) tomb.struck = false;
    else if (!tomb.struck && !tomb.found && playing(CLUB_SWING) && dc_model_anim_time(me.m) > 0.22f) { tomb.struck = true; crypt_hit(); }

    if (!tomb.found && z > CRYPT_WAKE && tomb.blink <= 0.0f && angels_come(ANGEL_SPEED + ANGEL_ANGRY * tomb.wrong, dt)) {
        put_back();                     /* and it is another one now */
        me.yaw = camera.yaw = 0.0f;
        crypt_reset();
        tomb.blink = BLINK * 2.0f;
    }
    for (int i = 0; i < ANGELS; i++) {
        Angel* a = &tomb.is[i];
        if (a->gone <= 0.0f || a->dust) continue;
        if ((a->gone -= dt) <= 0.0f) { a->dust = true; angel_dust(a, 22); }
    }
    if (tomb.found && !tomb.won && tomb.is[tomb.real].dust && me.state != SWING &&
        hypotf(me.pos.x - tomb.star.x, me.pos.z - tomb.star.z) < 1.0f) {
        tomb.won = true;
        for (int i = 0; i < 3; i++) if (toys.confetti[i]) { dc_particles_move(toys.confetti[i], shz_vec3_add(tomb.star, shz_vec3_init((i - 1) * 1.5f, 0.5f, 0.0f))); dc_particles_burst(toys.confetti[i], 50); }
    }
    if (tomb.won) tomb.won_time += dt;
}

/* One of them where the torch is on it, in the see-through list */
static void stone_draw(void* user) {
    const Angel* a = user;
    StoneOut* at = tomb.out;
    alignas(32) shz_mat4x4_t mvp;
    shz_xmtrx_load_4x4((shz_mat4x4_t*)dc_camera_get_pv(&camera));
    shz_xmtrx_translate(a->pos.x - camera.pos.x, a->pos.y - camera.pos.y, -(a->pos.z - camera.pos.z));
    shz_xmtrx_rotate_y(a->yaw);
    shz_xmtrx_store_4x4(&mvp);

    /* The lens, the beam and the eye as the angel has them, not each vertex as the world does */
    shz_sincos_t s = shz_sincosf(a->yaw);
#define INTO(v) shz_vec3_init(s.cos * (v).x - s.sin * (v).z, (v).y, s.sin * (v).x + s.cos * (v).z)
    shz_vec3_t lens = shz_vec3_sub(tomb.lens, a->pos), eye = shz_vec3_sub(camera.pos, a->pos), dir = INTO(tomb.dir), was_lens = tomb.lens, was_dir = tomb.dir;
    tomb.lens = INTO(lens); tomb.dir = dir; eye = INTO(eye);
#undef INTO
    pvr_dr_state_t* dr = dc_dr_state();
    (void)dr;
    dc_send_hdr(dr, &tomb.hdr);
    const uint32_t base = ANGEL_TINT;
    for (int i = 0, end; i < tomb.stones; i = end) {
        bool ok = true;
        for (end = i; end < tomb.stones; end++) {
            const StoneVertex* v = &tomb.stone[end];
            int k = end - i;
            shz_vec3_t p = shz_vec3_init(v->x, v->y, v->z);
            float clear = in_torch(p);
            shz_vec3_t to = shz_vec3_normalize(shz_vec3_sub(eye, p));
            float edge = 1.0f - fabsf(to.x * v->nx + to.y * v->ny + to.z * v->nz);
            float alpha = 1.0f + clear * (0.10f + 0.80f * edge * edge - 1.0f);
            uint32_t r = base >> 16 & 255, g = base >> 8 & 255, b = base & 255;
            r += (int)(clear * (90.0f - r)); g += (int)(clear * (255.0f - g)); b += (int)(clear * (110.0f - b));
            at[k].argb = (uint32_t)(255.0f * clampf(alpha, 0.0f, 1.0f)) << 24 | r << 16 | g << 8 | b;
            shz_xmtrx_load_4x4(&mvp);
            shz_vec4_t t = shz_vec4_swizzle(shz_xmtrx_transform_vec4(shz_vec4_init(v->x, v->y, -v->z, 1.0f)), 1, 2, 3, 0);
            if (t.w < 0.1f) ok = false;
            at[k].x = t.x; at[k].y = t.y; at[k].w = t.w;
            if (v->flags == PVR_CMD_VERTEX_EOL) { end++; break; }
        }
        if (!ok) continue;              /* a strip that reaches the camera is left out */
        for (int k = 0; k < end - i; k++) {
            const StoneVertex* v = &tomb.stone[i + k];
            float w = 1.0f / at[k].w;
            pvr_vertex_t* o = (pvr_vertex_t*)pvr_dr_target(*dr);
            o->flags = v->flags;
            o->x = at[k].x * w; o->y = at[k].y * w; o->z = w;
            o->u = v->u; o->v = v->v;
            o->argb = at[k].argb; o->oargb = 0;
            pvr_dr_commit(o);
        }
    }
    tomb.lens = was_lens; tomb.dir = was_dir;
}

static void crypt_draw(void) {
    if (!crypt_near() || !tomb.angel || !tomb.angel->m) return;
    for (int i = 0; i < ANGELS; i++) {
        Angel* a = &tomb.is[i];
        if (!angel_here(a)) continue;
        bool lit = tomb.stone && angel_lit(a);
        if (dc_frustum_cull_sphere(&camera, shz_vec3_add(a->pos, shz_vec3_init(0.0f, 1.1f, 0.0f)), 1.3f) == -1) continue;
        if (!lit) { dc_draw_ex(tomb.angel->m, &(DCDrawOpts){ .pos = a->pos, .yaw = a->yaw, .tint = ANGEL_TINT }); continue; }
        dc_draw_call(PVR_LIST_TR_POLY, stone_draw, a);
        if (i != tomb.real || !tomb.bones || !tomb.bones->m) continue;
        dc_draw_ex(tomb.bones->m, &(DCDrawOpts){ .pos = a->pos, .yaw = a->yaw });
        shz_sincos_t s = shz_sincosf(a->yaw);
        shz_vec3_t heart = shz_vec3_add(a->pos, shz_vec3_init(s.cos * 0.13f + s.sin * 0.10f, 1.52f, -s.sin * 0.13f + s.cos * 0.10f));
        float beat = fmaxf(sinf(tomb.t * 7.0f), 0.0f), on = in_torch(heart);
        uint32_t red = (uint32_t)(255.0f * on);
        if (on > 0.05f) dc_corona(30, heart, red << 16 | red / 5 << 8 | red / 6, 0.45f + 0.35f * beat * beat, 0);
    }
    if (tomb.found && tomb.is[tomb.real].dust && arena.star && arena.star->m && tomb.won_time < 1.0f) {
        float up = tomb.won_time;
        shz_vec3_t at = shz_vec3_add(tomb.star, shz_vec3_init(0.0f, 1.2f + 0.12f * sinf(tomb.t * 2.5f) + up * 2.0f, 0.0f));
        dc_draw_ex(arena.star->m, &(DCDrawOpts){ .pos = at, .yaw = tomb.t * (tomb.won ? 12.0f : 2.0f), .scale = 1.3f * (1.0f - up * 0.9f) });
        dc_corona(31, at, 0xFFD860, tomb.won ? 1.5f + 3.0f * up : 1.6f, 0);
    }
    /* Moonlight, in from one side */
    int first = (int)clampf((toy_z() - CRYPT_WINDOW) / CRYPT_EVERY + 0.5f, 0.0f, CRYPT_WINDOWS - 3);     /* the three by him */
    for (int i = first; i < first + 3; i++)
        dc_beam_shaft(toy_at(-CRYPT_HALF + 0.1f, 5.6f, CRYPT_WINDOW + CRYPT_EVERY * i), shz_vec3_normalize(shz_vec3_init(1.0f, -0.62f, 0.0f)), 0.8f, 0.06f, 0.1f, 10.0f, 0x7098FF, 0.5f);
    if (tomb.dust) dc_particles_draw(tomb.dust);
    if (toy_z() > TOY_OUT + 8.0f) {     /* the toy box has stopped drawing these */
        if (toys.spark) dc_particles_draw(toys.spark);
        for (int i = 0; i < 3; i++) if (toys.confetti[i]) dc_particles_draw(toys.confetti[i]);
    }
}

/* Over everything: the dark */
static void crypt_dark(void) {
    if (crypt_near() && tomb.blink > 0.0f)
        dc_draw_rect(0.0f, 0.0f, 640.0f, 480.0f, (uint32_t)(255.0f * clampf(tomb.blink / 0.2f, 0.0f, 1.0f)) << 24);
}
