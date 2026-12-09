# Lake Fighter: Game Plan

A pixel-art fighting game in the arcade versus-fighter style, set on the Burlington, Vermont shore of Lake Champlain, looking west across the water to New York. You play a native mussel defending the shoreline from invasive zebra mussels: beat them, then collect them before they reattach. Three stages of rising difficulty lead into a two-phase boss fight against a giant pair of hands belonging to a researcher running a transect overhead.

Everything here (characters, move names, art, stages) is original. We borrow the genre's conventions: six attack buttons, motion inputs, frame data, blocking, supers.

## 1. The player: Lampsilis, the Eastern Lampmussel

The Eastern lampmussel (*Lampsilis radiata*) is native to Lake Champlain. Real lampmussels flap a fish-shaped lure made of mantle tissue to attract host fish, and release larvae called glochidia. Both become moves.

### Buttons

Six attacks, laid out the way genre players expect:

| | Light | Medium | Heavy |
| --- | --- | --- | --- |
| **Shell** (punch) | LS | MS | HS |
| **Foot** (kick) | LF | MF | HF |

Directions use numpad notation in code and data (5 = neutral, 6 = forward, 2 = down, 236 = quarter circle forward).

### Basics

- Walk, dash (66 / 44), jump (neutral, forward, back), crouch.
- Hold back to block high, down-back to block low. Overheads must be blocked standing, sweeps crouching.
- Throw: LS + LF up close. Throw tech within a short window.
- Normals: standing, crouching and jumping versions of all six buttons, each with its own startup, active and recovery frames.
- Chain light attacks into each other, cancel normals into specials, cancel specials into the super.

### Specials

| Move | Input | What it does |
| --- | --- | --- |
| Glochidia Burst | 236 + S | Projectile: a cloud of larvae. Light is slow, heavy is fast. One on screen at a time. |
| Undertow Rise | 623 + S | Rising anti-air with invincible startup. Big punish if blocked. |
| Siphon Spiral | 214 + F | Spinning advance that passes over low attacks. |
| Shell Roll | Charge 4, then 6 + S | Rolling charge attack across the floor. |

### Super (meter)

- Meter fills by landing hits, blocking and collecting zebra mussels.
- **Lure Frenzy** (236236 + S, one full bar): the mantle lure flashes, pulling nearby enemies in, followed by a multi-hit shell barrage.

## 2. Enemies: zebra mussels

Zebra mussels (*Dreissena polymorpha*) anchor themselves with byssal threads, spread fast, and encrust everything. Their moves lean on that.

### Collection loop

1. A zebra mussel at zero health is knocked down and dazed (not removed).
2. The player walks over it and presses any attack (or a dedicated Collect button) to scoop it into the collection bag. Score, meter, and the stage's "collected" counter go up.
3. If it is left too long, it reattaches with byssal threads, stands up at partial health, and every few reattachments spawns a juvenile. Leaving bodies lying around makes the stage harder.
4. A stage ends when its collection quota is met and the screen is clear.

### Enemy types

| Type | First stage | Moveset |
| --- | --- | --- |
| **Striker** (basic) | 1 | Jab, low sweep, jump-in kick. Walks in and pokes. |
| **Veliger** (juvenile) | 2 | Small, fast, low health. Hops and nibbles. Sits so low that only low attacks reach it, unless it's caught mid-hop. |
| **Byssal Lasher** | 2 | Long-range thread whip (standing and low versions), and a thread pull that drags the player in for a throw. |
| **Spitter** | 2 | Fires veliger-spit projectiles on a 236-style windup. Retreats to keep distance. |
| **Colony** (brute) | 3 | Heavy, slow. Each of its attacks is armored through one hit during the windup. Overhead slam, command grab. |
| **Dreissena** (rival) | 3 (end) | A full rival fighter mirroring the player's tools: projectile, anti-air, dash, super. The stage 3 finale is a straight 1v1 round. |

### AI tiers

Each enemy runs a small state machine (approach, poke, block, retreat, special) with tunables per difficulty tier: reaction time in frames, block chance, anti-air chance, aggression. The rival uses the top tier plus input reading (anti-airs jumps, punishes unsafe specials).

## 3. Stages

The whole game takes place along one long scrolling stretch of shoreline, viewed facing west from Burlington: the beach of sand and rock in the foreground where the fights happen, the open lake beyond, and the New York shore (Plattsburgh and smaller towns) under the Adirondacks on the horizon, at sunset. Stages differ by how far along the shore they are and in their mix of sand and rock, not by switching to a new location.

Each stage is a series of arena screens along that shore. The camera locks while a wave is active, then slides to the next screen once the wave is cleared and collected, like a beat-em-up's screen push. Health carries over between screens within a stage and refills partly between stages.

