# Stick Fighter — Game Design Document (Orior Engine)

## 1. Game Overview

### 1.1 Concept

Stick Fighter is a fast, deterministic, frame-accurate 2D fighting game built on Orior's native 2D sprite and
software-rasterization stack. Featuring minimalist stick-figure fighters, exaggerated limb kinematics, and crunchy
impact physics, it recreates the snappy feel of classic early-2000s Flash stick-fighter animations without runtime
garbage collection or non-deterministic floating-point drift.

### 1.2 Target Platforms

- Desktop (Native): Windows (`Win32`), Linux (`X11` direct protocol), and macOS (`AppKit`) via `tabvla`.
- Architectures: `x86-64` and `AArch64`.
- Headless / Replay Verification: Command-line execution via `impero` (`imp`) for deterministic frame-stepping, AI
  training, and regression testing.

### 1.3 Target Audience

Players who appreciate classic Flash-era stick-figure choreography, zero-latency native input responsiveness, crisp
frame-data mechanics, and high-skill arcade combat.

## 2. Core Pillars

- Zero-Latency, Deterministic Combat: Input polling and state transitions run on fixed integer ticks with zero GC
  pauses and deterministic rollback/replay parity.
- High-Contrast Vector-to-Sprite Silhouettes: Clean stick-figure silhouettes rendered via pre-baked glyph/sprite
  atlases and SIMD/SWAR blitting, accented by procedural motion trails.
- Expressive Cancel & Chain Combos: Accessible directional inputs that chain smoothly through cancel windows into air
  juggles and finishers.
- Tactile Hit-Stop & Damage-Clipped FX: Frame-accurate hit-freeze, camera offset shake, and localized particle bursts
  that only redraw dirty screen regions.

## 3. Gameplay Systems

### 3.1 Player Controls

- Movement:
  - `Left / Right`: Walk
  - `Up`: Jump (with short-hop vs. full-hop input duration check)
  - `Down`: Crouch
  - `Double-Tap Left/Right` or `Dash Macro`: Forward/Back Dash
- Combat & Defense:
  - `Light Attack`: Fast jab / poke
  - `Heavy Attack`: High-damage launcher or knockback blow
  - `Special Attack`: Directional signature move
  - `Grab`: Close-range throw (beats Guard)
  - `Guard`: Standing/Crouching block
  - `Dodge`: Spot-dodge or roll with a fixed invulnerability (`i-frame`) window

### 3.2 Combat Mechanics

- Axis-Aligned Bounding Box (AABB) Collision: Pure integer hitbox (`attack`) vs. hurtbox (`body`) intersection
  checks. No floating-point epsilon drift.
- Frame Data: Every move is governed by exact integer tick counts: `startup`, `active`, `recovery`, `hit_stop`
  (freeze frames), and `cancel_window`.
- Fixed-Point Knockback: Knockback vectors use `16.16` fixed-point math scaled by move weight:
  - Light attacks: Low impulse, fast recovery.
  - Heavy attacks: High horizontal knockback or vertical launch.
  - Specials: Wall-bounce, ground-bounce, or multi-hit carry.
- Combo & Juggle System:
  - Gatling chains (`Light → Light → Heavy → Special`).
  - Jump-cancels on launchers (`Crouch Heavy → Jump → Air Chain`).
  - Gravity scaling per hit during airborne juggles to prevent infinite loops.

## 4. Characters

### 4.1 Base Fighter: Raze

A balanced, rushdown-capable all-rounder designed to teach core spacing and cancel timings.

- Light Punch: 4-frame startup jab; chains into itself.
- Heavy Punch: Straight lunging cross with strong horizontal knockback.
- Kick: Mid-range horizontal poke; good for whiff punishing.
- Uppercut (`Down + Heavy`): Rising anti-air and primary juggle launcher.
- Air Kick (`Air + Down + Heavy`): Steep downward dive-kick that causes ground-bounce on counter-hit.
- Special (`Forward + Special`): High-speed dash strike leaving a multi-frame afterimage trail.
- Grab: Forward-stepping collar throw with hard knockdown.

