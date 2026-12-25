/* The toy box, past where the slide lands: things to hit, and picophysics to
 * see what comes of it. A domino to knock over a drop, a ball on a chain and a
 * wall of bricks for it, planks that tip under him, and the star. Part of
 * main.c, apart to keep it short. The room itself is in entrance.py (landing);
 * what stands in it is here, in the room's own metres: change both.
 *
 * He is not a body that is pushed about: picophysics only knows him as a
 * capsule that shoves things (moved along with him). What stops him and holds
 * him up is worked out here, against each box where it now is. */
#define PICOPHYSICS_USE_SH4ZAM
#define PICOPHYSICS_MAX_OBJECTS 32
#define PICOPHYSICS_IMPLEMENTATION
#include "dms/picophysics.h"

#define TOY_FLOOR     6.0f
#define TOY_IN        44.0f     /* past this they move */
#define TOY_OUT       128.0f    /* and past this not */
#define TOY_STEP      (1.0f / 60.0f)
#define TOY_REACH     0.8f      /* the club gets what is this near its head */
#define TOY_HAZARD    2.4f      /* the ball coming at him this fast knocks him down */
#define DOMINO_HIGH   10.0f
#define DOMINO_THICK  0.3f
#define DOMINO_Z      53.75f    /* its front foot, that it turns on */
#define BALL_R        1.0f
#define BALL_Z        76.0f
#define BALL_Y        1.6f      /* over the floor */
#define ROPE          9.9f
#define BRICK_Z       80.5f
#define BRICKS        12
#define PLANKS        3
#define TOY_STAR_Z    118.5f
enum { TOY_LEVEL, TOY_HIM, TOY_HINGED, TOY_LOOSE };
enum { DOMINO, PLANK0, BRICK0 = PLANK0 + PLANKS, BOXES = BRICK0 + BRICKS };
static const float toy_planks[PLANKS][2] = { {0.0f, 92.2f}, {1.0f, 99.4f}, {-0.8f, 106.6f} };

static struct {
    bool     live;              /* set up */
    PPBody  *box[BOXES], *ball, *him;
    shz_vec3_t half[BOXES];     /* half their sizes */
    int      on;                /* the box he stands on, or -1 */
    bool     struck;            /* this swing has had its hit */
    bool     fell;              /* the domino is down */
    bool     won;
    float    won_time, left, t;
    DCSceneObject *domino, *wreck;
    DCParticles *puff, *spark, *confetti[3];
} toys = { .on = -1 };

static shz_vec3_t toy_at(float x, float y, float z) { return shz_vec3_init(LANDING_X + x, LANDING_Y + TOY_FLOOR + y, LANDING_Z + z); }
static PPVec3 toy_pp(shz_vec3_t v) { return (PPVec3){ .xyz = { v.x, v.y, v.z } }; }
static float toy_z(void) { return me.pos.z - LANDING_Z; }

/* Where a body is, and its axes */
static shz_vec3_t toy_pose(PPBody* b, float rot[9]) {
    PPVec3 p, x, y, z;
    pp_body_get_position(b, &p); pp_body_get_right(b, &x); pp_body_get_up(b, &y); pp_body_get_forward(b, &z);
    const float r[9] = { x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z };
    memcpy(rot, r, sizeof(r));
    return shz_vec3_init(p.x, p.y, p.z);
}
static shz_vec3_t toy_in(const float r[9], shz_vec3_t v) {
    return shz_vec3_init(v.x * r[0] + v.y * r[1] + v.z * r[2], v.x * r[3] + v.y * r[4] + v.z * r[5], v.x * r[6] + v.y * r[7] + v.z * r[8]);
}
static shz_vec3_t toy_out(const float r[9], shz_vec3_t v) {
    return shz_vec3_init(v.x * r[0] + v.y * r[3] + v.z * r[6], v.x * r[1] + v.y * r[4] + v.z * r[7], v.x * r[2] + v.y * r[5] + v.z * r[8]);
}
/* From the nearest point of a box to p; nothing if p is inside it */
static shz_vec3_t toy_from_box(int i, shz_vec3_t p) {
    float r[9];
    shz_vec3_t at = toy_pose(toys.box[i], r), h = toys.half[i], d = toy_in(r, shz_vec3_sub(p, at));
    shz_vec3_t n = shz_vec3_init(clampf(d.x, -h.x, h.x), clampf(d.y, -h.y, h.y), clampf(d.z, -h.z, h.z));
    return toy_out(r, shz_vec3_sub(d, n));
}

