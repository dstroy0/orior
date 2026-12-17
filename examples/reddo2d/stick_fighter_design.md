# Stick Fighter, Game Design Document (Orior Engine)

## 1. Game Overview

### 1.1 Concept

Stick Fighter is a fast, deterministic, frame-accurate 2D fight game on Orior's native 2D sprite and software
rasterizer stack. It has minimalist stick-figure fighters, exaggerated limb kinematics, and crunchy impact physics. It
gives the snappy feel of classic early-2000s Flash stick-fighter animations. It has no runtime garbage collection and
no non-deterministic floating-point drift.

### 1.2 Target Platforms

- Desktop (Native): Windows (`Win32`), Linux (`X11` direct protocol), and macOS (`AppKit`) through `tabvla`.
- Architectures: `x86-64` and `AArch64`.
- Headless / Replay Verification: `impero` (`imp`) runs the game from the command line. It steps the game frame by
  frame, deterministic, for AI practice and regression tests.

### 1.3 Target Audience

Players who like classic Flash-era stick-figure choreography, native input with zero latency, crisp frame-data
mechanics, and high-skill arcade combat.

## 2. Core Pillars

- Zero-Latency, Deterministic Combat: The game polls input and changes state on fixed integer ticks. It has zero GC
  pauses, and rollback and replay give the same result.
- High-Contrast Vector-to-Sprite Silhouettes: Clean stick-figure silhouettes come from pre-baked glyph and sprite
  atlases and SIMD/SWAR blits. Procedural motion trails accent them.
- Expressive Cancel & Chain Combos: Accessible directional inputs chain smoothly through cancel windows into air
  juggles and finishers.
- Tactile Hit-Stop & Damage-Clipped FX: Frame-accurate hit-freeze, camera offset shake, and local particle bursts
  redraw only the dirty screen regions.

## 3. Gameplay Systems

### 3.1 Player Controls

- Movement:
  - `Left / Right`: Walk
  - `Up`: Jump (the time that the input stays down gives a short hop or a full hop)
  - `Down`: Crouch
  - `Double-Tap Left/Right` or `Dash Macro`: Forward/Back Dash
- Combat & Defense:
  - `Light Attack`: Fast jab / poke
  - `Heavy Attack`: High-damage launcher or knockback blow
  - `Special Attack`: Directional signature move
  - `Grab`: Close-range throw (beats Guard)
  - `Guard`: Block, up or low
  - `Dodge`: Spot-dodge or roll with a fixed invulnerability (`i-frame`) window

### 3.2 Combat Mechanics

- Box Collision (AABB): Pure integer tests of the hitbox (`attack`) against the hurtbox (`body`). No floating-point
  epsilon drift.
- Frame Data: Exact integer tick counts control each move: `startup`, `active`, `recovery`, `hit_stop` (freeze frames),
  and `cancel_window`.
- Fixed-Point Knockback: Knockback vectors use `16.16` fixed-point math, and the weight of the move scales them:
  - Light attacks: Low impulse, fast recovery.
  - Heavy attacks: High horizontal knockback or vertical launch.
  - Specials: Wall-bounce, ground-bounce, or multi-hit carry.
- Combo & Juggle System:
  - Chains of normals (`Light → Light → Heavy → Special`).
  - Jump-cancels on launchers (`Crouch Heavy → Jump → Air Chain`).
  - Gravity scales up with each hit of an air juggle, to prevent infinite loops.

## 4. Characters

### 4.1 Base Fighter: Raze

A balanced all-rounder with rushdown tools. Its design teaches the core space between fighters and cancel timings.

- Light Punch: 4-frame startup jab; chains into itself.
- Heavy Punch: Straight cross with a lunge and strong horizontal knockback.
- Kick: Mid-range horizontal poke; good to punish a whiff.
- Uppercut (`Down + Heavy`): Anti-air that rises, and the primary juggle launcher.
- Air Kick (`Air + Down + Heavy`): Steep downward dive-kick that causes ground-bounce on counter-hit.
- Special (`Forward + Special`): High-speed dash strike that leaves a multi-frame afterimage trail.
- Grab: Collar throw with a step forward and a hard knockdown.

## 5. Visual & Audio Design

### 5.1 Visual Style & Render Pipeline

- Art Direction: Pure black stick-figure silhouettes on high-contrast, low-luminosity backgrounds. The palettes keep a
  controlled contrast spread. Thus the fighter silhouettes stay readable during heavy FX.
- SIMD/SWAR Blits: Aligned atlas sheets hold the sprite frames and limb segments. Host-width SIMD/SWAR primitives blit
  them.
- Damage-Clipped Dirty Rects: Each frame blits again only the changed regions (fighters, active trails, HUD bars, and
  impact sparks). Thus the idle CPU overhead stays near zero.
- Procedural Effects:
  - Integer-offset camera shake on heavy impacts.
  - Multi-frame alpha-decayed afterimage trails during dashes and specials.
  - Crisp geometric impact sparks on hit/block and optional blood particles with a toggle.

