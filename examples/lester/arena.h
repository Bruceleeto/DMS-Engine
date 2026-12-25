/* Made by entrance.py: the last room. Do not edit */
#define ARENA_LAP_Y 13.50f
#define ARENA_WALL_X 1.60f
#define ARENA_WALL_END 184.0f
#define ARENA_CORNER_HALF 1.80f
static const float arena_start[2] = { 4.60f, 171.20f }, arena_reward[2] = { -1.70f, 171.20f };
static const float arena_corners[4][2] = { { 22.00f, 171.00f }, { 22.00f, 215.00f }, { -22.00f, 215.00f }, { -22.00f, 171.00f } };
/* x, height of the top it goes with, z, half its width, what it does, where in its round it starts */
static const Mover movers[] = {
    { 13.10f, 13.50f, 171.00f, 0.55f, RISES, 0.00f },
    { 22.00f, 13.85f, 182.30f, 1.00f, FALLS, 0.37f },
    { 22.00f, 13.50f, 184.98f, 0.55f, RISES, 0.74f },
    { 22.00f, 13.50f, 193.00f, 1.20f, LIFT, 0.11f },
    { 22.00f, 13.85f, 203.70f, 1.00f, FALLS, 0.48f },
    { 16.05f, 13.50f, 215.00f, 1.00f, FALLS, 0.85f },
    { 5.35f, 13.50f, 215.00f, 1.20f, LIFT, 0.22f },
    { -2.67f, 13.50f, 215.00f, 0.55f, RISES, 0.59f },
    { -10.70f, 13.85f, 215.00f, 1.00f, FALLS, 0.96f },
    { -22.00f, 13.85f, 203.70f, 1.00f, FALLS, 0.33f },
    { -22.00f, 13.30f, 198.35f, 1.00f, FALLS, 0.70f },
    { -22.00f, 13.50f, 187.65f, 1.20f, LIFT, 0.07f },
    { -22.00f, 13.50f, 179.62f, 0.55f, RISES, 0.44f },
    { -16.53f, 13.50f, 171.00f, 1.00f, FALLS, 0.81f },
    { -11.65f, 13.50f, 171.00f, 1.20f, LIFT, 0.18f },
    { -6.78f, 13.30f, 171.00f, 1.00f, FALLS, 0.55f },
};
