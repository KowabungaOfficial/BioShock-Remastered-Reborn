# BioShock Remastered Reborn

BioShock Remastered (GOG) on modern PCs: Vulkan through DXVK, 4K, 8K and ultrawide, any frame rate, a FOV slider up to 120, render scale, a new TAA, SMAA, sharper and softer shadows, ambient occlusion, one switch for every effect, ten new pages inside the game's own Options menu, support for almost every controller with button prompts to match and gyro aiming, backups of the last five saves, an update check that asks first, and fixes for crashes and stutter.

> [!WARNING]
> Claude was used to do a lot of this work.
>
> I just provide files and give it the vision.

The mod is `d3d11.dll`, which sits next to the game, plus the `BioShockReborn` folder (DXVK for Vulkan and the controller layouts). None of the game's files is changed.


Installation
-------

1. Download the zip from the latest release on the [Releases](../../releases).
2. Copy `d3d11.dll` and the `BioShockReborn` folder to `Build\Final` in the game's folder, next to `BioshockHD.exe`.
3. Start the game as ever.

To uninstall, delete `d3d11.dll` and the `BioShockReborn` folder.

### Linux and Steam Deck

The mod is a `d3d11.dll` next to the game. Wine and Proton have a `d3d11.dll` of their own and use that one unless they are told otherwise:

- **Heroic:** the game's Settings, Advanced, Environment Variables: `WINEDLLOVERRIDES` with the value `d3d11=n,b`
- **Lutris:** Configure, Runner options, DLL overrides: `d3d11` with the value `n,b`
- **Steam** (as a non-Steam game with Proton): launch options `WINEDLLOVERRIDES="d3d11=n,b" %command%`
- **Wine alone:** `WINEDLLOVERRIDES="d3d11=n,b" wine BioshockHD.exe`

The mod brings its own DXVK, so the graphics driver has to have Vulkan 1.3. It was not tested on Linux yet.


Features
-------