/* ---- What picophysics needs of us ---- */

/* The room's triangles near a shape, turned to face it (as in examples/bowling) */
static int toy_level(const PPVec3* centre, float reach, PPTriangle* out, int max, void* user) {
    (void)user;
    static ColTri tris[COL_QUERY_MAX];
    shz_vec3_t c = shz_vec3_init(centre->x, centre->y, centre->z);
    int n = col_query(slide.col, c, reach, tris, max < COL_QUERY_MAX ? max : COL_QUERY_MAX);
    for (int i = 0; i < n; i++) {
        const ColTri* t = &tris[i];
        bool flip = shz_vec3_dot(shz_vec3_cross(t->edge1, t->edge2), shz_vec3_sub(c, t->v0)) < 0.0f;
        PPVec3 a = toy_pp(t->v0), b = toy_pp(shz_vec3_add(t->v0, flip ? t->edge2 : t->edge1)), d = toy_pp(shz_vec3_add(t->v0, flip ? t->edge1 : t->edge2));
        pp_triangle_init(&out[i], &a, &b, &d, TOY_LEVEL);
    }
    return n;
}
static bool toy_ignore(const void* a, const void* b, BodyKind ka, BodyKind kb, const PPCollision* c, const void* user) {
    (void)a; (void)b; (void)ka; (void)kb; (void)c; (void)user;
    return false;
}

static PPBody* toy_box(int i, shz_vec3_t at, float w, float h, float d, float mass, BodyKind kind) {
    PPVec3 p = toy_pp(at);
    toys.half[i] = shz_vec3_init(w * 0.5f, h * 0.5f, d * 0.5f);
    return toys.box[i] = pp_physics_create_box(w, h, d, &p, mass, kind);
}

