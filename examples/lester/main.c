#include <kos.h>
#include <sh4zam/shz_sh4zam.h>
#include <math.h>
#include <stdio.h>
#include "dms/dc_engine.h"
#include "dms/dc_input.h"
#include "dms/dc_camera.h"
#include "dms/dc_model.h"
#include "dms/dc_draw.h"
#include "dms/dc_draw2d.h"
#include "dms/dc_beam.h"
#include "dms/dc_corona.h"
#include "dms/dc_particles.h"
#include "dms/collision.h"
#include "dms/dc_scene.h"

/* Where assets are read from: /pc/ over dcload; on a disc the engine finds them at /cd/ */
#ifndef ASSETS
#define ASSETS "/pc/"
#endif

/* Lester on a test floor. The controls are in README.md. Metres and seconds. */

#define WALK_SPEED    1.5f
#define RUN_SPEED     5.0f
#define CROUCH_SPEED  1.1f
#define RUN_FROM      2.4f    /* the run clip from this speed up, */
#define WALK_FROM     2.0f    /* and the walk again below this */
#define ACCEL         14.0f
#define TURN_EASE     12.0f   /* how eagerly he turns to where the stick points */
#define TURN_MAX      11.0f   /* and the fastest he does, radians a second */
#define AIR_TURN_MAX  4.0f

#define JUMP_SPEED    7.2f    /* 1.3 m up with the button held */
#define LEAP_PUSH     1.30f   /* with run held, off he goes this much faster, */
#define LEAP_SPEED    7.6f    /* and a little higher */
#define FALL          20.0f
#define FALL_SHORT 42.0f   /* still rising with the button let go */
#define JUMP_BUFFER   0.12f   /* pressed this soon before landing still counts */
#define JUMP_LATE     0.10f   /* and so does this soon after stepping off an edge */
#define JUMP_FROM     0.10f   /* Jump_Start is begun this far in, */
#define JUMP_LEAVES   0.21f   /* and his feet leave the ground here */

#define RADIUS        0.30f
#define STEP          0.35f

#define TORCH_SPREAD  0.24f   /* half the beam's angle, radians */
#define TORCH_REACH   10.0f
#define TORCH_DIP     0.16f   /* lit this much below where he points it: a whole pool on the floor */
#define TORCH_COLOUR  0x38FF48  /* green: it is for seeing what is hidden */
#define TORCH_CONE    3.0f    /* how bright the cone is in the air */

/* Aimed with the d-pad: the whole arm, from the shoulder. Radians. */
#define AIM_SPEED     1.3f
#define AIM_SIDE      1.05f
#define AIM_UP        0.80f

/* The door's switch: light on it this long and it shows itself */
#define SWITCH_TIME   3.0f
#define SWITCH_FADE   5.0f    /* the light gone, a whole glow is lost in this long */
#define SWITCH_REACH  1.9f    /* the club gets it from here */
#define DOOR_LIFT     6.2f
#define DOOR_TIME     2.5f

/* The long room past the door: a line over a drop, seen only where the torch is
 * on it, and with the torch out his feet stay put. Laid out in entrance.py */
#define ROOM_Z        70.0f
#define ROOM_Y        6.0f
#define LINE_WIDE     0.16f   /* as drawn; he is held up 0.25 either side of its middle */
#define LINE_PIECE    0.5f    /* it lights up in pieces about this long */
#define LINE_LINGER   0.7f    /* seconds it takes to fade with the light gone */
#define PAD_HALF      1.1f
#define ROOM_END      120.0f
#define LAVA_Y        -0.5f     /* entrance.py's LAVA */
static const float pads[][2] = { {-6, 84}, {5, 93}, {-3, 103}, {3.6f, 144.6f} };
static const float line[][2] = { {0, 75}, {2.5f, 79.5f}, {-6, 84}, {-1.5f, 88}, {5, 93}, {7.5f, 98},
                                 {-3, 103}, {-6.5f, 108}, {1, 114} };
/* The room after: bamboo over the same drop, got across by jumping from one to
 * the next. On one he can turn but not step off, and hops a set distance. */
#define SHOOTS_FROM   131.0f
#define SHOOTS_TO     157.0f
#define SHOOT_HALF    0.5f
#define HOP_SPEED     3.6f    /* 2.6 m with jump held and the stick right over; less, less */
static const float shoots[][2] = {
    {0.5f, 132.9f}, {-1.2f, 134.7f}, {-3.4f, 135.8f}, {-4.6f, 138.0f}, {-2.6f, 139.5f}, {-0.6f, 141.0f}, {1.6f, 142.2f},
    {3.0f, 133.6f}, {5.2f, 135.0f}, {6.9f, 136.9f}, {7.2f, 139.4f}, {5.2f, 141.0f},
    {5.2f, 147.2f}, {6.6f, 149.3f}, {4.6f, 150.8f}, {2.3f, 151.8f}, {0.2f, 153.2f}, {-1.8f, 154.7f},
    {1.2f, 146.6f}, {-1.0f, 147.9f}, {-3.3f, 148.9f}, {-4.9f, 150.9f}, {-4.2f, 153.3f} };
/* The last room: its own level, arena.dms. A lap of the walls on towers of
 * blocks, with blocks that move in the way. Where they all are is in arena.h */
typedef enum { FALLS, RISES, LIFT } MoverKind;
typedef struct { float x, y, z, half; MoverKind kind; float start; } Mover;
#include "arena.h"
#include "tunnel.h"
#include "water.h"
#include "hall.h"
#define ARENA_IN      166.0f  /* past this it is the arena, and the door shuts */
#define ARENA_OUT     163.0f
#define BODY          1.5f    /* his height, to the blocks */
#define FALLS_TIME    3.6f    /* seconds a round, for each kind */
#define RISES_TIME    3.0f
#define LIFT_TIME     5.0f
/* The slide out of it: nothing to hold on to, so all there is is falling. He is
 * kept inside the pipe and that is it; steering only leans on him. In tunnel.h */
#define SLIDE_MOUTH   3.6f    /* this near its middle he is in it */
#define SLIDE_LIP     4.7f
#define SLIDE_DRAG    0.024f  /* the air, times speed squared: about 20 m/s at most */
#define SLIDE_STEER   13.0f
#define SLIDE_HOP     6.0f
#define SLIDE_CAM     4.2f    /* how far behind him the camera is */
#define PLUG_HALF     3.25f   /* what shuts it until the star is won */
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

#define SCULPTURE_SPIN 40.0f  /* degrees a second */

#define INK_WIDTH     0.010f  /* his outline */

/* How fast the ground goes by in each clip, measured from the feet */
#define WALK_CLIP     0.91f
#define RUN_CLIP      5.02f
#define CROUCH_CLIP   0.64f

typedef enum { GROUND, WINDUP, AIR, LAND, SWING } State;

enum { IDLE, WALK, RUN, CROUCH_IDLE, CROUCH_WALK, JUMP_START, JUMP_LOOP, JUMP_TO_FALL,
       FALL_LOOP, JUMP_LAND, CLUB_SWING, TORCH_HOLD, CLIPS };
static const char* const clip_names[CLIPS] = {
    "Idle", "Walk", "Run", "Crouch_Idle", "Crouch_Walk", "Jump_Start", "Jump_Loop", "Jump_To_Fall",
    "Fall_Loop", "Jump_Land", "Club_Swing", "Torch_Hold" };
static int clip[CLIPS];

static struct {
    DMSModel*  m;
    shz_vec3_t pos;         /* his feet */
    float      yaw, speed, vy;
    float      draw_y;      /* pos.y eased, so a step up is not a jolt */
    State      state;
    float      jump_wait;   /* a jump asked for, this long left to give it */
    bool       leap;        /* this jump is a long one */
    float      late;        /* just off an edge: this long left to jump after all */
    bool       hop;         /* this one is off a bamboo shoot */
    bool       torch;
    shz_vec3_t safe;        /* in the long room, where a fall puts him back */
    float      aim_yaw, aim_up;     /* the torch arm, off where the clip holds it */
} me;

static struct {
    DCSceneObject *plate, *leaf;
    float lit;              /* 0 to 1: how long the light has been on it */
    bool  shown, hit;
    float flash;            /* 1 as it shows itself, dying away */
    float lift;             /* 0 shut, 1 open */
} door;

static struct { DCSceneObject* leaf; float lift; bool open; }
    door2,                  /* at the end of the line */
    door3;                  /* and of the bamboo */

static struct {
    DCSceneObject *obj, *block, *star;
    ColWorld *col, *before;     /* what is solid in it, and in everything before it */
    bool  in;
    int   reached;          /* 0 not up yet, 1 the start, then a corner more each time */
    bool  won;
    float won_time, wall;   /* wall: how much the unseen one shows */
    float t;
    float low[COUNT(movers)], high[COUNT(movers)];  /* each block's bottom and top now */
} arena;

static struct {
    DCSceneObject *tunnel, *landing;
    ColWorld*  col;             /* of the landing */
    enum { ABOVE, SLIDING, BELOW } where;
    shz_vec3_t vel, up;         /* up: from the wall he is on to the middle */
    float      along;           /* how far down it he is */
    bool       touching;
    float      t;
    float      rot[9];          /* how he lies: his x, y and z in the world */
    DCImage*   shine;
} slide;

static DCCamera  camera;
static float     cam_dist = 3.8f;
static ColWorld* col;

static float wrap(float a) {
    while (a >  SHZ_F_PI) a -= 2.0f * SHZ_F_PI;
    while (a < -SHZ_F_PI) a += 2.0f * SHZ_F_PI;
    return a;
}
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float toward(float v, float to, float step) { return v + clampf(to - v, -step, step); }

/* ================================================================
 * Clips
 * ================================================================ */

static bool playing(int c) { return dc_model_get_anim(me.m) == clip[c]; }
static void play(int c, float blend) { if (!playing(c)) dc_model_blend_anim(me.m, clip[c], blend); }

/* The clip would run out this frame: time to go on to the next, before it
 * comes round to its start again */
static bool ending(float dt) {
    return dc_model_anim_time(me.m) + dt >= dc_model_anim_length(me.m, dc_model_get_anim(me.m));
}

/* Standing or on the move. Returns how fast to play it so his feet keep up
 * with the ground. */
