# Dethrace modernization roadmap

Keep the original experience available. Each enhancement should have a launcher setting, a documented INI key and a safe default for existing players. Camera, display and controller preferences should work independently wherever possible.

## 1. Handling and launcher · Implemented, awaiting playtesting

- [x] Offer Classic and Modern single-player handling with adjustable steering and self-centring.
- [x] Save settings and map driving inputs with SDL 3.
- [ ] Check keyboard and physical controller response at 30, 60 and 120 fps, including disconnects and reconnects.

## 2. Chase camera · Implemented, awaiting playtesting

- [x] Add Classic, Modern and Cinematic presets, spring-smoothed rotation and a gradual speed-based field of view.
- [ ] Check car visibility in slides and test corners, reversing, jumps, walls, recovery and replay transitions on the same route at multiple frame rates. Tune the presets from those runs.
- [x] Add adjustable corner look-ahead and reduce vertical shake over bumps.
- [x] Add horizontal right-stick orbit and delayed automatic centring. Resolve conflicts when the right stick controls steering. Offer a fixed field of view for motion sensitivity.

## 3. Display and frame pacing · Software view implemented, awaiting playtesting

- [x] Expose borderless fullscreen, display selection, VSync and frame limits. Use fractional frame deadlines with SDL 3.
- [ ] Compare frame times and input latency on real 60, 120 and 144 Hz displays.
- [x] Support desktop and widescreen resolutions for the external software view. Verify 4:3, 16:9 and 21:9 projection with a test cube.
- [x] Render the software cockpit at the selected race resolution with a full-width windshield and scaled dashboard.
- [ ] Playtest wheels, cockpit layouts across cars, HUD, menu transitions and monitor switching. Explore native 3dfx rendering separately.

## SDL 3 migration · Implemented, awaiting playtesting

- [x] Build and package the game with SDL 3 as the sole windowing and input backend.
- [ ] Playtest windowed and borderless modes, OpenGL/3dfx, and controller hotplug on supported platforms.

## 4. HUD and accessibility · Implemented, awaiting playtesting

- [x] Offer a modern HUD alongside the original. Add scale and safe-area settings for text, instruments, timer and map.
- [ ] Check readability at 720p, 1080p and 4K. Verify that cockpit instruments and race messages never overlap.

Automated layout checks cover all three resolutions. The Linux demo smoke test covers chase, cockpit and map views.

## 5. Controller support · Implemented, awaiting playtesting

- [x] Navigate menus, pause, confirm and go back using a controller. Show prompts for the active device and retain keyboard fallback.
- [x] Add adjustable vibration for impacts, terrain and traction loss. Stop feedback on pause, focus loss and disconnect.
- [ ] Playtest input prompts and tune vibration strengths with physical controllers.

## 6. Vehicle physics · Tuned in the demo, awaiting hands-on playtesting

- [x] Add [Test Drive](README.md#test-drive) with live physics switches, timed laps, AI traffic, a figure eight and a derby arena.
- [x] Prototype suspension damping and collision response as separate single-player options.
- [x] Compare controlled drops, sudden suspension compression and head-on impacts in the demo at 30, 60 and 120 fps.
- [ ] Drive the same route by hand at each frame rate. Check uneven curbs, jumps, glancing wall hits and impacts with heavier cars.
- [ ] Verify multiplayer behavior in-game. Save compatibility is outside this iteration.

Automated tests cover simplified landing and curb models at all three frame rates, head-on impulse targets, single-player timing selection and launcher preferences. An instrumented Linux demo run used the same starting grid for 45 two-second simulations. Each of three scenarios ran at 30, 60 and 120 fps with Classic, Modern, Modern with each option alone and Modern with both. After refreshing speed between physics steps, all logged positions and velocities matched across frame schedules to six decimal places within each configuration.

| Demo scenario | Classic (25 Hz) | Modern (50 Hz) | Both options (50 Hz) |
| --- | ---: | ---: | ---: |
| Peak upward speed after a 0.85-unit drop | 0.731 | 0.636 | 0.547 |
| Peak upward speed after 0.075 units of sudden compression | 1.712 | 1.494 | 1.307 |
| Player rebound speed after a head-on hit at 20 units/s closing speed | 0.138 | 0.138 | 1.031 |

Speeds use physics units per second. The compression test moved the chassis down over flat ground to approximate a curb. Separate six-second, offscreen acceleration runs exercised the renderer at all three frame caps with both options on. Opponent placement varied between launches, so only the controlled runs were used for numerical comparisons.

## 7. Graphics

- [x] Add palette-aware mipmapping for opaque track surfaces in the software renderer. Modern enables it by default.
- [x] Add optional bilinear filtering to the software renderer for opaque track surfaces. Keep Modern on Mipmapped.
- [ ] Compare Mipmapped and Bilinear on road markings and distant buildings in motion at 4× and 8×. Check shimmer, detail changes, loading time and frame times.

- [x] Offer Classic, 2×, 4× and 8× draw distances for software races. Modern selects 4×. Extend track and vehicle visibility and stabilize vehicle detail changes.
- [ ] Compare 4× and 8× on a large open map and a crowded city route. Watch distant buildings, cars, transparent scenery and road flicker. Check frame times and camera changes in cockpit and replay.

- [x] Prototype dynamic vehicle shadows with two quality settings in the software renderer and a Classic fallback for unsupported renderers.
- [x] Prototype [dynamic lighting](docs/CONFIGURATION.md) with headlights, brake glow and explosion flashes. High adds up to three nearby cars. Classic remains the default.
- [ ] Compare Classic, Dynamic and High on the same route. Brake near a wall, turn through a tunnel, and check light spill and palette banding. Verify that switching presets restores Classic lighting.
- [ ] Compare busy scenes on representative hardware. Check visibility in tunnels, replay rendering and frame times before enabling any new default.

## Release checks

For each milestone, test a clean profile and an existing INI, verify that disabling the feature restores the original behavior, and document platform limitations. Record automated results separately from in-game playtests.