/* Everything stood up again */
static void toys_reset(void) {
    pp_physics_clear();
    PPVec3 g = {.xyz = { 0.0f, -14.0f, 0.0f }};
    pp_physics_set_gravity(&g);
    pp_physics_set_triangle_query(toy_level, NULL);
    pp_physics_collision_map_add(TOY_HIM, TOY_HINGED, NULL, toy_ignore);
    pp_physics_collision_map_add(TOY_LEVEL, TOY_HINGED, NULL, toy_ignore);   /* their hinges stop them */
    PPVec3 p, axis = {.xyz = { 1.0f, 0.0f, 0.0f }};

    /* It leans back on its hinge's stop until it is hit, and lies on the other */
    PPBody* b = toy_box(DOMINO, toy_at(0.0f, DOMINO_HIGH * 0.5f, DOMINO_Z - DOMINO_THICK * 0.5f), 2.4f, DOMINO_HIGH, DOMINO_THICK, 6.0f, TOY_HINGED);
    p = toy_pp(toy_at(0.0f, 0.0f, DOMINO_Z));
    pp_constraint_set_hinge_limits(pp_physics_create_hinge_joint(NULL, b, &p, &axis), 0.0f, SHZ_F_PI * 0.5f);

    axis = (PPVec3){.xyz = { 0.0f, 0.0f, 1.0f }};
    for (int i = 0; i < PLANKS; i++) {      /* a weight hung under each brings it level again */
        shz_vec3_t at = toy_at(toy_planks[i][0], -0.175f, toy_planks[i][1]);
        b = toy_box(PLANK0 + i, at, 2.6f, 0.35f, 5.0f, 4.0f, TOY_HINGED);
        pp_body_add_sphere(b, 0.45f, 8.0f, TOY_HINGED, 0.0f, -1.6f, 0.0f);
        pp_body_set_angular_damping(b, 1.2f);
        pp_body_set_never_sleeps(b, true);
        p = toy_pp(at);
        pp_constraint_set_hinge_limits(pp_physics_create_hinge_joint(NULL, b, &p, &axis), -0.75f, 0.75f);
    }
    for (int i = 0; i < BRICKS; i++) {
        b = toy_box(BRICK0 + i, toy_at((i % 4 - 1.5f) * 1.2f, 0.6f + (i / 4) * 1.2f, BRICK_Z), 1.18f, 1.2f, 0.8f, 1.0f, TOY_LOOSE);
        pp_body_set_friction(b, 0.6f);
        pp_body_set_bounce(b, 0.1f);
    }
    p = toy_pp(toy_at(0.0f, BALL_Y, BALL_Z));
    toys.ball = pp_physics_create_sphere(BALL_R, &p, 14.0f, TOY_LOOSE);
    pp_body_limit_velocity(toys.ball, 9.0f);
    pp_body_set_angular_damping(toys.ball, 0.25f);
    p = toy_pp(toy_at(0.0f, BALL_Y + ROPE, BALL_Z));
    pp_physics_create_ball_joint(NULL, toys.ball, &p);
    p = toy_pp(shz_vec3_add(me.pos, shz_vec3_init(0.0f, 0.85f, 0.0f)));
    toys.him = pp_physics_create_capsule(0.34f, 1.6f, &p, 0.0f, TOY_HIM);
    toys.live = true;
    toys.fell = toys.won = toys.struck = false;
    toys.won_time = toys.left = 0.0f;
    toys.on = -1;
}

static void toys_load(DCScene* scene) {
    toys.domino = dc_scene_find(scene, "Domino");
    toys.wreck = dc_scene_find(scene, "Wreck");
    toys.puff = dc_particles_create(60, &(DCParticleOpts){
        .spread = shz_vec3_init(1.3f, 0.1f, 1.0f), .speed = shz_vec3_init(0.0f, 0.8f, 0.0f), .speed_spread = shz_vec3_init(1.6f, 0.6f, 1.6f),
        .life = 0.9f, .life_spread = 0.3f, .size = 0.35f, .size_spread = 0.15f, .grow = 2.0f, .start = 0x504840, .middle = 0x302820 });
    toys.spark = dc_particles_create(40, &(DCParticleOpts){
        .speed = shz_vec3_init(0.0f, 1.5f, 0.0f), .speed_spread = shz_vec3_init(3.0f, 2.5f, 3.0f), .gravity = 8.0f,
        .life = 0.5f, .life_spread = 0.2f, .size = 0.28f, .size_spread = 0.12f, .grow = 0.3f, .spin = 4.0f,
        .start = 0xFFF0B0, .middle = 0xFF9030, .texture = ASSETS "level/sparkle.dt" });
    static const uint32_t bits[3] = { 0xFF5060, 0x50C0FF, 0xFFE050 };
    for (int i = 0; i < 3; i++)
        toys.confetti[i] = dc_particles_create(50, &(DCParticleOpts){
            .spread = shz_vec3_init(0.4f, 0.2f, 0.4f), .speed = shz_vec3_init(0.0f, 7.0f, 0.0f), .speed_spread = shz_vec3_init(3.5f, 2.5f, 3.5f),
            .gravity = 6.0f, .life = 2.2f, .life_spread = 0.5f, .size = 0.16f, .size_spread = 0.05f, .spin = 6.0f, .start = bits[i], .middle = bits[i] });
}
static void toys_free(void) {
    if (toys.puff) dc_particles_free(toys.puff);
    if (toys.spark) dc_particles_free(toys.spark);
    for (int i = 0; i < 3; i++) if (toys.confetti[i]) dc_particles_free(toys.confetti[i]);
    pp_physics_clear();
}

