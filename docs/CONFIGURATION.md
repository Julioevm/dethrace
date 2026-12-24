# Configuration

Dethrace looks for a `dethrace.ini` file in the [system preferences directory](https://wiki.libsdl.org/SDL2/SDL_GetPrefPath):
| Platform | Example Path                                                                 |
|----------|----------------------------------------------------------------------|
| Windows  | `C:\Users\<NAME>\AppData\Roaming\dethrace\dethrace.ini`                |
| macOS    | `/Users/<NAME>/Library/Application Support/dethrace/dethrace.ini`      |
| Linux    | `/home/<NAME>/.local/share/dethrace/dethrace.ini`                      |


If this file is not present, dethrace will run with default configuration and attempt to discover the correct Carmageddon directory to use (see below).

## Example dethrace.ini file
```ini
[General]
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
SteeringSensitivity = 1.0
SelfCentringSpeed = 1.0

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

## Modern handling

Use `--modern-handling` or set `ModernHandling = 1` under `[General]` to try the new steering in single-player races. Steering responds faster to short presses, returns to centre faster on release and retains full lock at low speed. Joystick steering uses a linear response.

Above 8 m/s, the steering limit decreases with speed to help the tyres maintain grip under acceleration.

Both settings below are multipliers. Restart Dethrace after editing the file to apply your changes. The startup log shows the loaded values.

- `SteeringSensitivity` controls how quickly the wheels respond to keyboard and joystick input, including countersteering. Try `1.25` for quicker turns or `0.75` for gentler inputs. Use a positive number.
- `SelfCentringSpeed` controls how quickly the wheels straighten when you release steering. Try `0.5` for a slower return or `0` to disable automatic centring.

The mode runs vehicle physics every 20 ms and takes precedence over `PhysicsPerFrame` in single-player. The game still polls inputs once per rendered frame, so very short taps can vary with frame timing.

### Controller support

With modern handling enabled, SDL2 and SDL3 automatically use the first recognized gamepad for single-player driving. You can connect or disconnect it during a race. Keyboard controls stay active and take priority for the same steering or pedal input. Use the keyboard for menus.

| Control | Action |
| --- | --- |
| Left stick | Steer |
| Right trigger (RT / R2) | Accelerate |
| Left trigger (LT / L2) | Brake, then reverse when stopped |
| Bottom face button (A / Cross) | Handbrake |
| Right face button (B / Circle) | Horn |
| Left face button (X / Square) | Shift down / disable traction control under throttle |

Steering ignores the first 12.5% of stick travel and the triggers ignore about 3% of travel. The remaining range scales linearly to full input.

## Order of precedence for game directory detection:
1. Directory pointed to by DefaultGame
2. First game in the list if at least 1 game dir is specified
3. `--dir` command line argument
4. Current working directory (if `DATA/GENERAL.TXT` exists)
5. `SDL_GetPrefPath` directory
