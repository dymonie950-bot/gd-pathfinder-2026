# GdPathfinder (Geode mod)

A Geode mod for Geometry Dash 2.2081 that plays classic-mode levels automatically using a
search-based planner. See `about.md` for what it supports.

## Build

**Easiest (works from a phone):** push this folder to a GitHub repo and run the
*Build Binaries* workflow (Actions tab). Download the `.geode` from the artifact and drop it
into Geode's `mods` folder.

**Locally:**
```
geode sdk install            # once
geode build                  # desktop
geode build -p android64 --ndk   # Android (needs the NDK)
```
Before publishing, change `id` and `developer` in `mod.json` (currently `yourname`).

## Layout
- `src/Physics.*`   – pure C++ physics model (no Geode), self-calibrating from live game state
- `src/Planner.*`   – depth-first search over hold/release decisions, with state de-duplication
- `src/Pathfinder.*`– reads the game, builds hitboxes, runs the planner, presses the button
- `src/main.cpp`    – Geode hooks (input step, level lifecycle, pause-menu toggle)
- `tests/planner_test.cpp` – standalone test, no Geode required:
  `g++ -std=c++20 -O2 -Isrc tests/planner_test.cpp src/Physics.cpp src/Planner.cpp -o t && ./t`

## How it works
Every `step-ticks` physics ticks it reads the player state, gathers nearby blocks/hazards/orbs/portals,
and searches (DFS, ~6000 nodes) for a hold/release sequence that survives `horizon-steps` decisions.
Only the first decision is used, then it re-plans (receding horizon). The physics constants are
learned from what the game actually does, so small errors in the defaults get corrected as you play.

## Honest limitations
- Not a guarantee to beat every level: it only sees a short window ahead, and the model is an
  approximation (slopes, dual mode, trigger-moved objects, dash/green/black orbs aren't modelled).
- Hitboxes are approximated; tune *Hazard size* and *Player hazard hitbox* in settings.
- This source has not been compiled against the Geode SDK by the author; expect to fix a few
  API-name mismatches on first build.
- Runs with the bot active are forced into test mode so they never submit.