static float play_ground(bool crouch, float blend) {
    int want; float rate = 1.0f;
    if (me.speed < 0.15f)  want = crouch ? CROUCH_IDLE : IDLE;
    else if (crouch)       { want = CROUCH_WALK; rate = me.speed / CROUCH_CLIP; }
    else if (me.speed > (playing(RUN) ? WALK_FROM : RUN_FROM)) { want = RUN; rate = me.speed / RUN_CLIP; }
    else                   { want = WALK; rate = me.speed / WALK_CLIP; }

    if (!playing(want)) {
        /* Between walk and run the same foot stays forward */
        bool stride = (want == RUN && playing(WALK)) || (want == WALK && playing(RUN));
        float at = stride ? dc_model_anim_time(me.m) / dc_model_anim_length(me.m, dc_model_get_anim(me.m)) : 0.0f;
        play(want, blend);
        if (stride) me.m->skeleton->currentTime = at * dc_model_anim_length(me.m, clip[want]);
    }
    return clampf(rate, 0.5f, 2.2f);
}

/* ================================================================
 * Moving
 * ================================================================ */

/* The door this far up, and with it what stops him, the light and the camera:
 * the level's mesh of that name. The collision grid goes by x and z only
 * and reads heights from the mesh, so moving that straight up is all it takes. */
static void door_lift(DMSModel* level, const char* mesh, DCSceneObject* leaf, float* now, float lift) {
    float up = (lift - *now) * DOOR_LIFT;
    if (up == 0.0f) return;
    *now = lift;
    if (leaf) leaf->pos.y += up;
    if (!level->material_names) return;
    for (uint32_t i = 0; i < level->mesh_count; i++)
        if (!strcmp(level->material_names[i], mesh))
            for (uint32_t v = 0; v < level->meshes[i].vertex_count; v++) level->meshes[i].vertices[v].y += up;
}

static void spawn(void) {
    slide.where = ABOVE;
    camera.fov = 60.0f;
    me.pos = shz_vec3_init(0.0f, 0.0f, 0.0f);
    me.yaw = me.speed = me.vy = me.draw_y = me.jump_wait = 0.0f;
    me.state = GROUND;
    dc_model_set_anim(me.m, clip[IDLE]);
    camera.yaw = 0.0f;
    camera.pitch = 0.2f;
}

static void put_back(void);
#include "toybox.h"
#include "crypt.h"

/* Where every block is, and whether one coming down has him under it */
static bool movers_move(float dt) {
    arena.t += dt;
    bool caught = false;
    for (int i = 0; i < COUNT(movers); i++) {
        const Mover* m = &movers[i];
        float every = m->kind == FALLS ? FALLS_TIME : m->kind == RISES ? RISES_TIME : LIFT_TIME;
        float c = arena.t / every + m->start; c -= floorf(c);
        if (m->kind == LIFT) {
            arena.high[i] = m->y + sinf(c * 2.0f * SHZ_F_PI) * 1.1f;
            arena.low[i] = arena.high[i] - 0.5f;
        } else if (m->kind == RISES) {
            float k = c < 0.45f ? 0.0f : c < 0.6f ? (c - 0.45f) / 0.15f : c < 0.8f ? 1.0f : (1.0f - c) / 0.2f;
            arena.high[i] = m->y - 1.6f + 3.8f * k * k * (3.0f - 2.0f * k);
            arena.low[i] = arena.high[i] - 4.8f;
        } else {
            /* Waits up, shivers, drops, stays, and climbs back */
            float k = c < 0.50f ? 1.0f : c < 0.58f ? 1.0f - (c - 0.50f) / 0.08f * (c - 0.50f) / 0.08f : c < 0.72f ? 0.0f : (c - 0.72f) / 0.28f;
            float shiver = c > 0.38f && c < 0.50f ? 0.06f * sinf(arena.t * 60.0f) : 0.0f;
            arena.low[i] = m->y + 0.03f + 4.2f * k + shiver;
            arena.high[i] = arena.low[i] + 5.0f;
            if (c > 0.50f && c < 0.60f && fabsf(me.pos.x - m->x) < m->half + 0.1f && fabsf(me.pos.z - m->z) < m->half + 0.1f &&
                me.pos.y < arena.high[i] - 1.0f && me.pos.y > m->y - 0.5f && me.pos.y + BODY > arena.low[i]) caught = true;
        }
    }
    return caught;
}

/* Kept out of their sides */
static void movers_push(shz_vec3_t* p) {
    for (int i = 0; i < COUNT(movers); i++) {
        if (p->y > arena.high[i] - STEP || p->y + BODY < arena.low[i]) continue;
        float x = p->x - movers[i].x, z = p->z - movers[i].z, out = movers[i].half + RADIUS;
        if (fabsf(x) >= out || fabsf(z) >= out) continue;
        if (fabsf(x) > fabsf(z)) p->x = movers[i].x + (x < 0.0f ? -out : out);
        else                     p->z = movers[i].z + (z < 0.0f ? -out : out);
    }
}

/* Stood on, if one is the highest thing under him */
static float slide_from(shz_vec3_t p) { return hypotf(p.x - SLIDE_X, p.z - SLIDE_Z); }

static void movers_ground(ColGroundHit* g) {
    /* What shuts the slide, or the rim round it */
    float d = slide_from(me.pos), top = -1000.0f;
    if (!arena.won && fmaxf(fabsf(me.pos.x - SLIDE_X), fabsf(me.pos.z - SLIDE_Z)) < PLUG_HALF) top = ROOM_Y + 0.3f;
    else if (arena.won && d < SLIDE_LIP) top = ROOM_Y + 0.6f * clampf((SLIDE_LIP - d) / 0.6f, 0.0f, 1.0f);
    if (top <= me.pos.y + STEP + 0.05f && (!g->hit || top > g->y)) { g->hit = 1; g->y = top; }
    for (int i = 0; i < COUNT(movers); i++) {
        float top = arena.high[i], half = movers[i].half + 0.1f;
        if (fabsf(me.pos.x - movers[i].x) > half || fabsf(me.pos.z - movers[i].z) > half) continue;
        if (top > me.pos.y + STEP + 0.05f || (g->hit && g->y > top)) continue;
        g->hit = 1;
        g->y = top;
    }
}

static void take_off(bool long_one) {
    me.state = AIR;
    me.late = 0.0f;
    me.leap = long_one;
    me.vy = long_one ? LEAP_SPEED : JUMP_SPEED;
    if (long_one) me.speed *= LEAP_PUSH;
}

static void go(shz_vec3_t move, float dt) {
    /* The ball that keeps him off walls floats above what he can step onto */
    float up = STEP + RADIUS;
    shz_vec3_t to = shz_vec3_init(me.pos.x + move.x, me.pos.y + up, me.pos.z + move.z);
    toys_push(&to, up);
    crypt_push(&to);
    to = col_move_steps(col, to, RADIUS, me.pos.y, STEP);
    me.pos.x = to.x; me.pos.z = to.z;
    if (arena.in && slide.where == ABOVE) movers_push(&me.pos);

    ColGroundHit g = col_ground(col, shz_vec3_init(me.pos.x, me.pos.y + STEP + 0.05f, me.pos.z), 100.0f);
    if (arena.in && slide.where == ABOVE) movers_ground(&g);
    toys_ground(&g);
    if (me.state != AIR) {
        if (g.hit && me.pos.y - g.y <= STEP) { me.pos.y = g.y; return; }
        if (me.state == WINDUP) take_off(me.leap);      /* about to jump: he still does */
        else {
            me.state = AIR;                     /* off an edge */
            me.vy = 0.0f;
            me.leap = me.hop = false;
            me.late = JUMP_LATE;
            play(JUMP_TO_FALL, 0.2f);
        }
    }
    me.pos.y += me.vy * dt;
    if (me.vy <= 0.0f && g.hit && me.pos.y <= g.y) {
        me.pos.y = g.y;
        me.vy = 0.0f;
        me.state = LAND;
    }
}

static int bone(const char* name) {
    for (int i = 0; i < me.m->skeleton->boneCount; i++)
        if (!strcmp(me.m->skeleton->bones[i].name, name)) return i;
    return 0;
}

/* In the long room it is look or walk, never both */
static bool planted(void) { return me.torch && me.pos.z > ROOM_Z && me.pos.z < ROOM_END && me.state != AIR; }

static int on_pad(float x, float z) {
    for (int i = 0; i < COUNT(pads); i++)
        if (fabsf(x - pads[i][0]) < PAD_HALF && fabsf(z - pads[i][1]) < PAD_HALF) return i;
    return -1;
}

/* The bamboo shoot he is standing on, or -1 */
static int on_shoot(void) {
    if (me.state == AIR || me.pos.z < SHOOTS_FROM || me.pos.z > SHOOTS_TO) return -1;
    for (int i = 0; i < COUNT(shoots); i++)
        if (fabsf(me.pos.x - shoots[i][0]) <= SHOOT_HALF && fabsf(me.pos.z - shoots[i][1]) <= SHOOT_HALF) return i;
    return -1;
}

/* Remembers the last safe place he stood, and puts him there when he falls */
static void put_back(void) {
    me.pos = me.safe;
    me.draw_y = me.pos.y;
    me.speed = me.vy = me.jump_wait = 0.0f;
    me.state = GROUND;
    dc_model_set_anim(me.m, clip[IDLE]);
}