/* ---- Him against them: from go() ---- */

static bool toys_near(void) { return toys.live && slide.where == BELOW && toy_z() < TOY_OUT + 8.0f; }

/* Kept out of their sides: his feet are at p less up */
static void toys_push(shz_vec3_t* p, float up) {
    if (!toys_near()) return;
    for (int i = 0; i < BOXES; i++)
        for (int k = 0; k < 2; k++) {       /* his middle, and his head */
            shz_vec3_t c = shz_vec3_init(p->x, p->y - up + (k ? 1.25f : STEP + RADIUS + 0.05f), p->z), d = toy_from_box(i, c);
            float far = shz_vec3_magnitude(d), flat = hypotf(d.x, d.z);
            if (far >= RADIUS || flat < 0.3f * far || flat < 1e-4f) continue;
            p->x += d.x / flat * (RADIUS - far); p->z += d.z / flat * (RADIUS - far);
        }
    PPVec3 b;
    pp_body_get_position(toys.ball, &b);
    float x = p->x - b.x, z = p->z - b.z, y = clampf(b.y, p->y - up + 0.3f, p->y - up + 1.4f) - b.y, flat = hypotf(x, z);
    float far = sqrtf(flat * flat + y * y), out = BALL_R + RADIUS;
    if (far < out && flat > 1e-3f) { p->x += x / flat * (out - far); p->z += z / flat * (out - far); }
}

/* Held up by one, if it is the highest thing under him */
static void toys_ground(ColGroundHit* g) {
    toys.on = -1;
    if (!toys_near()) return;
    shz_vec3_t from = shz_vec3_init(me.pos.x, me.pos.y + STEP + 0.05f, me.pos.z);
    for (int i = 0; i < BOXES; i++) {
        float r[9];
        shz_vec3_t at = toy_pose(toys.box[i], r), h = toys.half[i];
        shz_vec3_t o = toy_in(r, shz_vec3_sub(from, at)), d = shz_vec3_init(-r[1], -r[4], -r[7]);
        float in = 0.0f, out = 100.0f;
        for (int a = 0; a < 3; a++) {
            if (fabsf(d.e[a]) < 1e-5f) { if (fabsf(o.e[a]) > h.e[a]) out = -1.0f; continue; }
            float k = 1.0f / d.e[a], t0 = (-h.e[a] - o.e[a]) * k, t1 = (h.e[a] - o.e[a]) * k;
            in = fmaxf(in, fminf(t0, t1)); out = fminf(out, fmaxf(t0, t1));
        }
        if (in <= 0.0f || in > out) continue;
        float y = from.y - in;
        if (g->hit && g->y >= y) continue;
        g->hit = 1; g->y = y;
        toys.on = i;
    }
}

/* ---- Every frame ---- */

/* The club comes down in front of him: whatever is there goes the way he faces */
static void toys_hit(void) {
    shz_sincos_t s = shz_sincosf(me.yaw);
    shz_vec3_t head = shz_vec3_init(me.pos.x + s.sin * 1.0f, me.pos.y + 0.95f, me.pos.z + s.cos * 1.0f);
    bool any = false;
    for (int i = 0; i < BOXES; i++) {
        if (i >= PLANK0 && i < BRICK0) continue;
        if (shz_vec3_magnitude(toy_from_box(i, head)) > TOY_REACH) continue;
        if (i == DOMINO) { if (!toys.fell) pp_body_set_angular_velocity(toys.box[i], 0.85f, 0.0f, 0.0f); }
        else {
            pp_body_set_velocity(toys.box[i], s.sin * 5.0f, 1.5f, s.cos * 5.0f);
            pp_body_set_angular_velocity(toys.box[i], s.cos * 3.0f, (rand() % 5 - 2) * 1.0f, -s.sin * 3.0f);
        }
        any = true;
    }
    PPVec3 p, v;
    pp_body_get_position(toys.ball, &p);
    if (shz_vec3_magnitude(shz_vec3_sub(head, shz_vec3_init(p.x, p.y, p.z))) - BALL_R <= TOY_REACH) {
        pp_body_get_velocity(toys.ball, &v);
        pp_body_set_velocity(toys.ball, v.x * 0.3f + s.sin * 6.0f, v.y, v.z * 0.3f + s.cos * 6.0f);
        any = true;
    }
    if (any && toys.spark) { dc_particles_move(toys.spark, head); dc_particles_burst(toys.spark, 18); }
}

