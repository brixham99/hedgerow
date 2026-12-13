# Hedgerow

![A hedgehog with banded cream and brown spines snuffles across a moonlit lawn, the warm windows of a brick house glowing behind it](screenshots/hero.png)

| Across the lawn | Hedgehog highway |
|:---:|:---:|
| ![Stepping stones and solar stakes lead across a dark lawn toward a lit house, with the hedgehog on the grass](screenshots/vista.png) | ![The hedgehog curled in front of a gap at the foot of a fence, under a small green highway plaque](screenshots/highway.png) |

| The pond garden | Curl up! |
|:---:|:---:|
| ![A gravel path rings a dark pond; a lantern is reflected in the water, with a hedgehog on the lawn](screenshots/pond.png) | ![A fox sniffs a hedgehog that has curled into a spiny ball on the lawn](screenshots/fox.png) |

A lone hedgehog's night across four English back gardens. Part of **Modern Game Studio**: small,
bare-metal-style 3D games for the Raspberry Pi 5. Written in C with no SDL and no engine: EGL +
OpenGL ES 3.1 on the Pi's V3D, through GBM onto DRM/KMS, rendered at 960x540 and upscaled to the display by the
hardware, with input read raw from evdev and all sound synthesised at run time.

Unlike the other Modern Game Studio games, Hedgerow is allowed a footprint: it ships baked texture
and font assets (about 21 MB) and a richer renderer (normal-mapped materials, a cached moonlight shadow map,
instanced grass and 2,600 individual spines, bloom). Every mesh, including the articulated hedgehog and fox, is still
built in code at start-up or each frame.

## About
Snuffle out 24 morsels of supper (beetles, worms, slugs, snails, windfall apples) across the Cottage Lawn,
Veg Patch, Pond Garden and Wild Orchard, find the hedgehog highways between the gardens (a hole in the fence, a
privet tunnel, a laurel gap, a hawthorn gap), and reach the nest by the log pile before dawn. A fox patrols; curl up
when it comes close and it yelps and backs off, but get caught in the open and you are bowled over and lose a morsel.
A floodlight on the patio and a sprinkler on the veg patch are the other hazards. With no controller connected it
plays itself (demo autopilot).

## Controls
| | |
|---|---|
| Left stick | walk (relative to the camera) |
| Right stick | orbit the camera |
| A | eat; gather nest bedding at the end |
| X / Y | sniff (hidden food shows as golden wisps) |
| B or LT | curl into a ball |
| RB or RT | scurry (uses stamina) |
| Start | mute / unmute (`MGS_VOLUME=0..4`, `MGS_MUTE=1`) |
| Back / Guide | quit |

## Build (on the Pi 5, Raspberry Pi OS Lite)
    sudo apt install build-essential python3 libgbm-dev libegl-dev libgles-dev libdrm-dev zlib1g-dev
    make            # -> bin/hedgerow (finds ../assets/ next to the binary, whatever the working directory)
    make size       # binary, asset and source footprint

The baked `assets/hedgerow.pak` (21 tileable PBR-style texture layers at 512x512, zlib) and `assets/font.bin`
(a 1024x1024 glyph atlas) are committed. `make assets` regenerates them with `tools/genassets.py` (numpy + Pillow) and
`tools/genfont.py` (needs the Crimson Text TTFs, SIL Open Font License; set `CRIMSON_DIR` to their folder).

## Run
    tools/play.sh hedgerow     # takes the screen on tty7, returns to tty1 on quit
    bin/hedgerow --headless --seconds 3 --shot shots/hedgerow.ppm --shot-frame 120   # off-screen test, needs no display

A game must own the screen (be DRM master), so it can't draw from an SSH pty while another program holds the display.
`play.sh` switches to tty7 for it; Zen Station on tty1 keeps running and comes back when the game quits.
Frame pacing is a locked 30 fps (`HR_FPS=0` to run uncapped, `HR_FPS=60` for 60). Other knobs: `MGS_RES=WxH`
(default 960x540), `MGS_SHADOW` and `MGS_DYNSHADOW` (shadow map sizes), `HR_NOHUD=1`, `HR_SCENE=1..9` (fixed
screenshot scenes).

## Layout
    engine/    gl.[ch] EGL/GLES/GBM/DRM + atomic page flips + plane-scaler upscale; input.[ch] evdev; audio.[ch] synth voices
               over PipeWire (libpulse-simple, dlopen) or ALSA; the rest is shared Modern Game Studio engine code
    src/       hedgerow.c main loop; hr_world*.c gardens, houses, hedges, props; hr_creatures.c hedgehog, fox, supper;
               hr_game.c rules, fox AI, camera; hr_render.c / hr_frame.c GPU passes; hr_sound.c soundscape
    shaders/   GLSL ES 3.10, embedded into src/hr_shaders.h by tools/embed.py
    tools/     genassets.py, genfont.py, embed.py, play.sh, run-on-vt.sh
    assets/    hedgerow.pak, font.bin (prebaked)

On the Pi 5 it holds a locked 30 fps (about 38 fps uncapped) with zero GL errors; the stripped binary is about 280 KB.
