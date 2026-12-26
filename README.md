# Skate or Segfault

Skateboarding plus demolition, written in C++ and compiled to WebAssembly. Your combo is the bomb.

**Play it: https://skate-or-segfault.justinbaffico.workers.dev**

Straight into solo free skate, no login: https://skate-or-segfault.justinbaffico.workers.dev/?play=free (or `?play=run` for the two-minute run)

![Screenshots](docs/shots.png)

## Play

| Where | How |
|---|---|
| This Mac | Double-click `play.command` (opens `dist/index.html`) |
| Phone, same Wi-Fi | Double-click `phone.command`, open the address it prints |
| PlayStation controller | Pair or plug it in, open the game, press any button |

## Controls

| Action | PlayStation | Keyboard | Touch |
|---|---|---|---|
| Steer, push, brake | Left stick | WASD or arrows | Left thumb |
| Ollie (hold, release) | Cross | Space | OLLIE |
| Flip trick + direction | Square | J | FLIP |
| Grab + direction | Circle | K | GRAB |
| Grind, wallride | Triangle | L | GRIND |
| Bomb. In the air: blast jump | R2 | F or left click | BOMB |
| Manual. High in the air: backflip | L1 | Q | MANUAL |
| Powerslide to boost. In the air: frontflip | R1 | E | |
| Slow-mo | L2 | Shift or right click | SLOW |
| Hide core, set mine (versus) | R3 or touchpad | R | PLANT |
| Pause | Options | Esc | II |

## How it plays

- Land a combo of x3 or more and it **detonates**. Bigger multiplier, bigger blast. x10 is a SEGFAULT.
- Bombs under you launch you. Chain them.
- Ramps, rails and bowls are `const`: they survive everything. Buildings, cars and fuel tanks do not.
- Break enough city and the **Garbage Collectors** come. Bomb them or stomp them. If one hits you, the game takes a GC pause.

## Game of SEGV (turn-based)

1. **Hide.** 60 seconds. Hide the core, set 3 mines, wreck the place. Your best combo sets the lock.
2. **Hunt.** Your friend loads into your exact wreckage with 75 seconds. A painted trail shows where you went, then goes cold.
3. **Match.** They must land half your best combo to unlock the core, then blow it up.
4. **Miss** and they take a letter. S-E-G-V and you are out. The damage stays for the whole match.

## Put it on your website

1. Double-click `server/deploy.command`. The first run opens Cloudflare in your browser: click **Allow**.
2. When it asks for `CREW_CODE`, type any phrase you will text to friends.
3. It prints an address ending in `workers.dev`. Open it, choose **Game of SEGV**, and make your login with the crew code.
4. Your own domain (it must already be on Cloudflare): in `server/wrangler.toml`, uncomment the `routes` line, put in your address, and run step 1 again.

To check it: open `https://YOUR-ADDRESS/api/hello`. It should say `{"segv":1}`.

Alerts: each player taps **Turn on turn alerts**. On iPhone they must first Share > Add to Home Screen and open it from there. **Text them** opens Messages with the link filled in.

## What C++ is doing for the game

| C++ strength | What you get |
|---|---|
| Fixed memory, no garbage collector | 48 MB, set at start, never grows. The only GC pause is the joke one |
| Control over data layout + SIMD | Up to 12,288 tumbling bricks, moved four at a time |
| Raw speed | City built one 64 m chunk per frame as you move, dropped behind you |
| Cheap culling on the CPU | Anything hidden behind a building is never sent to the GPU |
| Same result on every device | A versus turn sends seed + blast list (a few KB), not a map |

Settings > Engine stats shows this live. Graphics adjusts itself (resolution, shadows, view distance, debris).

## Code

| File | Job |
|---|---|
| `src/world.h` | City generator, streaming, surfaces, demolition |
| `src/skater.h` | Physics, tricks, grinds, bails |
| `src/game.h` | Enemies, tasks, versus, camera, auto quality |
| `src/gfx.h`, `src/mesh.h` | Renderer, riso print shader, culling |
| `src/fx.h`, `src/rig.h`, `src/audio.h` | Explosions, characters, synthesised sound and music |
| `web/` | Page, HUD, input, menus |
| `server/worker.js`, `web/rules.js` | Turn server, match rules |

Rebuild with `./build.sh` (installs its compiler into `.toolchain/` if missing). Fonts: Dela Gothic One and Martian Mono, SIL Open Font License.