### 5.2 Audio Design

- Low-Latency PCM Mixer: Pre-decoded integer PCM buffers mix directly into the host audio ring buffer.
- Audio Cues: Sharp high-frequency clicks for lights and sub-bass thuds for heavies. Air whooshes follow velocity
  thresholds, and distinct metallic/synthetic chimes mark clashes and specials.

## 6. Game Modes

- Arcade Mode: Classic 8-stage ladder, with AI reaction windows that get faster, and a final boss encounter.
- Versus Mode: Local 1v1 (keyboard split or dual HID controllers), best-of-3 rounds with a count, and instant rematch.
- Practice Mode: Live AABB hitbox/hurtbox overlays, frame-by-frame steps through `impero`, input history tape, dummy
  guard/recovery toggles, and frame-advantage readouts.
- Survival Mode: Single-round gauntlet with no end, with partial health recovery per KO, and enemy aggression that scales
  up.

## 7. Technical Architecture (Orior Integration)

### 7.1 Core Systems

- Memory Model (`MMgr`): All fighter states, hitboxes, particle pools, and replay buffers live inside a single
  pre-allocated, cache-aligned static arena. Zero dynamic heap allocations (`malloc`/`free`) occur during play.
- Split-Brain Execution (`impero` + `tabvla`):
  - `impero` owns the deterministic simulation loop, collision solver, state machine, and input ring buffer.
  - `tabvla` reads the triple-buffered framebuffer pointer to present frames natively on `Win32`, `X11`, or `AppKit`.
- Deterministic Physics: `16.16` fixed-point position, velocity, and gravity integrators guarantee bit-identical
  outcomes across `x86-64` and `AArch64` for replay verification.

### 7.2 Core Data Structures (C11)

```c
typedef struct {
    int32_t x, y;          /* 16.16 fixed-point world coordinates */
    int32_t vx, vy;        /* 16.16 fixed-point velocity */
    int32_t health;
    uint16_t state;        /* Bitmask: IDLE, WALK, JUMP, ATTACK, HITSTUN, BLOCK */
    uint16_t state_frame;  /* Current tick within active state */
    uint16_t hitstop_rem;  /* Remaining freeze ticks */
    int8_t   facing;       /* +1 right, -1 left */
    uint8_t  current_move;
} Actor;

typedef struct {
    int16_t x_off, y_off;  /* Offset relative to Actor anchor */
    int16_t w, h;
} AABB;

typedef struct {
    uint8_t startup;
    uint8_t active;
    uint8_t recovery;
    uint8_t hitstop;
    uint8_t cancel_start;
    uint8_t cancel_end;
    int16_t damage;
    int32_t kb_x, kb_y;    /* 16.16 fixed-point knockback impulse */
    AABB    hitbox;
} Move;
```

### 7.3 Deterministic Collision & Hit-Stop Loop

```c
if (aabb_overlaps(attacker_world_box, defender_hurtbox)) {
    defender->health -= move->damage;
    defender->vx = move->kb_x * attacker->facing;
    defender->vy = move->kb_y;
    attacker->hitstop_rem = move->hitstop;
    defender->hitstop_rem = move->hitstop;
    dirty_rect_mark_union(attacker_bounds, defender_bounds);
}
```

## 8. Development Roadmap

- Phase 1, Deterministic Core & Prototype: Fixed-point `Actor` kinematics, `MMgr` arena setup, `Raze` basic normals,
  AABB hitboxes, and the damage-clipped render of `tabvla`.
- Phase 2, Combat Depth & Lab Tools: Cancel windows, juggle gravity scales, special moves, hit-stop, and Practice Mode
  hitbox/frame-step overlays through `impero`.
- Phase 3, Roster & Modes: More stick fighters with distinct archetypes (zoner, grappler, rushdown), Arcade ladder,
  Survival mode, and deterministic state-machine AI.
- Phase 4, Audio, Replay & Polish: Lock-free PCM audio mixer, compact binary input-replay records (`BLAKE3`
  verified), and cross-platform SIMD/SWAR blit tune-up.

## 9. Risks & Mitigations

- Risk: Input latency across different OS window backends (`Win32`, `X11`, `AppKit`).
  - Mitigation: Poll raw HID/keyboard events directly inside the `impero` tick boundary, before the simulation step.
    Thus the input samples do not depend on the OS compositor vsync.
- Risk: Fast stick limbs are hard to follow by eye during multi-hit combos.
  - Mitigation: Render high-contrast smear frames and motion trails that scale with velocity on active attack ticks.
    Pair them with crisp hit-stop pauses on contact.
- Risk: Infinite corner juggles.
  - Mitigation: Apply cumulative integer gravity scales and knockback decay on each consecutive air hit.

## 10. Summary

Stick Fighter pairs classic Flash-era stick-figure choreography with Orior's deterministic, zero-GC C11 engine. The
visuals stay minimalist, the physics stays fixed-point, and the render stays strictly damage-clipped. Thus the game
delivers instant tactile feedback, rock-solid frame data, and the same performance on each platform.
