# lester

Lester running about a test floor: walk, run, crouch, jump, swing a mace,
hold a torch. Moves blend into each other (`dc_model_blend_anim`), and the
torch arm plays over whatever the rest of him is doing (`dc_model_set_layer`).

| | Pad | Keyboard |
|---|---|---|
| Move | stick (tilt: walk to run), d-pad with the torch away | arrows, WASD with the torch away |
| Aim the torch | d-pad with it out | WASD |
| Run | right trigger | Shift |
| Crouch | left trigger | Q |
| Jump (hold: higher; while running: longer) | A | Space, right click |
| Swing | B | Ctrl, left click |
| Torch | X | F |
| Back to the start | Y | R |
| Next room (for trying things out) | crouch + X | Q + F |
| Outline on or off | crouch + Y | Q + R |
| Camera | second stick, or it follows | IJKL |

The hall's sunbeams, the patch they throw on the floor and the fairies' sparkle
are made by `light.py`, after the Cave demo's; `main.c` adds them over the hall.

The rug, tiles, stained glass and banners are drawn by `hallart.py`; run it before
`light.py`, which throws the glass's colours on the floor. `entrance.py` hangs the
lamps and lists them in `hall.h`, for `main.c` to give each a glow.

The pond under the sculpture is `water.py`'s grid. `main.c` runs waves over it
(drips, and him: jump in), and its corners show what they would reflect.

The door at the top of the stairs is shut. Its switch is on the wall beside it,
unseen until the torch has been on it for a few seconds; then hit it.
Back to the start shuts and hides it all again.

Past the door is a drop with a line across it, seen only while the torch is on
it. With the torch out he can turn but not walk: look, remember, put it away and
go. The red pads are safe, and a fall puts him back on the last one.

Under the line is lava (`lava.h`). `lava.py` draws its crust, and the light of its cracks
blurred, which is added on top: that is the bloom, with no bloom pass. The light on the
walls is baked from `entrance.py`'s `LavaLight`.

After that, bamboo over a dark drop: jump from one to the next. He stays put
on each; how far the stick is pushed is how far he hops.

The last room is a lap of the walls, up the ramp and round on towers of blocks:
columns come down, pillars come up, lifts go both ways. The star is next to the
start, behind a wall that cannot be seen. Red corners are where a fall goes back to.

The star takes the lid off the slide in the grass: a long pipe with no grip at
all. Left and right lean him round it, jump hops him off the wall. It is one
mirror material showing `assets/level/shine.png`; the ripples are in its normals.
`tunnel.py` makes it and `tunnel.h` (run it before `entrance.py`).

Where it lands is the way into the toy box (`toybox.h`), which runs on picophysics.
Hit the domino and it falls over the drop; hit the ball on its chain and it knocks
the bricks out of the doorway, then comes back; the planks lean under him, so stay
near the middle. Then the star. Next room (crouch + X) by the slide skips the slide.

Past the toy box's star is the crypt (`crypt.h`): seven angels that come for him
whenever the camera is not on them, and are stone when it is. One is real. The torch
turns the stone it falls on clear, and the real one has bones and a heart inside:
hit that one with the club. A wrong guess puts the lights out and they are nearer,
and faster. If one gets him it starts over with another one real.

## Changing the level

The models in `assets/level` are made by the scripts in `gen/`, from the pictures in
`gen/textures`. Only needed to change something; run from here, in this order:

    python3 gen/tunnel.py; python3 gen/hallart.py; python3 gen/light.py
    python3 gen/water.py; python3 gen/lava.py
    blender -b --factory-startup -P gen/entrance.py

## Credits

- Lester: S. Robinson (Boddo), from his Lester Leetos skin pack for Jedi Academy
- Animations: Quaternius, Universal Animation Library 1 and 2 (CC0)
- Mace: made for this
- Torch: made for this, after the look of [Torch Light](https://sketchfab.com/3d-models/torch-light-52c6bf5420cd4e30bfd593b2b48a3e88)
  by [Gameshift](https://sketchfab.com/aadityaadexter) (CC BY 4.0)
- Angel: [Weeping angel](https://sketchfab.com/3d-models/weeping-angel-849fc3e4f2ab4ee281f11e0b1a0e898f)
  by [Cori.Mostyn](https://sketchfab.com/Cori.Mostyn) (CC BY-NC 4.0: not for anything sold), cut down and its light baked in
- Level textures: S. Robinson (Boddo), from the Jedi Academy map Grand Jedi Skills: Flaw Stories v2, shrunk
- Water: the idea of bending a reflected sky by the waves, more of it at low angles, is from the ocean demo in SH4DER-PVR by Jilted Valkyrie