/* The last room: a fall to the grass, once he is up, is back to the last corner */
static void arena_update(bool caught, float dt) {
    if (caught || (arena.reached && !arena.won && me.state != AIR && me.pos.y < ARENA_LAP_Y - 5.0f)) { put_back(); return; }
    bool stood = me.state != AIR && fabsf(me.pos.y - ARENA_LAP_Y) < 0.3f;
    float x = me.pos.x, z = me.pos.z;
    if (stood && !arena.reached && fabsf(x - arena_start[0]) < 1.4f && z < arena_start[1] + 1.5f) {
        arena.reached = 1;
        me.safe = shz_vec3_init(arena_start[0], ARENA_LAP_Y, arena_start[1]);
    }
    for (int i = 0; i < 4 && stood; i++)
        if (fabsf(x - arena_corners[i][0]) < ARENA_CORNER_HALF && fabsf(z - arena_corners[i][1]) < ARENA_CORNER_HALF && arena.reached < i + 2) {
            arena.reached = i + 2;
            me.safe = shz_vec3_init(arena_corners[i][0], ARENA_LAP_Y, arena_corners[i][1]);
        }
    if (stood && !arena.won && hypotf(x - arena_reward[0], z - arena_reward[1]) < 1.0f) { arena.won = true; arena.won_time = 0.0f; }
    if (arena.won) arena.won_time += dt;

    /* The unseen wall shows a little when he is up against it */
    float near = z < ARENA_WALL_END && me.pos.y > ARENA_LAP_Y - 2.0f ? clampf((1.3f - fabsf(x - ARENA_WALL_X)) / 0.7f, 0.0f, 1.0f) : 0.0f;
    arena.wall = toward(arena.wall, near, dt / 0.25f);
}

/* Which level is the one now: only that one is drawn, and solid */
static void arena_switch(DCSceneObject* level) {
    if (!arena.obj || !arena.col) return;
    if (slide.tunnel) slide.tunnel->hidden = !(arena.in && arena.won) && slide.where == ABOVE;
    if (slide.landing) slide.landing->hidden = slide.where == ABOVE || slide.along < (COUNT(slide_path) - 1) * SLIDE_STEP - 80.0f;
    if (slide.where != ABOVE) {
        level->hidden = true;
        arena.obj->hidden = slide.along > 40.0f;
        if (slide.where == BELOW) dc_beam_onto(col = slide.col);
        return;
    }
    if (!arena.in && me.pos.z > ARENA_IN) arena.in = true;
    else if (arena.in && me.pos.z < ARENA_OUT) { arena.in = arena.won = false; arena.reached = 0; }
    col = arena.in ? arena.col : arena.before;
    dc_beam_onto(col);
    level->hidden = arena.in && door3.lift <= 0.0f;
    arena.obj->hidden = !arena.in && door3.lift <= 0.0f;
}

static void block_draw(float x, float y, float z, float wide, float high, uint32_t tint) {
    dc_draw_ex(arena.block->m, &(DCDrawOpts){ .pos = shz_vec3_init(x, y, z), .stretch = { .x = wide, .y = high, .z = wide }, .tint = tint });
}

static void arena_draw(void) {
    if (arena.obj && arena.obj->hidden) return;
    if (!arena.block || !arena.block->m) return;
    for (int i = 0; i < COUNT(movers); i++) {
        const Mover* m = &movers[i];
        float wide = m->half * 2.0f, y = arena.low[i];
        if (m->kind == LIFT) block_draw(m->x, y + 0.25f, m->z, wide, 0.5f, 0xB070E0);
        else if (m->kind == RISES) for (int k = 0; k < 2; k++) block_draw(m->x, y + 1.2f + 2.4f * k, m->z, wide, 2.4f, 0xE02828);
        else {
            block_draw(m->x, y + 0.3f, m->z, wide * 0.8f, 0.6f, 0xC01818);     /* the end that hits */
            for (int k = 0; k < 2; k++) block_draw(m->x, y + 1.7f + 2.2f * k, m->z, wide, 2.2f, 0x60B828);
        }
    }
    /* What shuts the slide: the star won, it is off */
    if (arena.won_time < 1.0f || !arena.won) {
        float up = arena.won ? arena.won_time : 0.0f;
        dc_draw_ex(arena.block->m, &(DCDrawOpts){ .pos = shz_vec3_init(SLIDE_X, ROOM_Y + 0.15f + up * up * 14.0f, SLIDE_Z),
            .stretch = { .x = PLUG_HALF * 2.0f * (1.0f - up * 0.95f), .y = 0.3f, .z = PLUG_HALF * 2.0f * (1.0f - up * 0.95f) }, .tint = 0xE0C020 });
    }
    if (arena.wall > 0.02f) {
        uint32_t v = (uint32_t)(70.0f * arena.wall);
        dc_draw_ex(arena.block->m, &(DCDrawOpts){ .pos = shz_vec3_init(ARENA_WALL_X, ARENA_LAP_Y + 2.0f, me.pos.z), .add = true,
            .stretch = { .x = 0.05f, .y = 4.0f, .z = 4.0f }, .tint = v << 16 | (v * 2) << 8 | (v * 3) });
    }
    if (arena.star && arena.star->m && arena.won_time < 1.0f) {
        /* Turning over its stand; won, it goes up in a flash */
        float up = arena.won ? arena.won_time : 0.0f;
        shz_vec3_t at = shz_vec3_init(arena_reward[0], ARENA_LAP_Y + 1.1f + 0.12f * sinf(arena.t * 2.5f) + up * 2.0f, arena_reward[1]);
        dc_draw_ex(arena.star->m, &(DCDrawOpts){ .pos = at, .yaw = arena.t * (arena.won ? 12.0f : 2.0f), .scale = 1.0f - up * 0.9f });
        dc_corona(3, at, 0xFFD860, arena.won ? 1.5f + 3.0f * up : 1.2f, 0);
    }
}

static void lava_in(void);
static void room_update(float dt) {
    if (slide.where == BELOW) {
        if (me.pos.y < LANDING_Y + ROOM_Y - 5.0f) put_back();
        return;
    }
    if (arena.in) { arena_update(movers_move(dt), dt); return; }
    if (me.pos.z < ROOM_Z) return;
    if (me.pos.z < ROOM_END ? me.pos.y < LAVA_Y + 0.1f : me.pos.y < ROOM_Y - 5.0f) {
        if (me.pos.z < ROOM_END) lava_in();
        put_back();
    } else if (me.state != AIR) {
        int p = on_pad(me.pos.x, me.pos.z);
        if (p >= 0) me.safe = shz_vec3_init(pads[p][0], ROOM_Y, pads[p][1]);
        else if (me.pos.z < line[0][1] - 0.8f || me.pos.z > SHOOTS_TO + 0.5f ||
                 (me.pos.z > line[COUNT(line) - 1][1] + 0.8f && me.pos.z < SHOOTS_FROM - 0.8f)) me.safe = me.pos;
    }
}

/* The line, only the pieces the light is on or has just left */
static void line_draw(bool on, shz_vec3_t lens, shz_vec3_t dir, float dt) {
    static float lit[160];
    static DMSModel* cube;
    if (me.pos.z < ROOM_Z - 8.0f || me.pos.z > ROOM_END || (!cube && !(cube = dc_model_cube()))) return;
    float rim = cosf(TORCH_SPREAD), full = cosf(TORCH_SPREAD * 0.7f);
    int n = 0;
    for (int s = 0; s + 1 < COUNT(line); s++) {
        float dx = line[s + 1][0] - line[s][0], dz = line[s + 1][1] - line[s][1], len = sqrtf(dx * dx + dz * dz);
        int pieces = (int)(len / LINE_PIECE + 0.5f);
        float yaw = atan2f(dx, dz);
        for (int i = 0; i < pieces && n < COUNT(lit); i++, n++) {
            float k = (i + 0.5f) / pieces, want = 0.0f;
            shz_vec3_t at = shz_vec3_init(line[s][0] + dx * k, ROOM_Y - 0.02f, line[s][1] + dz * k);
            if (on) {
                shz_vec3_t to = shz_vec3_sub(at, lens);
                float far = shz_vec3_magnitude(to);
                if (far > 0.05f && far < TORCH_REACH)
                    want = clampf((shz_vec3_dot(to, dir) / far - rim) / (full - rim), 0.0f, 1.0f)
                         * clampf((TORCH_REACH - far) / 2.0f, 0.0f, 1.0f);
            }
            lit[n] = want > lit[n] ? toward(lit[n], want, dt / 0.15f) : toward(lit[n], want, dt / LINE_LINGER);
            if (lit[n] < 0.02f || on_pad(at.x, at.z) >= 0) continue;
            uint32_t r = (uint32_t)(80 * lit[n]), g = (uint32_t)(255 * lit[n]), b = (uint32_t)(100 * lit[n]);
            dc_draw_ex(cube, &(DCDrawOpts){ .pos = at, .yaw = yaw, .add = true, .tint = r << 16 | g << 8 | b,
                .stretch = { .x = LINE_WIDE, .y = 0.02f, .z = len / pieces } });
        }
    }
}

/* The torch arm swung about its shoulder, on top of the clip */
static void aim_arm(void) {
    if (me.aim_yaw == 0.0f && me.aim_up == 0.0f) return;
    static int shoulder = -1;
    if (shoulder < 0) shoulder = bone("lhumerus");
    DMSSkeleton* sk = me.m->skeleton;
    shz_sincos_t y = shz_sincosf(me.aim_yaw), p = shz_sincosf(me.aim_up);
    float at[3];
    for (int i = 0; i < 3; i++) at[i] = sk->bones[shoulder].worldPose.elem2D[3][i];
    bool arm[128] = { false };
    for (int b = shoulder; b < sk->boneCount && b < 128; b++) {
        int up = sk->bones[b].parent;           /* a parent comes before its children */
        if (b != shoulder && (up < 0 || !arm[up])) continue;
        arm[b] = true;
        for (int c = 0; c < 4; c++) {
            float* v = sk->bones[b].worldPose.elem2D[c];
            float o[3] = { 0 };
            if (c == 3) for (int i = 0; i < 3; i++) o[i] = at[i];
            float vx = v[0] - o[0], vy = v[1] - o[1], vz = v[2] - o[2];
            float ty = vy * p.cos + vz * p.sin, tz = vz * p.cos - vy * p.sin;
            v[0] = vx * y.cos + tz * y.sin + o[0];
            v[1] = ty + o[1];
            v[2] = tz * y.cos - vx * y.sin + o[2];
        }
    }
    dc_model_pose_from_bones(me.m);
}

/* ================================================================
 * The slide
 * ================================================================ */

/* The middle of it this far down; past either end it goes straight on */
static shz_vec3_t slide_at(float s) {
    int i = (int)clampf(s / SLIDE_STEP, 0.0f, COUNT(slide_path) - 2);
    float k = s / SLIDE_STEP - i;
    const float *a = slide_path[i], *b = slide_path[i + 1];
    return shz_vec3_init(a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, a[2] + (b[2] - a[2]) * k);
}
static shz_vec3_t slide_way(float s) {      /* and which way it is going */
    return shz_vec3_normalize(shz_vec3_sub(slide_at(s + SLIDE_STEP), slide_at(s - SLIDE_STEP)));
}

