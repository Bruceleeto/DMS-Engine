/* The lava under the unseen line. One grid drawn twice: the crust, and over it
 * the light of its cracks, blurred and added (lava.py), which is the bloom.
 * Its corners rise and fall and its picture is dragged about, worked out here
 * every frame for both. Its light on the walls is baked. Part of main.c. */
#define LAVA_W        15        /* corners: entrance.py's lava_grid */
#define LAVA_D        25
#define LAVA_X        -11.0f
#define LAVA_Z        75.0f
#define LAVA_CELL_X   (22.0f / 14.0f)
#define LAVA_CELL_Z   (39.0f / 24.0f)
#define LAVA_TILE     9.0f      /* metres its picture covers */
#define LAVA_RISE     0.13f
#define LAVA_HAZE     0.30f     /* the glow is this far over it */

static struct {
    DMSModel* m[2];             /* crust, glow */
    uint16_t* at[2];            /* which corner each of their vertices is */
    float     t, pop;
    DCParticles *embers, *splash;
} lava;

static void lava_load(DCScene* scene) {
    static const char* const names[2] = { "Lava", "LavaGlow" };
    for (int i = 0; i < 2; i++) {
        DCSceneObject* o = dc_scene_find(scene, names[i]);
        if (!o || !o->m) continue;
        int n = 0;
        for (uint32_t k = 0; k < o->m->mesh_count; k++) n += (int)o->m->meshes[k].vertex_count;
        if (!(lava.at[i] = malloc(n * sizeof(uint16_t)))) continue;
        n = 0;
        for (uint32_t k = 0; k < o->m->mesh_count; k++)
            for (uint32_t v = 0; v < o->m->meshes[k].vertex_count; v++) {
                const DMSVertex* p = &o->m->meshes[k].vertices[v];
                int x = (int)((p->x - LAVA_X) / LAVA_CELL_X + 0.5f), z = (int)((p->z - LAVA_Z) / LAVA_CELL_Z + 0.5f);
                x = x < 0 ? 0 : x >= LAVA_W ? LAVA_W - 1 : x; z = z < 0 ? 0 : z >= LAVA_D ? LAVA_D - 1 : z;
                lava.at[i][n++] = (uint16_t)(z * LAVA_W + x);
            }
        lava.m[i] = o->m;
    }
    lava.embers = dc_particles_create(90, &(DCParticleOpts){
        .pos = shz_vec3_init(0.0f, LAVA_Y + 0.2f, 94.5f), .spread = shz_vec3_init(10.0f, 0.1f, 19.0f),
        .speed = shz_vec3_init(0.0f, 1.3f, 0.0f), .speed_spread = shz_vec3_init(0.5f, 0.6f, 0.5f),
        .life = 5.0f, .life_spread = 1.5f, .size = 0.13f, .size_spread = 0.07f, .grow = 0.3f,
        .start = 0xFFD070, .middle = 0xFF5A10, .rate = 17.0f });
    lava.splash = dc_particles_create(80, &(DCParticleOpts){
        .spread = shz_vec3_init(0.35f, 0.05f, 0.35f), .speed = shz_vec3_init(0.0f, 4.0f, 0.0f), .speed_spread = shz_vec3_init(1.5f, 1.6f, 1.5f),
        .gravity = 9.0f, .life = 1.0f, .life_spread = 0.3f, .size = 0.30f, .size_spread = 0.14f, .grow = 0.4f,
        .start = 0xFFE090, .middle = 0xFF5008 });
}
static void lava_free(void) {
    if (lava.embers) dc_particles_free(lava.embers);
    if (lava.splash) dc_particles_free(lava.splash);
    free(lava.at[0]);
    free(lava.at[1]);
}

/* He has gone in: from room_update(), before he is put back */
static void lava_in(void) {
    if (!lava.splash) return;
    dc_particles_move(lava.splash, shz_vec3_init(me.pos.x, LAVA_Y + 0.1f, me.pos.z));
    dc_particles_burst(lava.splash, 45);
}

static void lava_draw(float dt) {
    if (slide.where != ABOVE || arena.in || me.pos.z < ROOM_Z - 10.0f || me.pos.z > ROOM_END + 8.0f) return;
    float t = lava.t += dt;
    static struct { float y, u, v; } now[LAVA_W * LAVA_D];
    for (int j = 0; j < LAVA_D; j++)
        for (int i = 0; i < LAVA_W; i++) {
            float x = LAVA_X + i * LAVA_CELL_X, z = LAVA_Z + j * LAVA_CELL_Z;
            int n = j * LAVA_W + i;
            now[n].y = LAVA_Y + LAVA_RISE * (shz_sinf(x * 0.55f + t * 0.9f) + shz_sinf(z * 0.45f - t * 0.7f + x * 0.2f)) * 0.5f;
            now[n].u = x / LAVA_TILE + 0.045f * shz_sinf(z * 0.8f + t * 0.60f) + t * 0.012f;
            now[n].v = z / LAVA_TILE + 0.045f * shz_sinf(x * 0.9f - t * 0.47f) - t * 0.020f;
        }
    for (int m = 0; m < 2; m++) {
        if (!lava.m[m]) continue;
        const uint16_t* at = lava.at[m];
        for (uint32_t k = 0; k < lava.m[m]->mesh_count; k++) {
            DMSVertex* p = lava.m[m]->meshes[k].vertices;       /* x y z u v first, packed or not */
            for (uint32_t v = 0; v < lava.m[m]->meshes[k].vertex_count; v++, p++, at++) {
                p->y = now[*at].y; p->u = now[*at].u; p->v = now[*at].v;
            }
        }
        uint32_t g = (uint32_t)(205.0f + 40.0f * sinf(t * 1.1f));       /* it breathes */
        dc_draw_ex(lava.m[m], &(DCDrawOpts){ .pos = shz_vec3_init(0.0f, m ? LAVA_HAZE : 0.0f, 0.0f), .add = m == 1, .tint = m ? g << 16 | g << 8 | g : 0 });
    }

    /* A bubble goes, now and then, and lights up as it does */
    static shz_vec3_t where;
    static float flash;
    if ((lava.pop -= dt) < 0.0f && lava.splash) {
        lava.pop = 0.9f + 1.6f * (rand() % 100) * 0.01f;
        where = shz_vec3_init((rand() % 190 - 95) * 0.1f, LAVA_Y + 0.15f, 77.0f + (rand() % 350) * 0.1f);
        flash = 1.0f;
        dc_particles_move(lava.splash, where);
        dc_particles_burst(lava.splash, 9);
    }
    flash = toward(flash, 0.0f, dt / 0.8f);
    if (flash > 0.02f) {
        uint32_t r = (uint32_t)(200.0f * flash);
        dc_corona(14, shz_vec3_add(where, shz_vec3_init(0.0f, 0.3f, 0.0f)), r << 16 | r * 2 / 5 << 8 | r / 12, 1.5f + 2.0f * (1.0f - flash), 0);
    }
    if (lava.embers) dc_particles_draw(lava.embers);
    if (lava.splash) dc_particles_draw(lava.splash);
}