| Stage | Setting | Screens | Waves and difficulty |
| --- | --- | --- | --- |
| 1. The Beach | Mostly sand, a first rocky stretch | 3 | Strikers only, 1 to 2 on screen at a time. Low AI tier, long reattach timer. Doubles as the tutorial: on-screen prompts for each special. |
| 2. The Cobbles | Longer rocky stretches between the sand | 3 | Strikers, Veligers, Lashers, Spitters. Up to 3 at once. Mid AI tier, shorter reattach timer. |
| 3. The Ledges | Mostly rock and shale ledges crusted with zebra mussels | 3 + finale | Every type including Colonies, up to 4 at once. High AI tier, shortest reattach timer. Ends with the Dreissena 1v1 (best of 3 rounds, in the classic round format). |
| 4. The Transect | Quadrat frames laid on the sand at the water's edge, transect tape stretched along the beach | Boss arena | See below. |

Difficulty scales through: number of enemies on screen at once, enemy type mix, AI tier, enemy health and damage, reattach timer, and collection quota.

## 4. Boss: The Transect

The researcher wades in the shallows behind the beach, mostly cut off by the top of the screen (so detail is minimal). Only their two hands reach down into the arena. The hands are the targets.

### How the fight works

- One boss health bar. Damage is dealt by hitting the hands.
- Each hand has its own stagger meter. Fill it and that hand slumps to the floor, open to big combos for a few seconds.
- A grabbed player is pulled into a sample bag: mash or rotate the stick to escape, taking damage each second.
- Below 50% health the fight switches to phase 2 (stage 4b). The screen shakes, the researcher repositions, and the hands get faster.

### Phase 1 (stage 4a): Smack and Grab

| Attack | Telegraph | How to avoid | Punish window |
| --- | --- | --- | --- |
| **Smack** | Shadow grows on the floor under the hand for about 1 second | Walk or dash out of the shadow | The hand stays flat on the floor briefly after impact. Best time to combo it. |
| **Grab** | Hand lowers to floor level on one side, fingers open | Jump over it, or hit it with Undertow Rise as it closes | Missed grab leaves the hand open while it pulls back. |

### Phase 2 (stage 4b): Ruggles and Grab

| Attack | Telegraph | How to avoid | Punish window |
| --- | --- | --- | --- |
| **Ruggles rush** | The researcher's dog Ruggles barks off-screen on the side he will run in from, while the researcher turns to watch. A low run (jump it) or a leap (crouch under it). | Read the height and jump or crouch | Ruggles stops and digs on the far side, then runs off. |
| **Grab** (faster) | Shorter windup; sometimes both hands at once from opposite sides | Jump between them, or knock one away to open a gap | Same as phase 1 but shorter. |

Phase 2 also drops a quadrat frame onto the arena now and then as a hazard that blocks movement.

### Win

At zero health the researcher drops their clipboard, the hands withdraw, and the ending shows the total zebra mussels collected across the run. From there, the view sinks to the bottom of the lake, where its native mussels dance to the victory music while the credits roll.

## 5. Controls and controller support

Controller support is a first-class requirement, not an afterthought.

### Default bindings

| Action | Gamepad (Xbox labels) | Keyboard |
| --- | --- | --- |
| Move | D-pad or left stick | WASD |
| LS / MS / HS | X / Y / RB | U / I / O |
| LF / MF / HF | A / B / RT | J / K / L |
| Throw | LB (or LS + LF) | Space |
| Pause | Start | Escape |

### Requirements

- Works with any controller raylib/GLFW recognizes (Xbox, PlayStation, Switch Pro, generic) through its built-in mapping database.
- D-pad and left stick both drive movement. Stick is snapped to 8 directions with a deadzone.
- Hot-plug: a controller connected mid-game is picked up, and a disconnect pauses the game.
- Rebinding screen for both keyboard and gamepad, saved to `config/controls.yaml`.
- Menus fully navigable by controller.
- Works in the web build too (browser Gamepad API through raylib).
- An optional on-screen input display (training mode style) for debugging motion inputs.

## 6. Technical design

Built on the existing engine in this repo (raylib, scenes, ImGui, yaml-cpp config, unit tests). No 3D physics: fighting games need exact, frame-based boxes, so combat uses its own deterministic hitbox system.

### Core rules