static void slide_in(void) {
    shz_sincos_t s = shz_sincosf(me.yaw);
    slide.where = SLIDING;
    slide.vel = shz_vec3_init(s.sin * me.speed, me.state == AIR ? me.vy : 0.0f, s.cos * me.speed);
    slide.up = shz_vec3_init(0.0f, 1.0f, 0.0f);
    slide.along = slide_path[0][1] - me.pos.y;
    slide.touching = false;
    slide.t = 0.0f;
    if (me.torch) { me.torch = false; dc_model_set_layer(me.m, "lhumerus", -1, 0.25f); }
}

static void slide_out(void) {
    slide.where = BELOW;
    me.yaw = atan2f(slide.vel.x, slide.vel.z);
    me.speed = hypotf(slide.vel.x, slide.vel.z);
    me.vy = slide.vel.y;
    me.draw_y = me.pos.y;
    me.state = AIR;
    me.leap = me.hop = false;
    me.late = me.jump_wait = 0.0f;
    me.safe = shz_vec3_init(LANDING_X, LANDING_Y + ROOM_Y, LANDING_Z + 8.0f);
    camera.fov = 60.0f;
    play(JUMP_TO_FALL, 0.2f);
}

static void slide_update(const DCInput* in, float dt) {
    slide.t += dt;
    if (dc_input_pressed(in, CONT_A)) me.jump_wait = JUMP_BUFFER;
    else me.jump_wait -= dt;
    float lean = clampf(in->stick_x + dc_input_held(in, CONT_DPAD_RIGHT) - dc_input_held(in, CONT_DPAD_LEFT), -1.0f, 1.0f);

    enum { PARTS = 4 };
    float h = dt / PARTS;
    slide.touching = false;
    for (int i = 0; i < PARTS; i++) {
        shz_vec3_t way = slide_way(slide.along), up = slide.up;
        shz_vec3_t right = shz_vec3_cross(way, up);
        shz_vec3_t v = slide.vel;
        v.y -= FALL * h;
        v = shz_vec3_add(v, shz_vec3_scale(right, lean * SLIDE_STEER * h));
        v = shz_vec3_scale(v, 1.0f - SLIDE_DRAG * shz_vec3_magnitude(v) * h);
        me.pos = shz_vec3_add(me.pos, shz_vec3_scale(v, h));

        /* Where that is, along it and out from its middle */
        slide.along += shz_vec3_dot(shz_vec3_sub(me.pos, slide_at(slide.along)), way);
        way = slide_way(slide.along);
        shz_vec3_t mid = slide_at(slide.along), out = shz_vec3_sub(me.pos, mid);
        out = shz_vec3_sub(out, shz_vec3_scale(way, shz_vec3_dot(out, way)));
        float r = shz_vec3_magnitude(out);
        float wide = SLIDE_R * 0.97f + (slide.along < 0.0f ? slide.along * slide.along * 0.12f : 0.0f);
        if (r > 0.3f) {             /* the wall he is over is his floor */
            shz_vec3_t to = shz_vec3_scale(out, -1.0f / r);
            float k = clampf((r > wide - 0.4f ? 14.0f : 5.0f) * h, 0.0f, 1.0f);
            shz_vec3_t turn = shz_vec3_add(shz_vec3_scale(up, 1.0f - k), shz_vec3_scale(to, k));
            if (shz_vec3_magnitude(turn) > 0.1f) slide.up = shz_vec3_normalize(turn);
        }
        if (r >= wide) {
            shz_vec3_t n = shz_vec3_scale(out, 1.0f / r);
            float into = shz_vec3_dot(v, n);
            if (into > 0.0f) v = shz_vec3_sub(v, shz_vec3_scale(n, into));
            me.pos = shz_vec3_sub(me.pos, shz_vec3_scale(n, r - wide));
            slide.touching = true;
            if (me.jump_wait > 0.0f && slide.along > 4.0f) { me.jump_wait = 0.0f; v = shz_vec3_sub(v, shz_vec3_scale(n, SLIDE_HOP)); }
        }
        slide.vel = v;
    }

    /* He faces the way he is going, his feet to the wall */
    shz_vec3_t up = slide.up, on = shz_vec3_add(slide_way(slide.along), shz_vec3_scale(slide.vel, 0.05f));
    on = shz_vec3_sub(on, shz_vec3_scale(up, shz_vec3_dot(on, up)));
    if (shz_vec3_magnitude(on) > 0.05f) {
        on = shz_vec3_normalize(on);
        shz_vec3_t x = shz_vec3_cross(up, on);
        const float r[9] = { x.x, x.y, x.z, up.x, up.y, up.z, on.x, on.y, on.z };
        memcpy(slide.rot, r, sizeof(r));
    }
    me.draw_y = me.pos.y;
    me.speed = shz_vec3_magnitude(slide.vel);
    static float air;               /* a bump is not a fall */
    air = slide.touching ? 0.0f : air + dt;
    if (air > 0.15f) play(FALL_LOOP, 0.2f); else play(CROUCH_IDLE, 0.2f);
    dc_model_animate(me.m, dt);
    aim_arm();
    if (slide.along >= (COUNT(slide_path) - 1) * SLIDE_STEP + 0.5f) slide_out();
}

/* Behind him down the middle, looking on ahead; wider the faster he goes */
static void slide_camera(float dt) {
    static shz_vec3_t from;
    static float yaw, pitch;
    if (slide.t <= dt) { from = camera.pos; yaw = camera.yaw; pitch = camera.pitch; }
    shz_vec3_t mid = slide_at(slide.along - SLIDE_CAM);
    shz_vec3_t eye = shz_vec3_add(mid, shz_vec3_scale(slide.up, 0.5f));
    shz_vec3_t to = shz_vec3_sub(shz_vec3_add(slide_at(slide.along + 4.0f), shz_vec3_scale(slide.up, -0.3f)), eye);
    float flat = hypotf(to.x, to.z);
    float k = clampf(slide.t / 0.7f, 0.0f, 1.0f); k = k * k * (3.0f - 2.0f * k);
    /* Looking near enough straight down there is no telling which way round it is */
    if (flat > 0.15f * shz_vec3_magnitude(to)) yaw = wrap(yaw + wrap(atan2f(to.x, to.z) - yaw) * (1.0f - expf(-9.0f * dt)));
    pitch += (atan2f(-to.y, flat) - pitch) * (1.0f - expf(-9.0f * dt));
    camera.yaw = yaw;
    camera.pitch = clampf(pitch, -1.5f, 1.5f);
    camera.pos = shz_vec3_add(shz_vec3_scale(from, 1.0f - k), shz_vec3_scale(eye, k));
    camera.fov = toward(camera.fov, 60.0f + clampf(me.speed - 8.0f, 0.0f, 12.0f) * 1.7f, 25.0f * dt);
    dc_camera_update(&camera);
}

/* ================================================================
 * The hall: the sun through the window, and two fairies that follow him
 * ================================================================ */

#define FAIRIES_TO    58.0f   /* they stay in the hall */

static struct {
    DCSceneObject* rays;
    DCSceneObject *crystal, *band;
    DCImage*    chrome;         /* what the band shows */
    DCParticles *dust, *trail[2], *embers;
    shz_vec3_t  about;          /* what the fairies go round */
    float       t;
} hall;

/* ---- The pond. Waves spread over a grid of heights, from what drips in it and
 * from him; every corner of its mesh then shows the bit of the picture it would
 * reflect, by how the wave leans there, and more of it the flatter it is looked
 * at (as SH4DER-PVR's ocean does). Laid out in water.py. ---- */
#define POND_SPEED    1.9f    /* metres a second the rings spread */
#define POND_CALM     1.1f    /* how fast they die down */

static struct {
    DMSModel* m;
    bool  wet[POND_D][POND_W];
    float high[POND_D][POND_W], going[POND_D][POND_W];
    uint8_t* at;                /* each corner's place in the grid: j * POND_W + i */
    int   corners;
    float drip, t;
    bool  in;                   /* he is in it */
    DCParticles* splash;
} pond;

static void pond_load(DCScene* scene, DMSModel* level) {
    DCSceneObject* o = dc_scene_find(scene, "Water");
    dc_model_scroll(level, "Pond", 0.02f, 0.035f);
    if (!o || !o->m) return;
    for (uint32_t k = 0; k < o->m->mesh_count; k++) pond.corners += o->m->meshes[k].vertex_count;
    pond.at = malloc(pond.corners);
    if (!pond.at) return;
    int n = 0;
    for (uint32_t k = 0; k < o->m->mesh_count; k++)
        for (uint32_t v = 0; v < o->m->meshes[k].vertex_count; v++) {
            const DMSVertex* p = &o->m->meshes[k].vertices[v];
            int i = (int)(p->u * 32.0f + 0.5f), j = (int)(p->v * 32.0f + 0.5f);
            i = i < 0 ? 0 : i >= POND_W ? POND_W - 1 : i; j = j < 0 ? 0 : j >= POND_D ? POND_D - 1 : j;
            pond.at[n++] = j * POND_W + i;
            pond.wet[j][i] = true;
        }
    pond.splash = dc_particles_create(60, &(DCParticleOpts){
        .spread = shz_vec3_init(0.35f, 0.02f, 0.35f), .speed = shz_vec3_init(0.0f, 2.6f, 0.0f), .speed_spread = shz_vec3_init(1.1f, 1.0f, 1.1f),
        .gravity = 9.0f, .life = 0.6f, .life_spread = 0.2f, .size = 0.13f, .size_spread = 0.06f, .start = 0xC8F0FF, .middle = 0x60A8C8 });
    pond.m = o->m;
}

/* Pushed down here, wide across */
static void pond_push(float x, float z, float wide, float by) {
    float ci = (x - POND_X) / POND_CELL, cj = (z - POND_Z) / POND_CELL, k = POND_CELL / wide;
    for (int j = 0; j < POND_D; j++)
        for (int i = 0; i < POND_W; i++) {
            float d = ((i - ci) * (i - ci) + (j - cj) * (j - cj)) * k * k;
            if (pond.wet[j][i] && d < 1.0f) pond.going[j][i] -= by * (1.0f - d);
        }
}

