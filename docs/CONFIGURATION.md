# Configuration

Dethrace looks for a `dethrace.ini` file in the [system preferences directory](https://wiki.libsdl.org/SDL3/SDL_GetPrefPath):
| Platform | Example Path                                                                 |
|----------|----------------------------------------------------------------------|
| Windows  | `C:\Users\<NAME>\AppData\Roaming\dethrace\dethrace.ini`                |
| macOS    | `/Users/<NAME>/Library/Application Support/dethrace/dethrace.ini`      |
| Linux    | `/home/<NAME>/.local/share/dethrace/dethrace.ini`                      |


If this file is not present, dethrace will run with default configuration and attempt to discover the correct Carmageddon directory to use (see below).

## Launcher

Run the copy of `launcher.py` next to the executable with Python 3.8 or later and Tk (on Debian, install `python3-tk`). You can also run `python3 tools/launcher.py` from the source tree and select a built executable when prompted.

Choose **Carmageddon** or **Splat Pack** on the Play tab. The launcher checks configured directories, local folders and common Steam and GOG locations for `DATA/GENERAL.TXT`. It identifies Splat Pack by `DATA/RACES/CASTLE.TXT`. If detection fails, **Play game** prompts you to select the edition's folder or its `DATA` subfolder. Click the game folder button to change the selection. **Save** and **Play game** remember the selection in `[Launcher]` under `Edition`, with separate paths in `GameDirectory` and `SplatPackDirectory`. The launcher passes the selected folder to Dethrace with `--dir`.

**Save** updates changed settings in the preferences file. **Play game** saves and starts Dethrace. You can still start the game directly. On Linux, both programs respect `XDG_DATA_HOME`.

- **Play** opens with the preset matching your saved settings. **Modern** enables modern handling, suspension damping, collision response, the modern chase camera and HUD, desktop resolution, matching mirror and map window detail, 4× draw distance, mipmapping, dynamic shadows and controller vibration. **Classic** restores the classic values for these features. Both presets preserve controller mappings and other personal preferences. The launcher shows **Custom** when the preset settings differ from both presets.
- **Test Drive** launches [asset-free maps](../README.md#test-drive) using the Handling tab settings. The launcher remembers `Map` (derby, eight or oval), `Opponents` (0–7), `Pace` (Slow, Normal or Fast) and `FrameCap` (30, 60 or 120) in `[TestDrive]`. These options are independent of normal races.
- **Handling** selects Classic or Modern. Modern tuning values are retained when switching back to Classic.
- **Controller** configures Modern single-player driving. Choose a stick for steering and triggers or buttons for other actions. A button used as a pedal gives full input. Use **Unbound** to disable an input or free it for another action. **Reset mapping** restores the defaults shown below.
- **Camera** selects the chase preset and adjusts follow behavior.
- **Display** sets the window mode, monitor, race resolution, frame limit, draw distance, texture filtering, vehicle shadows, lighting and vertical sync.
- **Extras** groups legacy graphics, physics, audio and timer options. To expose another boolean feature, implement its INI key in the game and add its section, key, label and default to `EXTRAS` in `tools/launcher.py`.

## Example dethrace.ini file
```ini
[General]
ChaseCamera = Classic

; Enable original CD check
CdCheck = 0

; Enable original censorship check
GoreCheck = 0

; set to 0 to disable
FPSLimit = 60

; Full screen or window
Windowed = 1

; 3dfx mode (via OpenGL)
Emulate3DFX = 0

; Censored zombie/robots mode
BoringMode = 0

; Play cut scenes on startup and between races
Cutscenes = 0

; "hires" mode is 640x480, otherwise default 320x200
Hires = 1

; Only used in 'demo' mode. Default demo time out is 240s (4 mins)
DemoTimeout = 240

; Which directory in the [Games] section to run
DefaultGame = c1

; Original physics updates every 40ms, causing noticable camera juddering when cornering at slow speed
; Enabling this runs physics every frame, smoothing movement out
PhysicsPerFrame = 1

; Optional single-player steering and fixed 50 Hz physics
ModernHandling = 0
SuspensionDamping = 0
CollisionResponse = 0
SteeringSensitivity = 1.0
SelfCentringSpeed = 1.0

[Display]
Monitor = 1
Resolution = Classic
DrawDistance = Classic
InsetResolution = Classic
TextureFiltering = Classic
VehicleShadows = Classic
Lighting = Classic
VSync = 1

[HUD]
Style = Classic
Scale = 100
SafeArea = 3

[Camera]
LookAhead = Normal
Stabilize = 1
Orbit = 1
FixedFOV = 0

[Controller]
MenuNavigation = 1
ImpactVibration = 0
TerrainVibration = 0
TractionVibration = 0
Steer = LeftX
Accelerate = RightTrigger
Brake = LeftTrigger
Handbrake = South
Horn = East
ShiftDown = West
Recovery = Back
Repair = North
Map = Up
Mirror = Down
Cockpit = Right
LookBack = RightStick

[Games]
c1 = /opt/carma/c1
c1demo = /opt/carma/c1demo
sp = /opt/carma/splatpack

[Cheats]
EditMode = 0
FreezeTimer = 0
GameCompleted = 0

[Sound]
Enabled = 1
SoundOptionsScreen = 1
VolumeMultiplier = 1

[Network]
AdapterName = ""
```

## Display

**Borderless fullscreen** uses the desktop mode. Switch between windowed and fullscreen with Alt+Enter. The launcher stores window mode and frame limit in the existing `[General]` keys, `Windowed` and `FPSLimit`. Set the frame limit to 0 for unlimited rendering. VSync can still limit presentation to the monitor refresh rate.

| Display key | Default | Effect |
| --- | --- | --- |
| `Monitor` | `1` | Choose a display by SDL order, starting at 1. Unavailable numbers fall back to the first display. Window placement depends on the desktop environment. |
| `Resolution` | `Classic` | Choose Desktop to match SDL display bounds, or a size such as 1920x1080 or 3440x1440. |
| `InsetResolution` | `Classic` | **Mirror & map window → Match race** (`MatchRace`) renders both live views at the pixel density of the selected software race resolution. Choose Desktop or a larger custom resolution to see the extra detail. Modern enables this setting. |
| `DrawDistance` | `Classic` | Choose `2x`, `4x` or `8x` to multiply the main race camera's original range. |
| `TextureFiltering` | `Classic` | `Mipmapped` reduces distant shimmer. `Bilinear` also smooths nearby track textures in the software renderer. |
| `VehicleShadows` | `Classic` | Choose `Dynamic` for vehicle silhouettes or `High` for finer detail and smoother edges. |
| `Lighting` | `Classic` | Choose `Dynamic` for the viewed car and explosion flashes or `High` to include up to three nearby active cars. |
| `VSync` | `1` | Request synchronized presentation. Set to 0 to allow tearing and remove the refresh-rate cap. |

**Modern** selects 4× and **Classic** restores the original range. To override either preset, choose **Display → Draw distance** after selecting the preset. Older INI values `Extended` and `Far` both load as 2×.

At 2×, 4× and 8× the software renderer draws track sections out to the increased clipping distance, overriding the separate in-game track detail cutoff. It keeps detailed vehicle models visible farther away and delays switching to a simpler model by another 10% as a car recedes. The map and mirror keep their original clipping distances. Test Drive and OpenGL/3dfx use their existing rendering.

Try 8× on large open maps. Compare frame times with 4× on the same route and check distant surfaces for flicker. Track fog and darkness can still obscure distant scenery.

**Modern** enables mipmapping and **Classic** restores the original filtering. You can override either preset under **Display → Texture filtering**. Mipmapping works independently of draw distance. It builds smaller versions of opaque square track textures at load time, averaging colours in RGB and matching them to the race palette. Supported sizes are 32, 64, 128, 256 and 512 pixels per side.

Select **Bilinear** for smoother roads and walls up close. It uses the same mip levels, blends the four nearest texels in RGB and matches the result to the game palette. This can soften fine markings and increase frame times, especially at high resolutions. Materials with special shading keep the standard mipmap sampler.

The main software race view selects one level per group of surfaces sharing a material within a model. Large groups close to the camera can retain full detail at their far ends. Animated and transparent textures, cars, sprites, the HUD, menus, mirror, map, Test Drive and OpenGL/3dfx keep their original sampling.

In the launcher, select **Display → Vehicle shadows → Dynamic** or **Dynamic (high)**. The in-game shadow setting controls which vehicles cast shadows. Both dynamic modes project the current car mesh along a fixed light direction onto visible track surfaces. Translucent shadows fade as the car rises. High uses a 192×192 shadow map per car with extra edge filtering. Dynamic uses 96×96. OpenGL/3dfx falls back to Classic.

Select **Display → Lighting → Dynamic** or **Dynamic (high)** after choosing a Play preset. Both presets reset lighting to Classic. Headlights brighten surfaces ahead of the car, braking casts red light behind it, and explosion smoke produces a fading orange flash. Lighting works independently of shadows in the main software race view. It uses the race palette and visible surface depth, so light can spill through thin walls. Replays omit brake lighting because they lack brake pressure data. The map, mirror, Test Drive and OpenGL/3dfx retain their original rendering.

The resolution override renders both chase and cockpit views at the selected software resolution. Wide screens show more of the road horizontally while preserving vertical framing. The cockpit scales the original dashboard artwork and rear-view mirror to fit, keeping the wheel and gauges proportional on wide screens. Menus, map, reduced-size views and 3dfx keep their original render sizes. The **High resolution** option in Extras still controls the classic graphics mode.

Supported custom sizes are landscape, 640×480 through 5120×2160, with width divisible by four. Unsupported sizes fall back to Classic. Higher resolutions add CPU and memory cost. Try 1280x720 first if performance drops.

## HUD and accessibility

Open the launcher's **HUD** tab to select Classic or Modern. Modern puts a gold countdown clock between the race counters. In chase view, the tachometer, gear and speed sit at the bottom left. The bars on the right show armour (A), power (P) and offence (O). Each upgrade lights two more ticks.

In cockpit view, the bars move below the clock. At Desktop or a custom resolution, the cockpit fills the race view and the counters and messages sit between the portrait and mirror. Classic resolution reserves a separate area above the cockpit. Race messages use the game's existing localized text and artwork. The map key opens the race map with the same timer and a separately sized map view.

| HUD key | Default | Effect |
| --- | --- | --- |
| `Style` | `Classic` | Set to `Modern` for single-player races using the software renderer. Multiplayer, replays, and OpenGL/3dfx use the Classic HUD. |
| `Scale` | `100` | Enter a percentage from 75 to 150 for labels, driving instruments, the timer, messages, and the map. The layout fits the available space on smaller displays. |
| `SafeArea` | `3` | Inset the modern HUD and map by a percentage of the display area, from 0 to 15. |

These preferences are independent of race resolution, handling, and chase-camera settings. For cockpit driving, the original gauges remain part of the cockpit view.

## Chase camera

Select **Camera → Chase camera** or set `ChaseCamera` in `[General]`. The setting applies to your external driving view with either handling preset. Cockpit, replay and opponent views keep their original camera behavior.

| Preset | Rotation | Extra field of view at speed |
| --- | --- | --- |
| Classic (default) | Original | None |
| Modern | Quick spring response | Up to 6° |
| Cinematic | Slower spring response | Up to 10° |

The view starts widening at 8 m/s and reaches its maximum target at 40 m/s. Manual camera rotation bypasses the spring. These initial settings still need in-game playtesting.

Modern and Cinematic use the following settings in `[Camera]`. Classic ignores them.

| Key | Default | Effect |
| --- | --- | --- |
| `LookAhead` | `Normal` | Turns the view toward a corner when driving forward. Off, Low, Normal and High limit rotation to 0°, 5°, 10° and 15° respectively. |
| `Stabilize` | `1` | Dampens camera pitch over bumps. Set to 0 to follow the car's vertical movement directly. |
| `Orbit` | `1` | Move the right stick horizontally to circle the car. After release, the camera holds for 0.65 seconds and eases back. Set to 0 to disable. |
| `FixedFOV` | `0` | Set to 1 to disable speed-dependent widening. |

Orbit works with either handling preset. Assigning the right stick to steering suspends orbit without changing the saved preference. To restore orbit, switch steering back to the left stick in **Controller**.

## Vehicle physics

The **Handling** tab offers two experimental options under **Physics**. Both default to off and work independently with Classic or Modern steering. Set either key to `1` under `[General]` to enable it.

- `SuspensionDamping` softens rapid wheel compression over curbs and increases resistance as the suspension extends after landing. Spring stiffness and ride height stay the same.
- `CollisionResponse` adds a small, capped rebound to hard impacts with walls and other vehicles. It acts along the contact normal and can affect damage through the existing impulse calculation.

These changes apply to the player car in single-player. Either option runs the whole race simulation at the same fixed 50 Hz physics rate as Modern handling, overriding `PhysicsPerFrame`. Turn both off to restore your steering mode’s usual timing and forces. Multiplayer ignores both options. Settings live in the INI and require no save conversion.

## Modern handling

Use `--modern-handling` or set `ModernHandling = 1` under `[General]` to try the new steering in single-player races. Steering responds faster to short presses, returns to centre faster on release and retains full lock at low speed. Joystick steering uses a linear response.

Above 8 m/s, the steering limit decreases with speed to help the tyres maintain grip under acceleration.

Both settings below are multipliers. Restart Dethrace after editing the file to apply your changes. The startup log shows the loaded values.

- `SteeringSensitivity` controls how quickly the wheels respond to keyboard and joystick input, including countersteering. Try `1.25` for quicker turns or `0.75` for gentler inputs. Use a positive number.
- `SelfCentringSpeed` controls how quickly the wheels straighten when you release steering. Try `0.5` for a slower return or `0` to disable automatic centring.

The mode runs vehicle physics every 20 ms and takes precedence over `PhysicsPerFrame` in single-player. The game still polls inputs once per rendered frame, so very short taps can vary with frame timing.

### Controller support

Dethrace uses the first recognized gamepad. Use the D-pad or left stick to move through menus, the bottom face button to confirm, and the right face button to go back. Press Start (Menu or Options on some controllers) to open the pause menu or return from it. Menu prompts follow keyboard, mouse, or controller input and use the controller's button labels when available. Text entry still uses the keyboard. Use **Controller → Controller menu navigation** in the launcher or set `MenuNavigation = 0` to disable these shortcuts.

Enable Modern handling for single-player analog driving. You can connect or disconnect a gamepad during a race. Keyboard controls stay active and take priority for the same steering or pedal input.

The default driving mapping is shown below. In `[Controller]`, use `LeftX` or `RightX` for steering. Other actions accept `LeftTrigger`, `RightTrigger`, `South`, `East`, `West`, `North`, `LeftShoulder`, `RightShoulder`, `LeftStick` or `RightStick` (clicks), `Up`, `Down`, `Left`, `Right` (D-pad), `Back`, `Start` or `Guide`. Any action accepts `None`. Names are case-sensitive.

| Control | Action |
| --- | --- |
| Left stick | Steer |
| Right trigger (RT / R2) | Accelerate |
| Left trigger (LT / L2) | Brake, then reverse when stopped |
| Bottom face button (A / Cross) | Handbrake |
| Right face button (B / Circle) | Horn |
| Left face button (X / Square) | Shift down / disable traction control under throttle |
| Select / Back / View | Reset car (recovery) |
| Top face button (Y / Triangle) | Hold to repair or double-tap for auto-repair |
| D-pad up | Toggle map |
| D-pad down | Toggle rear-view mirror |
| D-pad right | Toggle cockpit view |
| Right stick left / right | In cockpit view, hold to look out either side window. Release to face forward. |
| Right stick click (R3) | Hold to look back, release to return to the previous view |

Cockpit side views work independently of chase orbit. Assigning the right stick to steering disables side views on that stick. Look back takes priority and works with all chase camera presets and in the cockpit, even with orbit disabled or the right stick assigned to steering. Change the binding in **Controller → Look back (hold)** or set `LookBack` in `[Controller]`.

Steering ignores the first 12.5% of stick travel and the triggers ignore about 3% of travel. The remaining range scales linearly to full input.

### Controller vibration

Use the launcher's **Vibration** tab to set independent strengths from 0 to 100. In `[Controller]`, `ImpactVibration` follows collisions, `TerrainVibration` follows rough surfaces under the wheels, and `TractionVibration` follows wheel slip. Each effect defaults to 0 (off).

Feedback requires a gamepad with rumble support and active controller input in a single-player race. It stops on pause, focus loss or disconnect, and stays off during replays and map view.

## Order of precedence for game directory detection:
1. Directory pointed to by DefaultGame
2. First game in the list if at least 1 game dir is specified
3. `--dir` command line argument
4. Current working directory (if `DATA/GENERAL.TXT` exists)
5. `SDL_GetPrefPath` directory