- **Fixed 60 Hz simulation.** All gameplay runs in `onFixedUpdate` at 60 ticks per second so frame data means real frames. Change `physics.fixed_hz` in `game.yaml` from 50 to 60.
- **Frame data in YAML.** Every move is data: startup, active, recovery, damage, hitstun, blockstun, pushback, knockdown, cancel rules, and a list of hitboxes and hurtboxes per frame range. Tuning is a config edit, not a rebuild.
- **Input buffer.** Each tick records the direction (numpad) and button presses into a ring buffer of about 30 frames. The motion parser scans it with lenient windows (for example 236 within 12 frames, button within 4 frames after) and a priority order: super, then specials, then normals.
- **Hit resolution.** Each tick: gather active hitboxes, test against opposing hurtboxes, apply hit or block, then hitstop (a few frozen frames on impact), pushback, and state change. One hit per move per target unless the move says otherwise.
- **Fighter state machine.** Idle, walk, dash, crouch, jump, attack (startup, active, recovery), hitstun, blockstun, knockdown, dazed (enemies), grabbed, thrown, KO.
- **Debug tools (ImGui).** Toggle hitbox and hurtbox drawing, frame stepping, slow motion, an input history panel, and live move-data reload.

### Planned code layout

```
app/src/
  input/        InputDevice (keyboard + gamepad), InputBuffer, MotionParser, Bindings
  combat/       MoveData (YAML loading), Hitbox, CombatSystem (hit resolution, hitstop)
  fighters/     Fighter (shared state machine), Player, ZebraMussel + enemy subtypes, EnemyAI
  boss/         TransectBoss, BossHand, attack patterns
  stage/        StageDirector (waves, screen slides, quotas), StageData (YAML)
  ui/           HUD (health, meter, collected count, timer), InputDisplay
  scenes/       Title, Controls/Rebind, StageScene, BossScene, StageClear, GameOver/Continue, Pause
app/config/
  game.yaml, controls.yaml, moves/*.yaml, stages/*.yaml
```

### Engine additions

`engine::InputSystem` currently handles keyboard and mouse only. Gamepad polling (buttons, triggers, sticks, connect and disconnect) gets added there so every scene can use it, with the fighting-game input buffer layered on top in `app/src/input/`.

### Tests

Add to `tests/`: motion parser (236, 623, 214, charge, 236236, with and without sloppy inputs), input buffer timing windows, hitbox overlap and hit resolution order, and the stage director's wave and quota logic.

## 7. Art and audio

- Start with placeholder shapes (colored rectangles and circles with hitbox overlays) so gameplay can be tuned before any art exists.
- Then sprite sheets loaded through `engine::Animation::fromSheet`.
- The game draws at 384x216 and scales up to the window by the largest whole number that fits (1152x648 by default, 1920x1080 at 5x), so every pixel stays square and sharp. World units are game pixels: a fighter stands about 60 pixels tall. Fighters move on a single line, as in Street Fighter 4 to 6: the depth of the beach and the lake is only visual.
- The backdrop is parallax layers: sunset sky and clouds, the Adirondacks, the New York shore with Plattsburgh's buildings and lights, the lake with the sun's glitter path and a sailboat, and the beach of sand and rock with waves lapping at its edge. It is drawn in code for now, laid out so painted layers can replace each one.
- Audio: hit sounds per strength, a block sound, a collect "plink", special-move cues, one music track per stage plus the boss.

## 8. Milestones

| # | Milestone | Done when |
| --- | --- | --- |
| M0 | Foundation | Project renamed to Lake Fighter, 60 Hz tick, gamepad support in `InputSystem`, keyboard and gamepad bindings, an input display showing live directions and buttons. |
| M1 | One fighter | Placeholder player walks, dashes, jumps, crouches, blocks, and has all 18 normals from YAML frame data, with hitbox debug drawing. A stationary dummy to hit. |
| M2 | Specials and super | Motion parser with tests, all four specials, cancels, meter, Lure Frenzy, throws. |
| M3 | Zebra mussels | Striker with AI, daze and collection loop, reattach timer, HUD. |
| M4 | Stages 1 to 3 | Stage director with waves, screen slides, quotas, all enemy types, the Dreissena 1v1, stage clear and game over screens. |
| M5 | The Transect | Both boss phases, hand stagger, grab escape, ending screen. |
| M6 | Art, audio, polish | Sprites, backgrounds, sound, rebinding screen, controller hot-plug, web build check, difficulty tuning pass. |

M0 through M2 matter most: if moving and attacking feel good against a dummy, everything after builds on solid ground.

## 9. Open decisions

- **Two-player:** single-player only, or local 2P co-op (second mussel) or versus (player vs player using the rival)? The fighter code supports either if planned for early.
- **Button count:** six buttons is the genre standard. A four-button simplified mode (light and heavy only) could be added for casual players.
- **Lives and continues:** decided: arcade style. A run gets 3 continues; a knockout offers one with a 10 second countdown, and continuing restarts the current screen at full health (that screen's score is lost). Out of continues, the run ends on a game over screen with the final score.