static bool pond_here(void) {
    int i = (int)((me.pos.x - POND_X) / POND_CELL + 0.5f), j = (int)((me.pos.z - POND_Z) / POND_CELL + 0.5f);
    return i >= 0 && i < POND_W && j >= 0 && j < POND_D && pond.wet[j][i] && me.pos.y < POND_LEVEL - 0.1f;
}

static void pond_draw(float dt) {
    if (!pond.m) return;
    pond.t += dt;
    bool in = pond_here();
    if (in != pond.in) {            /* in with a splash, or out */
        pond_push(me.pos.x, me.pos.z, 1.0f, in ? 1.6f : 0.7f);
        if (pond.splash) {
            dc_particles_move(pond.splash, shz_vec3_init(me.pos.x, POND_LEVEL, me.pos.z));
            dc_particles_burst(pond.splash, in ? 40 : 14);
        }
    } else if (in && me.speed > 0.2f)
        pond_push(me.pos.x, me.pos.z, 0.8f, (1.2f + 1.6f * sinf(pond.t * 11.0f)) * me.speed * dt * 2.0f);
    pond.in = in;
    if ((pond.drip -= dt) < 0.0f) {     /* off the sculpture, mostly */
        pond.drip = 0.5f + 1.3f * (rand() % 100) * 0.01f;
        pond_push((rand() % 100 - 50) * 0.08f, 46.6f + (rand() % 100 - 50) * 0.05f, 0.9f, 0.8f);
    }

    /* The waves: each place is pulled to the middle of its neighbours */
    float pull = POND_SPEED * POND_SPEED / (POND_CELL * POND_CELL) * dt, calm = 1.0f - POND_CALM * dt;
    for (int j = 0; j < POND_D; j++)
        for (int i = 0; i < POND_W; i++) {
            if (!pond.wet[j][i]) continue;
            float h = pond.high[j][i], sum = -4.0f * h;
            sum += i > 0 && pond.wet[j][i - 1] ? pond.high[j][i - 1] : h;
            sum += i < POND_W - 1 && pond.wet[j][i + 1] ? pond.high[j][i + 1] : h;
            sum += j > 0 && pond.wet[j - 1][i] ? pond.high[j - 1][i] : h;
            sum += j < POND_D - 1 && pond.wet[j + 1][i] ? pond.high[j + 1][i] : h;
            pond.going[j][i] = (pond.going[j][i] + sum * pull) * calm - h * 0.6f * dt;
        }

    static struct { float y, u, v; uint32_t argb; } show[POND_D * POND_W];
    for (int j = 0; j < POND_D; j++)
        for (int i = 0; i < POND_W; i++)
            if (pond.wet[j][i]) pond.high[j][i] = clampf(pond.high[j][i] + pond.going[j][i] * dt, -0.15f, 0.15f);
    for (int j = 0; j < POND_D; j++)
        for (int i = 0; i < POND_W; i++) {
            if (!pond.wet[j][i]) continue;
            float h = pond.high[j][i], x = POND_X + i * POND_CELL, z = POND_Z + j * POND_CELL;
            float l = i > 0 && pond.wet[j][i - 1] ? pond.high[j][i - 1] : h, r = i < POND_W - 1 && pond.wet[j][i + 1] ? pond.high[j][i + 1] : h;
            float b = j > 0 && pond.wet[j - 1][i] ? pond.high[j - 1][i] : h, f = j < POND_D - 1 && pond.wet[j + 1][i] ? pond.high[j + 1][i] : h;
            /* Which way is up here, with a little chop of its own */
            float nx = (l - r) * (3.2f / POND_CELL) + 0.050f * shz_sinf(x * 2.3f + z * 1.1f + pond.t * 1.7f);
            float nz = (b - f) * (3.2f / POND_CELL) + 0.050f * shz_sinf(z * 2.9f - x * 0.8f + pond.t * 1.3f);
            shz_vec3_t n = shz_vec3_normalize(shz_vec3_init(nx, 1.0f, nz));
            shz_vec3_t eye = shz_vec3_normalize(shz_vec3_init(camera.pos.x - x, camera.pos.y - POND_LEVEL - h, camera.pos.z - z));
            float facing = shz_vec3_dot(n, eye);
            float up = fmaxf(2.0f * facing * n.y - eye.y, 0.0f), k = 0.48f / (1.0f + up);
            float edge = 1.0f - clampf(facing, 0.0f, 1.0f), show_it = 0.32f + 0.55f * edge * edge * edge + fabsf(h) * 5.0f;
            float lit = clampf(0.80f + 8.0f * h, 0.5f, 1.0f);
            uint32_t c = (uint32_t)(255.0f * lit);
            int at = j * POND_W + i;
            show[at].y = POND_LEVEL + h;
            show[at].u = 0.5f + (2.0f * facing * n.x - eye.x) * k;
            show[at].v = 0.5f + (2.0f * facing * n.z - eye.z) * k;
            show[at].argb = (uint32_t)(255.0f * clampf(show_it, 0.0f, 1.0f)) << 24 | c << 16 | c << 8 | c;
        }
    int n = 0;
    for (uint32_t k = 0; k < pond.m->mesh_count; k++) {
        DMSVertex* p = pond.m->meshes[k].vertices;
        for (uint32_t v = 0; v < pond.m->meshes[k].vertex_count; v++, p++) {
            int at = pond.at[n++];
            p->y = show[at].y; p->u = show[at].u; p->v = show[at].v; p->argb = show[at].argb;
        }
    }
    dc_draw_ex(pond.m, &(DCDrawOpts){ .scale = 1.0f });
    if (pond.splash) dc_particles_draw(pond.splash);
}

static void hall_load(DCScene* scene) {
    hall.rays = dc_scene_find(scene, "Godrays");
    hall.dust = dc_particles_create(110, &(DCParticleOpts){
        .pos = shz_vec3_init(5.0f, 5.5f, 29.0f), .spread = shz_vec3_init(9.0f, 5.0f, 5.0f),
        .speed = shz_vec3_init(-0.12f, -0.10f, 0.0f), .speed_spread = shz_vec3_init(0.15f, 0.12f, 0.15f),
        .life = 6.0f, .life_spread = 1.5f, .size = 0.09f, .size_spread = 0.05f,
        .start = 0x010101, .middle = 0xFFD890, .end = 0x010101, .rate = 16.0f });
    for (int i = 0; i < 2; i++)
        hall.trail[i] = dc_particles_create(40, &(DCParticleOpts){
            .spread = shz_vec3_init(0.05f, 0.05f, 0.05f), .speed_spread = shz_vec3_init(0.25f, 0.2f, 0.25f),
            .gravity = 0.5f, .life = 1.1f, .life_spread = 0.4f, .size = 0.20f, .size_spread = 0.10f, .grow = 0.3f, .spin = 2.5f,
            .start = i ? 0xFFE0A0 : 0xB0F0FF, .middle = i ? 0xFF9A40 : 0x50A8FF, .rate = 24.0f, .texture = ASSETS "level/sparkle.dt" });
    hall.about = shz_vec3_init(0.0f, 2.0f, 8.0f);
    hall.crystal = dc_scene_find(scene, "Crystal");
    hall.band = dc_scene_find(scene, "Sculpture");
    hall.chrome = dc_image_load(ASSETS "level/chrome.dt");
    if (hall.band)
        hall.embers = dc_particles_create(30, &(DCParticleOpts){
            .pos = hall.band->pos, .spread = shz_vec3_init(0.25f, 0.4f, 0.25f),
            .speed = shz_vec3_init(0.0f, 0.55f, 0.0f), .speed_spread = shz_vec3_init(0.35f, 0.25f, 0.35f),
            .life = 1.8f, .life_spread = 0.6f, .size = 0.13f, .size_spread = 0.06f, .grow = 0.3f, .spin = 2.0f,
            .start = 0xFFE0A0, .middle = 0xFF7820, .rate = 12.0f, .texture = ASSETS "level/sparkle.dt" });
}

static void hall_draw(float dt) {
    if (me.pos.z > ROOM_Z || slide.where != ABOVE) return;
    float t = hall.t += dt;
    pond_draw(dt);
    if (hall.rays && hall.rays->m) {        /* a cloud goes by now and then */
        uint32_t k = (uint32_t)(255.0f * (0.86f + 0.09f * sinf(t * 0.7f) + 0.05f * sinf(t * 1.9f)));
        dc_draw_ex(hall.rays->m, &(DCDrawOpts){ .pos = hall.rays->pos, .add = true, .tint = k << 16 | k << 8 | k });
    }
    if (hall.dust) dc_particles_draw(hall.dust);
    for (unsigned i = 0; i < sizeof(LAMPS) / sizeof(*LAMPS); i++) {     /* the lamps flicker, each by itself */
        float f = 0.85f + 0.10f * sinf(t * 9.0f + i * 2.1f) + 0.05f * sinf(t * 23.0f + i * 4.0f);
        dc_corona(20 + i, shz_vec3_init(LAMPS[i][0], LAMPS[i][1], LAMPS[i][2]), 0xB05818, 2.2f * f, 0);
    }
    if (hall.crystal && hall.crystal->m && hall.band) {     /* turns against the band, and breathes */
        float beat = 0.5f + 0.5f * sinf(t * 2.2f);
        shz_vec3_t at = hall.band->pos;
        at.y += 0.07f * sinf(t * 1.3f);
        dc_draw_ex(hall.crystal->m, &(DCDrawOpts){ .pos = at, .yaw = t * 1.4f });
        for (int i = 1; i <= 2; i++) {      /* a soft shell or two of its own light */
            uint32_t k = (uint32_t)((30.0f + 30.0f * beat) / i);
            dc_draw_ex(hall.crystal->m, &(DCDrawOpts){ .pos = at, .yaw = t * 1.4f, .scale = 1.0f + (0.13f + 0.05f * beat) * i, .add = true, .tint = k << 16 | k << 8 | k });
        }
        dc_corona(12, at, 0x90400C, 2.6f + 0.7f * beat, 0);
        dc_corona(13, at, 0x603810, 1.1f + 0.2f * beat, 0);
        if (hall.embers) dc_particles_draw(hall.embers);
    }

    shz_sincos_t s = shz_sincosf(me.yaw);
    shz_vec3_t to = shz_vec3_init(me.pos.x + s.sin * 1.6f, me.pos.y + 1.7f, fminf(me.pos.z + s.cos * 1.6f, FAIRIES_TO));
    hall.about = shz_vec3_add(hall.about, shz_vec3_scale(shz_vec3_sub(to, hall.about), 1.0f - expf(-1.6f * dt)));
    for (int i = 0; i < 2; i++) {
        float a = t * (i ? 1.25f : 1.6f) + i * 2.6f, wide = 1.5f + 0.5f * sinf(t * 0.43f + i);
        shz_vec3_t p = shz_vec3_add(hall.about, shz_vec3_init(sinf(a) * wide, 0.45f * sinf(a * 1.7f + i) + 0.06f * sinf(t * 17.0f), cosf(a * 0.8f) * wide));
        dc_corona(10 + i, p, i ? 0xFFC060 : 0x70D0FF, 0.55f + 0.08f * sinf(t * 23.0f + i), 0);
        if (hall.trail[i]) { dc_particles_move(hall.trail[i], p); dc_particles_draw(hall.trail[i]); }
    }
}