static void toys_update(float dt) {
    if (slide.where != BELOW) { toys.live = false; return; }
    if (!toys.live) toys_reset();
    toys.t += dt;
    float z = toy_z();
    if (z < TOY_IN - 8.0f || z > TOY_OUT) return;

    if (me.state != SWING) toys.struck = false;
    else if (!toys.struck && playing(CLUB_SWING) && dc_model_anim_time(me.m) > 0.22f) { toys.struck = true; toys_hit(); }

    int steps = 0;
    for (toys.left += dt; toys.left >= TOY_STEP && steps < 3; toys.left -= TOY_STEP, steps++) {
        PPVec3 to = toy_pp(shz_vec3_add(me.pos, shz_vec3_init(0.0f, 0.85f, 0.0f)));
        PPVec3 was;
        pp_body_get_position(toys.him, &was);
        if (hypotf(to.x - was.x, to.z - was.z) + fabsf(to.y - was.y) > 1.0f) pp_body_set_position(toys.him, to.x, to.y, to.z);
        pp_body_move_kinematic(toys.him, &to, TOY_STEP);
        if (toys.on >= PLANK0 && toys.on < BRICK0 && me.state != AIR) {     /* his weight */
            PPVec3 at = toy_pp(me.pos), w = {.xyz = { 0.0f, -65.0f, 0.0f }};
            pp_body_add_force_at_position(toys.box[toys.on], &at, &w);
        }
        pp_physics_step(TOY_STEP, 6, 2);
    }
    if (steps == 3) toys.left = 0.0f;

    float r[9];
    /* The domino is down: a thump of dust along the far edge */
    toy_pose(toys.box[DOMINO], r);
    if (!toys.fell && r[4] < 0.03f) {
        toys.fell = true;
        if (toys.puff) { dc_particles_move(toys.puff, toy_at(0.0f, 0.2f, 62.6f)); dc_particles_burst(toys.puff, 40); }
    }
    /* On a plank that leans, he slides to its low side */
    if (toys.on >= PLANK0 && toys.on < BRICK0 && me.state != AIR) {
        toy_pose(toys.box[toys.on], r);
        if (fabsf(r[1]) > 0.10f) me.pos.x -= r[1] * 4.5f * dt;
    }
    /* The ball, coming back at him */
    PPVec3 b, v;
    pp_body_get_position(toys.ball, &b); pp_body_get_velocity(toys.ball, &v);
    float x = me.pos.x - b.x, dz = me.pos.z - b.z, far = hypotf(x, dz);
    if (me.state != AIR && far < BALL_R + RADIUS + 0.15f && b.y - BALL_R < me.pos.y + BODY && (v.x * x + v.z * dz) / (far + 0.01f) > TOY_HAZARD) {
        me.yaw = atan2f(-x, -dz);
        me.speed = -5.0f;
        me.vy = 5.0f;
        me.state = AIR; me.leap = me.hop = false; me.late = 0.0f;
        play(JUMP_TO_FALL, 0.08f);
        if (toys.spark) { dc_particles_move(toys.spark, shz_vec3_add(me.pos, shz_vec3_init(0.0f, 1.0f, 0.0f))); dc_particles_burst(toys.spark, 14); }
    }
    /* Where a fall puts him back */
    if (me.state != AIR && toys.on < 0) {
        if (z > 111.5f)                      me.safe = toy_at(0.0f, 0.0f, 113.0f);
        else if (z > 82.0f && z < 88.5f)     me.safe = toy_at(0.0f, 0.0f, 86.0f);
        else if (z > 63.0f && z < 80.0f)     me.safe = toy_at(-2.5f, 0.0f, 66.0f);
        else if (z > TOY_IN && z < 54.0f)    me.safe = toy_at(0.0f, 0.0f, 48.0f);
    }
    if (!toys.won && hypotf(me.pos.x - LANDING_X, z - TOY_STAR_Z) < 1.1f && me.pos.y < LANDING_Y + TOY_FLOOR + 2.0f && z > 112.0f) {
        toys.won = true;
        for (int i = 0; i < 3; i++) if (toys.confetti[i]) { dc_particles_move(toys.confetti[i], toy_at((i - 1) * 2.5f, 0.5f, TOY_STAR_Z)); dc_particles_burst(toys.confetti[i], 50); }
    }
    if (toys.won) toys.won_time += dt;
}