## 5. Visual & Audio Design

### 5.1 Visual Style & Rendering Pipeline

- Art Direction: Pure black stick-figure silhouettes on high-contrast, low-luminosity backgrounds (adhering to
  controlled contrast-spread palettes to keep fighter silhouettes readable during heavy FX).
- SIMD/SWAR Blitting: Sprite frames and limb segments are packed into aligned atlas sheets and blitted using
  host-width SIMD/SWAR primitives.
- Damage-Clipped Dirty Rects: Only modified bounding regions (fighters, active trails, HUD bars, and impact sparks) are
  re-blitted per frame, keeping idle CPU overhead near zero.
- Procedural Effects:
  - Integer-offset camera shake on heavy impacts.
  - Multi-frame alpha-decayed afterimage trails during dashes and specials.
  - Crisp geometric impact sparks on hit/block and optional toggleable blood particles.

### 5.2 Audio Design

- Low-Latency PCM Mixing: Pre-decoded integer PCM buffers mixed directly into the host audio ring buffer.
- Audio Cues: Sharp high-frequency clicks for lights, sub-bass thuds for heavies, air whooshes tied to velocity
  thresholds, and distinct metallic/synthetic chimes for clashes and specials.

## 6. Game Modes

- Arcade Mode: Classic 8-stage ladder with escalating AI reaction windows and a final boss encounter.
- Versus Mode: Local 1v1 (keyboard split or dual HID controllers) with best-of-3 round tracking and instant rematch.
- Training Mode: Live AABB hitbox/hurtbox overlays, `impero`-driven frame-by-frame stepping, input history tape,
  dummy guard/recovery toggles, and frame-advantage readouts.
- Survival Mode: Endless single-round gauntlet with partial health recovery per KO and scaling enemy aggression.

## 7. Technical Architecture (Orior Integration)

### 7.1 Core Systems

- Memory Model (`MMgr`): All fighter states, hitboxes, particle pools, and replay buffers live inside a single
  pre-allocated, cache-aligned static arena. Zero dynamic heap allocations (`malloc`/`free`) occur during gameplay.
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

- Phase 1 — Deterministic Core & Prototype: Fixed-point `Actor` kinematics, `MMgr` arena setup, `Raze` basic normals,
  AABB hitboxes, and `tabvla` damage-clipped rendering.
- Phase 2 — Combat Depth & Lab Tools: Cancel windows, juggle gravity scaling, special moves, hit-stop, and Training
  Mode hitbox/frame-step overlays via `impero`.
- Phase 3 — Roster & Modes: Additional stick fighters with distinct archetypes (zoner, grappler, rushdown), Arcade
  ladder, Survival mode, and deterministic state-machine AI.
- Phase 4 — Audio, Replay & Polish: Lock-free PCM audio mixer, compact binary input-replay recording (`BLAKE3`
  verified), and cross-platform SIMD/SWAR blit tuning.

## 9. Risks & Mitigations

- Risk: Input latency across different OS windowing backends (`Win32`, `X11`, `AppKit`).
  - Mitigation: Poll raw HID/keyboard events directly inside the `impero` tick boundary before stepping simulation,
    decoupling input sampling from OS compositor vsync.
- Risk: Visually tracking fast stick limbs during multi-hit combos.
  - Mitigation: Render high-contrast smear frames and velocity-scaled motion trails on active attack ticks, paired with
    crisp hit-stop pauses on contact.
- Risk: Infinite corner juggles.
  - Mitigation: Apply cumulative integer gravity scaling and knockback decay on every consecutive airborne hit.

## 10. Summary

Stick Fighter pairs classic Flash-era stick-figure choreography with Orior's deterministic, zero-GC C11 engine. By
keeping visuals minimalist, physics fixed-point, and rendering strictly damage-clipped, the game delivers instant
tactile feedback, rock-solid frame data, and effortless cross-platform performance.