static void update(const DCInput* in, float dt) {
    if (slide.where == ABOVE && slide.tunnel && slide.col && arena.in && arena.won && slide_from(me.pos) < SLIDE_MOUTH && me.pos.y < ROOM_Y + 1.0f) slide_in();
    if (slide.where == SLIDING) { slide_update(in, dt); return; }
    /* ---- Where the stick points, as the camera sees it ---- */
    float sx = in->stick_x, sy = -in->stick_y;
    /* With the torch out the d-pad is its aim, and stays where it is left */
    float pad_x = dc_input_held(in, CONT_DPAD_RIGHT) - dc_input_held(in, CONT_DPAD_LEFT);
    float pad_y = dc_input_held(in, CONT_DPAD_UP) - dc_input_held(in, CONT_DPAD_DOWN);
    if (me.torch) {
        me.aim_yaw = clampf(me.aim_yaw - pad_x * AIM_SPEED * dt, -AIM_SIDE, AIM_SIDE);
        me.aim_up  = clampf(me.aim_up + pad_y * AIM_SPEED * dt, -AIM_UP, AIM_UP);
        pad_x = pad_y = 0.0f;
    } else {
        me.aim_yaw = toward(me.aim_yaw, 0.0f, 4.0f * dt);
        me.aim_up  = toward(me.aim_up, 0.0f, 4.0f * dt);
    }
    bool pad = pad_x != 0.0f || pad_y != 0.0f;
    if (pad) { sx = pad_x; sy = pad_y; }
    float push = clampf(sqrtf(sx * sx + sy * sy), 0.0f, 1.0f);
    bool moving = push > 0.1f;
    bool crouch = in->ltrig > 0.5f;

    // The full run is worked out first, not in a last else: there, GCC 15 to 17 load
    // RUN_SPEED through an overwritten r0 (delay slot bug).
    float want = moving ? RUN_SPEED * push : 0.0f;
    if (moving) {
        if (crouch)                  want = CROUCH_SPEED * push;
        else if (in->rtrig > 0.5f)   want = RUN_SPEED;
        else if (pad || push < 0.7f) want = WALK_SPEED;
    }

    if (dc_input_pressed(in, CONT_A)) me.jump_wait = JUMP_BUFFER;
    else me.jump_wait -= dt;

    /* ---- Turn: eased, never flipped ---- */
    if (moving && me.state != SWING) {
        shz_sincos_t c = shz_sincosf(camera.yaw);
        float off = wrap(atan2f(c.sin * sy - c.cos * sx, c.cos * sy + c.sin * sx) - me.yaw);
        float most = me.state == AIR ? AIR_TURN_MAX : TURN_MAX;
        me.yaw = wrap(me.yaw + clampf(off * TURN_EASE, -most, most) * dt);
        /* Facing well away from where he is going, he turns before he goes */
        if (me.state != AIR) want *= clampf(cosf(off) * 1.3f, 0.0f, 1.0f);
    }
    if (me.state == SWING) want = 0.0f;
    if (planted()) want = me.jump_wait = 0.0f;
    int shoot = on_shoot();
    if (shoot >= 0) {               /* landed: he stays, drawn to its middle */
        want = me.speed = 0.0f;
        me.pos.x = toward(me.pos.x, shoots[shoot][0], 1.5f * dt);
        me.pos.z = toward(me.pos.z, shoots[shoot][1], 1.5f * dt);
    }
    if (me.state == AIR && me.hop) want = HOP_SPEED * push;
    if (me.state != AIR) me.speed = toward(me.speed, want, ACCEL * dt);
    else if (moving && !(me.leap && in->rtrig > 0.5f)) me.speed = toward(me.speed, want, ACCEL * 0.35f * dt);

    /* ---- What he is doing ---- */
    float rate = 1.0f;
    bool ready = me.state == GROUND || me.state == LAND;
    if (ready && me.jump_wait > 0.0f) {
        me.jump_wait = 0.0f;
        me.state = WINDUP;
        me.hop = shoot >= 0;
        me.leap = !me.hop && in->rtrig > 0.5f && me.speed > WALK_SPEED;
        dc_model_blend_anim(me.m, clip[JUMP_START], 0.08f);
        me.m->skeleton->currentTime = JUMP_FROM;
    } else if (ready && dc_input_pressed(in, CONT_B)) {
        me.state = SWING;
        dc_model_blend_anim(me.m, clip[CLUB_SWING], 0.1f);
    }

    switch (me.state) {
    case GROUND:
        rate = play_ground(crouch, 0.18f);
        break;
    case WINDUP:
        if (dc_model_anim_time(me.m) >= JUMP_LEAVES) {
            take_off(!me.hop && in->rtrig > 0.5f && me.speed > WALK_SPEED);
            if (me.hop) me.speed = moving ? HOP_SPEED * push : 0.0f;
        }
        break;
    case AIR:
        me.late -= dt;
        if (me.late > 0.0f && me.jump_wait > 0.0f) {
            me.jump_wait = 0.0f;
            take_off(in->rtrig > 0.5f && me.speed > WALK_SPEED);
            dc_model_blend_anim(me.m, clip[JUMP_START], 0.05f);
            me.m->skeleton->currentTime = JUMP_LEAVES;
        }
        me.vy -= (me.vy > 0.0f && !dc_input_held(in, CONT_A) ? FALL_SHORT : FALL) * dt;
        if (playing(JUMP_START) && ending(dt)) play(JUMP_LOOP, 0.05f);
        else if (me.vy < -1.0f && !playing(JUMP_TO_FALL) && !playing(FALL_LOOP)) play(JUMP_TO_FALL, 0.12f);
        else if (playing(JUMP_TO_FALL) && ending(dt)) play(FALL_LOOP, 0.05f);
        break;
    case LAND:
        /* Still going, he runs it off; else he takes it in his knees */
        if (me.speed > 0.6f || crouch) { me.state = GROUND; rate = play_ground(crouch, 0.15f); }
        else if (!playing(JUMP_LAND)) play(JUMP_LAND, 0.06f);
        else if (ending(dt)) { me.state = GROUND; play_ground(crouch, 0.1f); }
        break;
    case SWING: {
        /* The blow itself is over in two frames: slowed, so it can be seen */
        float t = dc_model_anim_time(me.m);
        if (t > 0.17f && t < 0.32f) rate = 0.6f;
        if (ending(dt)) { me.state = GROUND; play_ground(crouch, 0.1f); }
        break;
    }
    }

    shz_sincos_t s = shz_sincosf(me.yaw);
    go(shz_vec3_init(s.sin * me.speed * dt, 0.0f, s.cos * me.speed * dt), dt);
    if (me.pos.y < -12.0f && slide.where == ABOVE) spawn();
    toys_update(dt);
    crypt_update(dt);
    room_update(dt);

    me.draw_y = me.state == AIR ? me.pos.y : me.draw_y + (me.pos.y - me.draw_y) * clampf(18.0f * dt, 0.0f, 1.0f);
    dc_model_animate(me.m, dt * rate);
    aim_arm();
}

#include "lava.h"

/* ================================================================
 * Camera: behind him, drifting round to follow
 * ================================================================ */

static void follow(const DCInput* in, float dt) {
    static shz_vec3_t look;
    static bool started;
    camera.yaw -= in->stick2_x * 2.6f * dt;
    camera.pitch = clampf(camera.pitch + in->stick2_y * 1.8f * dt, -0.15f, 1.2f);
    if (in->stick2_x == 0.0f)
        camera.yaw += sinf(me.yaw - camera.yaw) * clampf(me.speed / RUN_SPEED, 0.0f, 1.0f) * 1.3f * dt;
    camera.yaw = wrap(camera.yaw);

    shz_vec3_t at = shz_vec3_init(me.pos.x, me.draw_y + 1.15f, me.pos.z);
    float k = started ? 1.0f - expf(-12.0f * dt) : 1.0f;
    started = true;
    look = shz_vec3_add(look, shz_vec3_scale(shz_vec3_sub(at, look), k));

    shz_sincos_t y = shz_sincosf(camera.yaw), p = shz_sincosf(camera.pitch);
    shz_vec3_t back = shz_vec3_init(-y.sin * p.cos, p.sin, -y.cos * p.cos);
    ColRayHit hit = col_raycast(col, look, back, cam_dist + 0.2f);
    float d = hit.hit ? clampf(hit.t - 0.2f, 0.6f, cam_dist) : cam_dist;
    camera.pos = shz_vec3_add(look, shz_vec3_scale(back, d));
    dc_camera_update(&camera);
}

/* ================================================================
 * What he holds
 * ================================================================ */

static shz_vec3_t turned(const float* v) {
    if (slide.where == SLIDING) {
        const float* r = slide.rot;
        return shz_vec3_init(r[0] * v[0] + r[3] * v[1] + r[6] * v[2], r[1] * v[0] + r[4] * v[1] + r[7] * v[2], r[2] * v[0] + r[5] * v[1] + r[8] * v[2]);
    }
    shz_sincos_t s = shz_sincosf(me.yaw);
    return shz_vec3_init(s.cos * v[0] + s.sin * v[2], v[1], -s.sin * v[0] + s.cos * v[2]);
}