static void toys_draw(void) {
    if (!toys_near() || toy_z() < 12.0f || toy_z() > TOY_OUT + 8.0f) return;
    static const uint32_t tints[] = { 0xE84848, 0xF8A030, 0xF8E050, 0x58C860, 0x4898F0, 0xA868E0, 0xF078B0 };
    DMSModel* block = arena.block ? arena.block->m : NULL;
    float r[9];
    for (int i = 0; i < BOXES && block; i++) {
        shz_vec3_t at = toy_pose(toys.box[i], r), h = toys.half[i];
        if (i == DOMINO) { if (toys.domino && toys.domino->m) dc_draw_ex(toys.domino->m, &(DCDrawOpts){ .pos = at, .rot = r }); continue; }
        dc_draw_ex(block, &(DCDrawOpts){ .pos = at, .rot = r, .stretch = { .x = h.x * 2.0f, .y = h.y * 2.0f, .z = h.z * 2.0f },
            .tint = i < BRICK0 ? tints[(i - PLANK0) * 2 + 1] : tints[(i * 5 + i / 4) % COUNT(tints)] });
        if (i < BRICK0 && toys.wreck && toys.wreck->m)      /* the weight under it */
            dc_draw_ex(toys.wreck->m, &(DCDrawOpts){ .pos = shz_vec3_sub(at, shz_vec3_scale(shz_vec3_init(r[3], r[4], r[5]), 1.6f)), .rot = r, .scale = 0.45f });
    }
    shz_vec3_t at = toy_pose(toys.ball, r);
    if (toys.wreck && toys.wreck->m) dc_draw_ex(toys.wreck->m, &(DCDrawOpts){ .pos = at, .rot = r, .scale = BALL_R });
    if (block) for (int i = 0; i < 9; i++) {                /* its chain, every other link turned */
        shz_vec3_t up = shz_vec3_init(r[3], r[4], r[5]);
        dc_draw_ex(block, &(DCDrawOpts){ .pos = shz_vec3_add(at, shz_vec3_scale(up, BALL_R + 0.5f + i)), .rot = r,
            .stretch = { .x = i & 1 ? 0.10f : 0.26f, .y = 0.9f, .z = i & 1 ? 0.26f : 0.10f }, .tint = 0xB0B0C0 });
    }
    if (arena.star && arena.star->m && toys.won_time < 1.0f) {
        float up = toys.won_time;
        at = toy_at(0.0f, 1.2f + 0.12f * sinf(toys.t * 2.5f) + up * 2.0f, TOY_STAR_Z);
        dc_draw_ex(arena.star->m, &(DCDrawOpts){ .pos = at, .yaw = toys.t * (toys.won ? 12.0f : 2.0f), .scale = 1.3f * (1.0f - up * 0.9f) });
        dc_corona(4, at, 0xFFD860, toys.won ? 1.5f + 3.0f * up : 1.6f, 0);
    }
    if (toys.puff) dc_particles_draw(toys.puff);
    if (toys.spark) dc_particles_draw(toys.spark);
    for (int i = 0; i < 3; i++) if (toys.confetti[i]) dc_particles_draw(toys.confetti[i]);
}