- **Vulkan (DXVK):** on by default, with a switch to the game's own DirectX 11, which is also used by itself when there is no Vulkan 1.3 driver.
- **Resolution and view:** any resolution up to 8K, ultrawide and super ultrawide without stretching, health and weapons at the screen's sides, aspect ratios from 4:3 to 32:9 on any screen. Fullscreen, borderless or windowed at any refresh rate. Field of view from 60 to 120 with a separate one for the weapon, and a lock that keeps scenes as they were made.
- **Render scale** from 50 to 200%. Only the world is drawn larger or smaller. Text, menus and the HUD always have the screen's own resolution. Nothing uses FSR.
- **Anti-aliasing:** TAA (the default), SMAA or the game's FXAA. TAA follows the camera, people, moving things and the weapon, never touches the HUD, and takes SMAA for what it has not seen before. Sharpness can be set.
- **Shadows:** maps up to 8192 (the game's own: 1024), soft edges with 16 samples, or edges that get softer the further a shadow is from what casts it, and shadows of things far down the room that had none.
- **Lighting:** ambient occlusion and screen space reflections as an addition, reflections at full size, sixteen bits for each color so that dark rooms and fog have no bands.
- **Distance:** people and things keep their best models, small things, lights and effects are drawn further away, textures are loaded long before you see them, 16x texture filter.
- **One switch each:** bloom, depth of field, fog, indoor fog, atmospheric effects, light shafts, sun rays, sun glare, heat haze, eye adaptation, color tint, radial blur, gaussian blur, blood and water on the screen, soft particles, motion blur, god rays, halo glow, lens flare, lens dirt, vignette, chromatic aberration, film grain, lens distortion, color grading (brightness, contrast, gamma, saturation, vibrance, temperature), head bob, weapon sway, camera shake, recoil, idle animations. One button brings the original look back.
- **Any frame rate:** the game's speed, jumps and physics are the same from 30 to 195 fps (measured). Its camera animations ran at 60 steps a second and stuttered above that; now they move with every picture.
- **Controllers:** Xbox, PlayStation, Switch and most others through SDL 3, with their own button pictures in the game's style. Every button can be another one, and the pictures follow. Look speeds, response curves, dead zones, vibration strength, inverted look, A and B swapped, look centering slow, normal or off. The mouse keeps working next to a controller.
- **Gyro aiming** with DualSense, DualShock 4, Switch and every other controller SDL reads a gyro from: always, or only while aiming (left trigger held, or zoomed in). Player space, world space, local yaw or local roll. At 1.00 you turn exactly as far as the controller. It calibrates itself, or with Calibrate Now.
- **Startup:** an option skips the startup movies. The game no longer waits up to ten seconds for its launcher.
- **Backups of the last five saves,** in the folder `Save Backups` next to the game's saves.
- **Updates:** a few seconds after the start the mod looks at this page's releases. When there is a newer one, the main menu asks: Yes loads and installs it and starts the game again, No asks again next time, Never Show Again turns the check off. Nothing is ever loaded without a Yes.


The edge of a shadow on a table, and pipes at 4K, both cut out and enlarged:

![The edge of a shadow: jagged streaks in the original, smooth with the mod](images/shadows.png)

![Pipes: stairs on every edge in the original, smooth with the mod](images/edges.png)

The mod keeps the look of the game. Seen as a whole picture the shadows are where they were and as dark as they were: what changes is their edges, and the shadows far down a room.


Fixes
-------

- **Memory:** every menu picture the game loads was kept twice and never given back. In Medical Pavilion at 4K about 1,700 MB of the game's 4 GB are free now instead of 200, so it no longer runs out of memory when the next level is loaded.
- **Crashes** after a change of the resolution: the game went on using pictures it had already given back, and changed them while its other thread was still drawing.
- **Langford's safe** and other containers with something for the story could be searched again with the Scrounger tonic, which could swap the only copy for something else.
- **A connected controller** no longer turns the mouse off.
- **16:10 screens** squeezed every menu, loading screen and the interface by 10%, and wide screens lost the top and bottom of the view.
- **Alt+F4 and the X of the window** close the game. Without the mod they do nothing.
- **After a crash** the game starts without asking first whether all options should be reset. It keeps them.
- **Alt+Tab** works in every display mode, and borderless is the default, so the desktop keeps its size and colors.


Where the options are
-------

In the game: Options, then Reborn Options, in the main menu or the pause menu.

| Page | Options |
| --- | --- |
| Display | Display mode, resolution, refresh rate, aspect ratio, vertical sync, frame rate limit, renderer, performance display |
| Image Quality | Render scale, anti-aliasing, TAA sharpness, sharpening, texture filtering, draw distance, best models, keep textures loaded, reflections, water ripples, deep color |
| Shadows and Lighting | Shadow resolution, edges, softness, any distance, ambient occlusion, screen space reflections |
| Effects | Bloom, depth of field, fog, indoor fog, atmosphere, light shafts, sun rays, sun glare, heat haze, eye adaptation, color tint, radial and gaussian blur, blood on the screen, soft particles, motion blur, god rays |
| Lens and Film | Halo glow, lens flare, lens dirt, vignette, chromatic aberration, film grain, lens distortion |
| Color | Color grading, brightness, contrast, gamma, saturation, vibrance, temperature, restore the original look |
| Camera and Interface | Field of view, weapon field of view, cutscene lock, look centering, idle animations, head bob, weapon sway, camera shake, recoil, interface at the sides and its size |
| Controller | Button prompts, button layout, swap A and B, look speeds, response curve, dead zones, vibration, aim assist, raw mouse |
| Gyro Aiming | When, sensitivity, space, slower with a narrow view, smoothing, calibrate now |
| Game and Updates | Startup movies, quick start, save backups, smooth camera animations, look for updates |


Good to know
-------

- The movie files of the game are 1280 pixels wide. They fill the screen in their own shape, but have no more detail than that.
- The game has no eye adaptation, color grading, motion blur or god rays of its own. Those are additions and off as they come.
- The fog inside the rooms is very faint in the game itself. Most of the haze you see is light shafts.
- Shadows come from the lamps the level makers chose. The engine has no others, and the mod does not add any.
- Shadows, textures and scripts of the levels themselves are as they were made. What is known and not fixed is in [TESTS.md](TESTS.md).


Performance
-------

Radeon RX 9070 XT, 3840x2160, no limit, frames per second, the average of three places in each level. "The game alone" is the game at its own highest settings:

| Level | The game alone | Mod, original look | Mod, its own settings | The same with DirectX 11 |
| --- | --- | --- | --- | --- |
| Medical Pavilion | 748 | 606 | 213 | 219 |
| Arcadia | 721 | 582 | 203 | 206 |
| Fort Frolic | 984 | 626 | 216 | 219 |
| Hephaestus | 589 | 658 | 241 | 238 |
| Apollo Square | 631 | 557 | 205 | 215 |
| Free of the game's 4 GB | 192 to 269 MB | 1,660 to 1,740 MB | 1,678 to 1,765 MB | 1,356 to 1,484 MB |

The mod's own settings cost frames because they draw more: larger and softer shadows, ambient occlusion, TAA and SMAA, full size reflections. Restore the Original Look on the page Color takes most of that back. The free memory is there with any settings: running out of it is what the game crashes from.

All tests and numbers: [TESTS.md](TESTS.md).


Building
-------

See [source/BUILDING.txt](source/BUILDING.txt). In short, with MinGW-w64 (`i686-w64-mingw32-g++`):

```
cd source
./get-deps.sh
./build.sh
```


Credits
-------

- [DXVK](https://github.com/doitsujin/dxvk) (zlib licence), [SDL 3](https://www.libsdl.org/) (zlib licence), [MinHook](https://github.com/TsudaKageyu/minhook) (BSD 2-clause), [SMAA](https://github.com/iryoku/smaa) (MIT), [GamepadMotionHelpers](https://github.com/JibbSmart/GamepadMotionHelpers) (MIT) and the controller layouts of [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) (zlib licence).

BioShock Remastered Reborn is released under the MIT licence. BioShock is © Take-Two Interactive Software and 2K.