/* Where a hand's bone is in the world, and its axes; +y runs along the grip */
static shz_vec3_t held(int b, float rot[9]) {
    const shz_mat4x4_t* w = &me.m->skeleton->bones[b].worldPose;
    for (int c = 0; c < 3; c++) {
        shz_vec3_t a = turned(w->elem2D[c]);
        rot[c * 3] = a.x; rot[c * 3 + 1] = a.y; rot[c * 3 + 2] = a.z;
    }
    return shz_vec3_add(turned(w->elem2D[3]), shz_vec3_init(me.pos.x, me.draw_y, me.pos.z));
}

/* ================================================================
 * The door and its switch
 * ================================================================ */

/* Is the torch on the switch, and nothing in the way? */
static bool switch_in_beam(shz_vec3_t lens, shz_vec3_t dir) {
    shz_vec3_t to = shz_vec3_sub(door.plate->pos, lens);
    float far = shz_vec3_magnitude(to);
    if (far < 0.05f || far > TORCH_REACH) return false;
    to = shz_vec3_scale(to, 1.0f / far);
    if (shz_vec3_dot(to, dir) < cosf(TORCH_SPREAD)) return false;
    ColRayHit hit = col_raycast(col, lens, to, far);
    return !hit.hit || hit.t > far - 0.3f;
}

static void door_reset(DMSModel* level) {
    door_lift(level, "Collision door", door.leaf, &door.lift, 0.0f);
    door_lift(level, "Collision door2", door2.leaf, &door2.lift, 0.0f);
    door_lift(level, "Collision door3", door3.leaf, &door3.lift, 0.0f);
    door2.open = door3.open = false;
    arena.reached = 0;
    arena.won = false;
    arena.won_time = 0.0f;
    door.lit = door.flash = 0.0f;
    door.shown = door.hit = false;
}

static void door_update(DMSModel* level, bool in_beam, float dt) {
    if (me.state != AIR && me.pos.z > line[COUNT(line) - 1][1] + 0.5f) door2.open = true;
    if (door2.open) door_lift(level, "Collision door2", door2.leaf, &door2.lift, toward(door2.lift, 1.0f, dt / DOOR_TIME));
    door3.open = !arena.in && (door3.open || (me.state != AIR && me.pos.z > SHOOTS_TO + 0.5f));
    door_lift(level, "Collision door3", door3.leaf, &door3.lift, toward(door3.lift, door3.open ? 1.0f : 0.0f, dt / (door3.open ? DOOR_TIME : 0.6f)));
    if (!door.plate) return;
    if (!door.shown) {
        door.lit = clampf(door.lit + (in_beam ? dt / SWITCH_TIME : -dt / SWITCH_FADE), 0.0f, 1.0f);
        if (door.lit >= 1.0f) { door.shown = true; door.flash = 1.0f; }
    }
    door.flash = toward(door.flash, 0.0f, dt / 0.6f);
    if (door.shown && !door.hit && me.state == SWING && playing(CLUB_SWING) && dc_model_anim_time(me.m) > 0.22f) {
        float x = door.plate->pos.x - me.pos.x, z = door.plate->pos.z - me.pos.z, far = sqrtf(x * x + z * z);
        shz_sincos_t s = shz_sincosf(me.yaw);
        if (far < SWITCH_REACH && fabsf(door.plate->pos.y - me.pos.y - 1.2f) < 1.0f && x * s.sin + z * s.cos > 0.5f * far) {
            door.hit = true;
            door.flash = 1.0f;
        }
    }
    if (door.hit && door.lift < 1.0f) door_lift(level, "Collision door", door.leaf, &door.lift, toward(door.lift, 1.0f, dt / DOOR_TIME));
}

/* First a glow in the wall, then the switch's own shape in light, then the switch */
static void switch_draw(void) {
    if (!door.plate || !door.plate->m) return;
    shz_vec3_t at = door.plate->pos, front = at;
    front.z -= 0.3f;
    if (door.shown) {
        if (door.hit) at.z += 0.12f;            /* knocked in */
        dc_draw_ex(door.plate->m, &(DCDrawOpts){ .pos = at, .tint = door.hit ? 0x60FF70 : 0 });
    } else if (door.lit > 0.4f) {
        uint32_t v = (uint32_t)((door.lit - 0.4f) / 0.6f * 254.0f) + 1;
        dc_draw_ex(door.plate->m, &(DCDrawOpts){ .pos = at, .add = true, .tint = v << 16 | v << 8 | v });
    }
    float glow = door.shown ? door.flash : door.lit;
    if (glow > 0.02f) {
        uint32_t r = (uint32_t)(255 * glow), g = (uint32_t)(205 * glow), b = (uint32_t)(110 * glow);
        dc_corona(2, front, r << 16 | g << 8 | b, 0.3f + 1.3f * glow + door.flash, 0);
    }
}

/* ================================================================
 * The torch's cone in the air: a round shell of light added to what is behind
 * it, thick where a side faces the camera and nothing at its edges, so they are
 * soft. Two of them, a paler one inside. The engine's shaft is a few glows in a
 * row: it fills this in from behind him, but from the side it is only dots.
 * ================================================================ */
#define CONE_SIDES    14
#define CONE_RINGS    6
static struct { shz_vec3_t from, dir; float length, bright; } cone;

static void cone_draw(void* user) {
    (void)user;
    pvr_dr_state_t* dr = dc_dr_state();
    (void)dr;
    static alignas(32) pvr_poly_hdr_t hdr;
    static bool made;
    if (!made) {
        pvr_poly_cxt_t cxt;
        pvr_poly_cxt_col(&cxt, PVR_LIST_TR_POLY);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.blend.src = PVR_BLEND_SRCALPHA;
        cxt.blend.dst = PVR_BLEND_ONE;
        cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
        pvr_poly_compile(&hdr, &cxt);
        made = true;
    }
    dc_send_hdr(dr, &hdr);
    shz_xmtrx_load_4x4((shz_mat4x4_t*)dc_camera_get_pv(&camera));
    shz_xmtrx_translate(-camera.pos.x, -camera.pos.y, camera.pos.z);
    shz_vec3_t u = shz_vec3_normalize(shz_vec3_cross(cone.dir, fabsf(cone.dir.y) < 0.9f ? shz_vec3_init(0, 1, 0) : shz_vec3_init(1, 0, 0)));
    shz_vec3_t w = shz_vec3_cross(cone.dir, u);
    static struct { float x, y, z; uint32_t argb; } at[CONE_SIDES + 1][CONE_RINGS + 1];
    for (int in = 0; in < 2; in++) {
        float slope = tanf(TORCH_SPREAD) * (in ? 0.45f : 0.95f), thin = 1.0f / sqrtf(1.0f + slope * slope);
        for (int i = 0; i <= CONE_SIDES; i++) {
            shz_sincos_t a = shz_sincosf(2.0f * SHZ_F_PI * (i % CONE_SIDES) / CONE_SIDES);
            shz_vec3_t out = shz_vec3_add(shz_vec3_scale(u, a.cos), shz_vec3_scale(w, a.sin));
            shz_vec3_t n = shz_vec3_scale(shz_vec3_sub(out, shz_vec3_scale(cone.dir, slope)), thin);
            for (int k = 0; k <= CONE_RINGS; k++) {
                float f = (float)k / CONE_RINGS, along = cone.length * f * f;      /* closer together by the lens */
                shz_vec3_t p = shz_vec3_add(cone.from, shz_vec3_add(shz_vec3_scale(cone.dir, along), shz_vec3_scale(out, 0.05f + along * slope)));
                float face = shz_vec3_dot(n, shz_vec3_normalize(shz_vec3_sub(camera.pos, p)));
                float fade = 1.0f - along / TORCH_REACH;
                float bright = cone.bright * (in ? 0.30f : 0.34f) * face * face * fade * fade;
                shz_vec4_t t = shz_vec4_swizzle(shz_xmtrx_transform_vec4(shz_vec4_init(p.x, p.y, -p.z, 1.0f)), 1, 2, 3, 0);
                float z = t.w < 0.1f ? 0.0f : 1.0f / t.w;       /* 0: behind the camera */
                at[i][k].x = t.x * z; at[i][k].y = t.y * z; at[i][k].z = z;
                at[i][k].argb = (uint32_t)(255.0f * clampf(bright, 0.0f, 1.0f)) << 24 | (in ? 0xA0FFA8 : TORCH_COLOUR);
            }
        }
        for (int i = 0; i < CONE_SIDES; i++)
            for (int k = 0; k < CONE_RINGS; k++) {
                if (at[i][k].z == 0.0f || at[i + 1][k].z == 0.0f || at[i][k + 1].z == 0.0f || at[i + 1][k + 1].z == 0.0f) continue;
                for (int c = 0; c < 4; c++) {
                    int ci = i + (c & 1), ck = k + (c >> 1);
                    pvr_vertex_t* o = (pvr_vertex_t*)pvr_dr_target(*dr);
                    o->flags = c == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
                    o->x = at[ci][ck].x; o->y = at[ci][ck].y; o->z = at[ci][ck].z;
                    o->u = o->v = 0.0f;
                    o->argb = at[ci][ck].argb; o->oargb = 0;
                    pvr_dr_commit(o);
                }
            }
    }
}

/* ========== MAIN ========== */

int main(int argc, char* argv[]) {
    dc_init((DCInitParams){ .vram_size = 1024 * 1024 });
    dc_draw2d_init();

    DCScene* scene = dc_scene_play(ASSETS, "scenes/main.json");
    if (!scene) return 1;
    dc_scene_apply(scene);
    dc_scene_camera(scene, &camera);
    DCSceneObject* level  = dc_scene_find(scene, "Level");
    DCSceneObject* sculpture = dc_scene_find(scene, "Sculpture");
    DCSceneObject* lester = dc_scene_find(scene, "Lester");
    DCSceneObject* club   = dc_scene_find(scene, "Club");
    DCSceneObject* torch  = dc_scene_find(scene, "Torch");
    if (!level || !level->m || !lester || !lester->m || !lester->m->skeleton) {
        printf("LESTER: the scene needs a Level and a Lester\n");
        return 1;
    }
    me.m = lester->m;
    door.leaf = dc_scene_find(scene, "Door");
    door.plate = dc_scene_find(scene, "Switch");
    door2.leaf = dc_scene_find(scene, "Door2");
    door3.leaf = dc_scene_find(scene, "Door3");
    arena.obj   = dc_scene_find(scene, "Arena");
    arena.block = dc_scene_find(scene, "Block");
    arena.star  = dc_scene_find(scene, "Star");
    DCSceneObject* plants = dc_scene_find(scene, "Plants");
    DCSceneObject* bamboo = dc_scene_find(scene, "Bamboo");
    for (int i = 0; i < CLIPS; i++)
        if ((clip[i] = dc_model_anim_index(me.m, clip_names[i])) < 0) {
            printf("LESTER: no clip called %s\n", clip_names[i]);
            return 1;
        }
    col = arena.before = col_build(level->m, level->pos, 1.0f);
    if (arena.obj && arena.obj->m) arena.col = col_build(arena.obj->m, arena.obj->pos, 1.0f);
    slide.tunnel  = dc_scene_find(scene, "Tunnel");
    slide.landing = dc_scene_find(scene, "Landing");
    if (slide.landing && slide.landing->m) {
        slide.landing->pos = shz_vec3_init(LANDING_X, LANDING_Y, LANDING_Z);
        slide.col = col_build(slide.landing->m, slide.landing->pos, 1.0f);
    }
    slide.shine = dc_image_load(ASSETS "level/shine.dt");
    dc_beam_onto(col);
    hall_load(scene);
    pond_load(scene, level->m);
    toys_load(scene);
    crypt_load(scene);
    lava_load(scene);
    int right = bone("rhang_tag_bone"), left = bone("lhang_tag_bone");
    spawn();
    float glow = 0.0f;          /* the torch coming on, 0 to 1 */

    bool outline = true;
    dc_model_set_outline(me.m, INK_WIDTH, 0xFF000000);

    for (;;) {
        dc_frame_begin();
        float dt = clampf(dc_delta_time(), 0.001f, 0.05f);
        const DCInput* in = dc_input_get(0);
        static const DCInput none;
        if (!in) in = &none;
        if (in->buttons & CONT_START) break;
        if (dc_input_pressed(in, CONT_Y)) {
            if (in->ltrig > 0.5f) {
                outline = !outline;
                dc_model_set_outline(me.m, outline ? INK_WIDTH : 0.0f, 0xFF000000);
            } else { spawn(); door_reset(level->m); }
        }
        if (dc_input_pressed(in, CONT_X) && in->ltrig > 0.5f) {     /* for trying things out: on to the next room */
            static const float starts[] = { 58.0f, 72.0f, 128.0f, 167.0f };
            float z = 0.0f;
            bool slide_next = arena.in && slide.where == ABOVE, past = slide_next && arena.won;
            float below = slide.where == BELOW ? toy_z() : past ? 0.0f : 1000.0f, toy = 0.0f;
            static const float toy_starts[] = { 48.0f, 66.0f, 86.0f, 113.0f, 128.6f };
            for (int i = 0; i < COUNT(toy_starts) && toy == 0.0f; i++) if (below < toy_starts[i] - 0.5f) toy = toy_starts[i];
            for (int i = 0; i < COUNT(starts) && z == 0.0f; i++) if (me.pos.z < starts[i] - 0.5f) z = starts[i];
            spawn();
            if (z > 0.0f) { me.pos = me.safe = shz_vec3_init(0.0f, ROOM_Y, z); me.draw_y = ROOM_Y; }
            if (toy > 0.0f) {       /* down the slide already: on through the toy box */
                slide.where = BELOW;
                slide.along = (COUNT(slide_path) - 1) * SLIDE_STEP;
                arena.in = arena.won = true;
                me.pos = me.safe = toy_at(toy == 66.0f ? -2.5f : 0.0f, 0.0f, toy);
                me.draw_y = me.pos.y;
            } else if (slide.where == ABOVE && below < 1000.0f) {
            } else if (slide_next) {       /* the star taken, and him in front of the slide */
                me.pos = shz_vec3_init(SLIDE_X + 5.6f, ROOM_Y, SLIDE_Z);
                me.yaw = camera.yaw = -SHZ_F_PI * 0.5f;
                me.draw_y = ROOM_Y;
                arena.won = true;
            }
        } else if (dc_input_pressed(in, CONT_X) && (me.torch || me.pos.z < ROOM_Z || me.state != AIR)) {
            me.torch = !me.torch;
            dc_model_set_layer(me.m, "lhumerus", me.torch ? clip[TORCH_HOLD] : -1, 0.25f);
        }
        glow = toward(glow, me.torch ? 1.0f : 0.0f, dt / 0.3f);

        arena_switch(level);
        static bool sky;            /* any hairline between two walls shows this */
        if (sky != arena.in) dc_set_clear_color_over((sky = arena.in) ? 0xFFA4DCE8 : 0xFF000000u | scene->background, 0.2f);
        update(in, dt);
        /* What is rooms away is not drawn */
        if (plants) plants->hidden = me.pos.z > ROOM_Z;
        if (sculpture) sculpture->hidden = me.pos.z > ROOM_Z;
        if (bamboo) bamboo->hidden = me.pos.z < 105.0f || level->hidden;
        if (slide.where == SLIDING) slide_camera(dt); else follow(in, dt);
        lester->pos = shz_vec3_init(me.pos.x, me.draw_y, me.pos.z);
        lester->rot.y = SHZ_RAD_TO_DEG(me.yaw);
        if (sculpture) sculpture->rot.y = fmodf(sculpture->rot.y + SCULPTURE_SPIN * dt, 360.0f);

        dc_set_camera(&camera);
        float rot[9];
        bool in_beam = false;
        shz_vec3_t beam_from = me.pos, beam_dir = shz_vec3_init(0.0f, 1.0f, 0.0f);
        if (torch && torch->m && glow > 0.0f) {
            shz_vec3_t at = held(left, rot);
            dc_draw_ex(torch->m, &(DCDrawOpts){ .pos = at, .rot = rot });
            shz_vec3_t dir = shz_vec3_init(rot[3], rot[4], rot[5]);
            shz_vec3_t lens = shz_vec3_add(at, shz_vec3_scale(dir, 0.12f));
            dir = shz_vec3_normalize(shz_vec3_init(dir.x, dir.y - TORCH_DIP, dir.z));
            beam_from = lens; beam_dir = dir;
            in_beam = me.torch && door.plate && switch_in_beam(lens, dir);
            dc_beam_light(lens, dir, TORCH_SPREAD, TORCH_REACH, TORCH_COLOUR, glow);
            dc_beam_light(lens, dir, TORCH_SPREAD, TORCH_REACH, 0x00FF10, glow);      /* again: green even on what is blue */
            ColRayHit hit = col_raycast(col, lens, dir, TORCH_REACH);
            dc_beam_shaft(lens, dir, 0.05f, TORCH_SPREAD * 0.75f, 0.1f, hit.hit ? hit.t : TORCH_REACH, TORCH_COLOUR, TORCH_CONE * glow);
            /* On past where it lands, for the wall to cut: it is seldom square to it */
            cone.from = lens; cone.dir = dir; cone.bright = glow;
            cone.length = fminf(hit.hit ? hit.t * 1.5f + 0.3f : TORCH_REACH, TORCH_REACH);
            dc_draw_call(PVR_LIST_TR_POLY, cone_draw, NULL);
            if (hit.hit) {              /* and a glow where it lands */
                uint32_t g = (uint32_t)(150.0f * glow * clampf(1.2f - hit.t / TORCH_REACH, 0.0f, 1.0f));
                dc_corona(5, shz_vec3_add(lens, shz_vec3_scale(dir, hit.t - 0.15f)), g / 6 << 16 | g << 8 | g / 5, 0.5f + hit.t * TORCH_SPREAD * 1.6f, 0);
            }
            if (me.torch) dc_corona(1, lens, 0x90FF98, 0.35f, 0);
        }
        if (club && club->m) {
            shz_vec3_t at = held(right, rot);
            dc_draw_ex(club->m, &(DCDrawOpts){ .pos = at, .rot = rot });
        }
        door_update(level->m, in_beam, dt);
        switch_draw();
        arena_draw();
        line_draw(me.torch, beam_from, beam_dir, dt);
        lester->hidden = slide.where == SLIDING;
        if (slide.where == SLIDING) dc_draw_ex(me.m, &(DCDrawOpts){ .pos = me.pos, .rot = slide.rot });
        if (slide.tunnel && slide.tunnel->m && !slide.tunnel->hidden) {
            const DCImage* before = dc_get_environment();
            dc_set_environment(slide.shine);
            dc_draw_ex(slide.tunnel->m, &(DCDrawOpts){ .pos = slide.tunnel->pos });
            dc_set_environment(before);
        }
        const DCImage* before = dc_get_environment();
        if (hall.chrome) dc_set_environment(hall.chrome);
        toys_draw();
        tomb.lens = beam_from; tomb.dir = shz_vec3_normalize(shz_vec3_init(beam_dir.x, beam_dir.y + TORCH_DIP, beam_dir.z)); tomb.glow = glow;
        crypt_draw();
        dc_scene_draw(scene);
        dc_set_environment(before);
        hall_draw(dt);
        lava_draw(dt);

        crypt_dark();
        dc_frame_end();
    }

    dc_beam_onto(NULL);
    toys_free();
    crypt_free();
    lava_free();
    if (pond.splash) dc_particles_free(pond.splash);
    free(pond.at);
    if (hall.embers) dc_particles_free(hall.embers);
    if (hall.chrome) dc_image_free(hall.chrome);
    if (hall.dust) dc_particles_free(hall.dust);
    for (int i = 0; i < 2; i++) if (hall.trail[i]) dc_particles_free(hall.trail[i]);
    col_free(arena.before);
    if (arena.col) col_free(arena.col);
    if (slide.col) col_free(slide.col);
    dc_image_free(slide.shine);
    dc_scene_free(scene);
    dc_shutdown();
    return 0;
}
