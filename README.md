# BioShock Remastered Reborn

BioShock Remastered (GOG) on modern PCs: Vulkan through DXVK, 4K, 8K and ultrawide, any frame rate, a FOV slider up to 130, render scale, a new TAA, SMAA, sharper and softer shadows, ambient occlusion, one switch for every effect, ten new pages inside the game's own Options menu, support for almost every controller with button prompts to match and gyro aiming, backups of the last five saves, an update check that asks first, the textures, water and room echo the remaster got wrong or lost, and fixes for crashes, stutter and quests that could not be finished.

> [!WARNING]
> Claude was used to do a lot of this work.
>
> I just provide files and give it the vision.

The mod is `d3d11.dll`, which sits next to the game, plus the `BioShockReborn` folder (DXVK for Vulkan, the controller layouts and a few textures). None of the game's files is changed.


Screenshots
-------

In the game at 3840x2160 with the mod's own settings, shown here at half that size:

| | |
| --- | --- |
| ![Medical Pavilion](images/game-medical.jpg) | ![Neptune's Bounty](images/game-neptune.jpg) |
| ![Fort Frolic](images/game-frolic.jpg) | ![Arcadia](images/game-arcadia.jpg) |
| ![The tunnel to Neptune's Bounty](images/game-tunnel.jpg) | ![The waterfall in Arcadia](images/game-waterfall.jpg) |

The options and the question about an update: [Where the options are](#where-the-options-are).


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
- **Resolution and view:** any resolution up to 8K, ultrawide and super ultrawide, health and weapons at the screen's sides, aspect ratios from 4:3 to 32:9 on any screen. Fullscreen, borderless or windowed at any refresh rate. Field of view from 60 to 130 (the game's own is 100) with a separate one for the weapon, and a lock that keeps scenes as they were made.
- **Nothing is stretched:** the interface, menus, loading screens, the map, the hacking game, the shops, comics and movies keep their shape on 4:3, 5:4, 16:10, 16:9, 21:9 and 32:9.
- **Render scale** from 50 to 200%. Only the world is drawn larger or smaller. Text, menus and the HUD always have the screen's own resolution. Nothing uses FSR.
- **Anti-aliasing:** TAA (the default), SMAA or the game's FXAA. TAA follows the camera, people, moving things and the weapon, never touches the HUD, and takes SMAA for what it has not seen before. Sharpness can be set.
- **Shadows:** maps up to 8192 (the game's own: 1024), where every shadow gets more points, also small ones and those far away, soft edges with 16 samples, or edges that get softer the further a shadow is from what casts it, and shadows of things far down the room that had none.
- **Lighting:** ambient occlusion, sixteen bits for each color so that dark rooms and fog have no bands.
- **Reflections:** the game's own real time reflections stay, drawn at full size. Reflective Water is new and on. Screen space reflections are an addition and off as they come.
- **Textures:** things that had the wrong texture in the remaster, or none, have the right one again, out of the game's own files. What was lost was made anew from the remaster's own textures: walls, wallpaper, a ceiling, paper doors, the sign of the Fighting McDonagh's and more, and thirteen others have their colors of 2007 back. Nothing is upscaled.
- **Three looks to choose from,** with the option Textures on the page Image Quality:
    - **Reborn** (the default): the remaster with every repair and all the remade textures of this mod.
    - **Remaster:** the remaster's own textures. Things that wear the wrong one, or none, are only pointed to the right one in the game's own files. None of the remade textures are used.
    - **Original 2007:** the world as in the first game, with its textures, materials, models, characters, weapons, lamps and stored light. It is read out of your own copy of BioShock (2007), so that game has to be on the same PC. With another choice everything is as before, and your saved games go with all three. See [Good to know](#good-to-know).
- **Reflective water:** water mirrors the room around it, with the lamps and walls that are really there. The game shows the same fixed picture in all of it. The strength can be set.
- **Distance:** people and things keep their best models, small things, lights and effects are drawn further away, textures are loaded long before you see them, 16x texture filter.
- **One switch each:** bloom, depth of field, fog, indoor fog, atmospheric effects, light shafts, sun rays, heat haze, color tint, radial blur, gaussian blur, blood and water on the screen, soft particles, eye adaptation, motion blur, god rays, sun glare, halo glow, lens flare, lens dirt, vignette, chromatic aberration, film grain, lens distortion, color grading (brightness, contrast, gamma, saturation, vibrance, temperature), head bob, weapon sway, camera shake, recoil, idle animations. One button brings the original look back.
- **Any frame rate:** the game's speed, jumps and physics are the same from 30 to 195 fps (measured). Its camera animations ran at 60 steps a second and stuttered above that; now they move with every picture.
- **Controllers:** Xbox, PlayStation, Switch and most others through SDL 3, with their own button pictures in the game's style. Every button can be another one, and the pictures follow. Look speeds, response curves, dead zones, vibration strength, inverted look, A and B swapped, look centering slow, normal or off. The mouse keeps working next to a controller.
- **Gyro aiming** with DualSense, DualShock 4, Switch and every other controller SDL reads a gyro from: always, or only while aiming (left trigger held, or zoomed in). Player space, world space, local yaw or local roll. At 1.00 you turn exactly as far as the controller. It calibrates itself, or with Calibrate Now.
- **Sound follows Windows:** when another sound device is chosen while the game runs, its sound goes there too.
- **Room echo of 2007:** the remaster lost the echo of halls, tunnels and tiled rooms. It is back, with the numbers of the first game, and so is the balance: sounds around you are louder next to music and radio voices.
- **Film sound of 2007:** the remaster's movies have more strongly compressed sound than those of the first game. When BioShock (2007) is on the same PC, the mod plays the remaster's picture with that game's sound. See [Good to know](#good-to-know).
- **One set of options:** the game's own page Graphics Options and the mod's pages say the same. What you change in one is changed in the other, and Adjust Brightness works in every display mode.
- **The game's own settings files stay as they are:** what the mod changes in the game is not written into them, so without the mod the game starts as it did before.
- **Vertical sync** also works when the graphics driver is set not to wait for the screen: the mod waits for it then.
- **Startup:** an option skips the startup movies. The game no longer waits up to ten seconds for its launcher.
- **Backups of the last five saves,** in the folder `Save Backups` next to the game's saves.
- **Updates:** a few seconds after the start the mod looks at this page's releases. When there is a newer one, the main menu asks once, with both versions: Update Available (1.03 → 1.04). Yes loads the release, installs it and starts the game again, with every setting and save as it was. No asks again after the next start. Never Show Again turns the check off, until you turn it on again on the page Game, Sound, Updates. Nothing is ever loaded or installed without a Yes.


The three choices of the option Textures in the Medical Pavilion and Neptune's Bounty, from left to right: Remaster, Original 2007, Reborn. All of them are the remaster with this mod:

![Two places with the three choices. With Original 2007 the floor of the Medical Pavilion is the yellowish one of the first game with its loose stones, and the tunnel in Neptune's Bounty has light riveted metal and no plants behind the glass](images/looks.jpg)

The next two pictures go from left to right: the remaster, the original 2007 game, and Reborn. Their pictures of 2007 were taken in that game itself, at 4K and from the same spot.

The sign of the Medical Pavilion, cut out and enlarged:

![Three pictures of a snake of the sign: stairs on the edges in the remaster and in 2007, smooth with Reborn](images/edges.png)

The floor of the Medical Pavilion, cut out. The small stones of 2007 are back:

![Three pictures of the floor: hardly any small stones between the big ones in the remaster, many in 2007 and with Reborn](images/details.png)

**The Reborn textures are faithful to the artwork of the original 2007 game:** its colors, patterns and materials, at a quality that fits the remaster. They aren't copies. They were made anew for this mod, mostly from the remaster's own textures, and nothing from the 2007 game's files is included.

From left to right: the remaster, the texture of the original 2007 game, and Reborn. All three were taken in the remaster from the same spot in the same light, so only the textures are different. Dark ones are brightened, all three alike.

The floor show poster and a corner of the Fleet Hall in Fort Frolic, a stone wall in Olympus Heights and the paper doors of Arcadia:

![Three pictures each: the remaster, 2007 and Reborn. The poster is bright orange in 2007 and with Reborn, and pale in the remaster; the corner has herringbone in 2007 and with Reborn, and parts of other things in the remaster; the wall is light stone with golden rails and fans in 2007 and with Reborn, and dark and broken in the remaster; the doors are lit from behind in 2007 and with Reborn, and gray in the remaster](images/textures.png)

The wallpaper of Robertson's Tobaccoria in Fort Frolic, the ceiling of Andrew Ryan's office and the sign of the Fighting McDonagh's in Neptune's Bounty:

![Three pictures each: the remaster, 2007 and Reborn. The wallpaper is gray green with rows of drops in 2007 and with Reborn, and brown with a different pattern in the remaster; the ceiling is warm and flat in 2007 and with Reborn, and dull with some tiles sticking out in the remaster; the leaves around the sign shine like metal in 2007 and with Reborn, and are flat in the remaster](images/textures2.png)

The mod keeps the look of the game. Seen as a whole picture, the shadows are where they were and as dark as they were. Their edges are a little softer, and things far down a room have shadows, too.


Fixes
-------

- **Memory:** every menu picture the game loads was kept twice and never given back. In Medical Pavilion at 4K about 1,700 MB of the game's 4 GB are free now instead of 200, so it no longer runs out of memory when the next level is loaded.
- **Crashes on processors with more than four cores:** the known advice was to limit the game to four. That only made it less likely that two parts of the game get in each other's way at the same moment. The mod makes them wait for each other, and turns on Direct3D's own guard for this, which the game leaves off. So the game can use every core. (The test PC did not crash with or without this, so it was found in the game's code and not in a crash. If yours still does, please send `BioShockReborn.log`.)
- **Stutter in new areas:** the known advice was to lower Texture Detail. The mod loads textures in full from six times as far away, long before you see them, and there is free memory for that now. (The test PC did not stutter either way.)
- **Crashes** after a change of the resolution: the game went on using pictures it had already given back, and changed them while its other thread was still drawing.
- **Langford's safe (Arcadia)** and other containers with something for the story could be searched again with the Scrounger tonic, and lose it. They cannot be searched again now while such a thing is in them.
- **The curtain of the Fleet Hall (Fort Frolic)** closed for good after a ride with the bathysphere next to the one you came with, and Cohen's Masterpiece began again from nothing. It does not happen any more, and a save where it has happened is put right.
- **Silas Cobb (Fort Frolic, Rapture Records):** a Big Daddy under Hypnotize could stop the fight halfway and leave the doors locked. The fight goes on by itself now.
- **Spider Splicers (Neptune's Bounty):** the three for Peach Wilkins' photographs could be gone before you had them all. When too few are left, the missing ones come back after 15 seconds.
- **Splicers and Little Sisters:** in several levels the way to health stations, vents and water pointed to the wrong place. The links are right again, so that splicers can find the health stations, and the water when they are on fire.
- **Falling water** has its splash again in every level that lost it.
- **Brightness** in the game's own options did nothing on Windows 10 and 11, and could not be chosen at all in a window. It works now, in every display mode, films and menus included.
- **Linux:** a crash can leave a file called `core` next to the game, and then it does not start any more. The mod moves it away.
- **A connected controller** no longer turns the mouse off.
- **16:10 screens** squeezed every menu, loading screen and the interface by 10%, and wide screens lost the top and bottom of the view.
- **Stretched movies:** the startup movies were stretched over the whole of a wide screen. The endings and the story's movies were 10% too high on 16:10, and showed only their left part on 4:3 and 5:4.
- **Next to a loading screen** on a wide screen stood the place you had just left, with its interface. It is black now.
- **Fades to black, locks, the bathysphere and the weapon selection** darkened only the middle of a wide screen. They darken all of it now.
- **Alt+F4 and the X of the window** close the game. Without the mod they do nothing.
- **After a crash** the game starts without asking first whether all options should be reset. It keeps them.
- **Fullscreen no longer minimizes itself:** borderless is the default, so the desktop keeps its size and colors, and Alt+Tab works in every display mode.
- **Materials that did not use what was made for them** (with Reborn and with Remaster). It comes out of the remaster's own files:
    - Neptune's Bounty and five more levels: the stainless steel of the freezers.
    - Point Prometheus and the Proving Grounds: the broken black marble with the golden diamond, which was field stones. With Reborn it is as bright as in 2007, with Remaster it is the game's own darker picture.
    - Apollo Square: the dead cats, which had no texture at all. Theirs was in the files, but nothing pointed to it.
    - Loose pieces of wood, which wore the wrong part of a picture.
- **Lost textures, made anew** from the remaster's own ones (only with Reborn; with Remaster these things look as the remaster has them, except that the corners of the Fleet Hall and the stands of the fossils show a fitting part of their own picture instead of pieces of other things):
    - Fort Frolic: the rounded corners of the Fleet Hall have their herringbone again, and Robertson's Tobaccoria its gray green wallpaper. The floor show posters are bright orange again, and the man on them calls out to you.
    - Olympus Heights, Apollo Square and the Proving Grounds: light stone walls with cracks, brown dirt and golden rails, and a band of golden fans, shells and arches at the bottom.
    - Andrew Ryan's office: the star pattern of the ceiling in its warm wood, with all tiles lying flat, and the television.
    - Arcadia: the light behind the paper doors.
    - Neptune's Bounty: the sign of the Fighting McDonagh's with its glowing leaves.
    - Proving Grounds: the copper stands of the fossils.
    - Twelve more textures of walls, floors, ceilings and rubble that had become much darker or paler have the colors of 2007 again.
    - All of this reaches things that never move, too. In 1.02 some posters, stones, curved walls and pillars were left out.
- **The lamps of turrets** are dark until they see you, and go out when they are switched off or shot to pieces, as in 2007. In the remaster they are always lit.


Where the options are
-------

In the game: Options, then Reborn Options, in the main menu or the pause menu.

| Page | Options |
| --- | --- |
| Display | Display mode, resolution, refresh rate, aspect ratio, vertical sync, frame rate limit, renderer, performance display |
| Image Quality | Textures (Reborn, Remaster or Original 2007), render scale, anti-aliasing, TAA sharpness, sharpening, texture filtering, draw distance, best models, keep textures loaded, reflections, water ripples, reflective water and its strength, wrong textures, deep color |
| Shadows and Lighting | Shadow resolution, edges, softness, detailed far shadows, ambient occlusion, screen space reflections |
| Effects | Bloom, depth of field, fog, indoor fog, atmosphere, light shafts, sun rays, sun glare, heat haze, eye adaptation, color tint, radial and gaussian blur, blood on the screen, soft particles, motion blur, god rays |
| Lens and Film | Halo glow, lens flare, lens dirt, vignette, chromatic aberration, film grain, lens distortion |
| Color | Color grading, brightness, contrast, gamma, saturation, vibrance, temperature, restore the original look |
| Camera and Interface | Field of view, weapon field of view, cutscene lock, look centering, idle animations, head bob, weapon sway, camera shake, recoil, interface at the sides and its size |
| Controller | Button prompts, button layout, swap A and B, look speeds, response curve, dead zones, vibration, aim assist, raw mouse |
| Gyro Aiming | When, sensitivity, space, slower with a narrow view, smoothing, calibrate now |
| Game, Sound, Updates | Startup movies, quick start, save backups, smooth camera animations, room echo, film sound, look for updates |

| | |
| --- | --- |
| ![The page Reborn Options](images/menu-main.jpg) | ![The page Display](images/menu-display.jpg) |
| ![The page Image Quality](images/menu-image.jpg) | ![The page Shadows and Lighting](images/menu-light.jpg) |
| ![The page Effects](images/menu-effects.jpg) | ![The page Lens and Film](images/menu-lens.jpg) |
| ![The page Color](images/menu-color.jpg) | ![The page Camera and Interface](images/menu-camera.jpg) |
| ![The page Controller](images/menu-controller.jpg) | ![The page Gyro Aiming](images/menu-gyro.jpg) |
| ![The page Game, Sound, Updates](images/menu-game.jpg) | ![The question about an update](images/menu-update.jpg) |


Good to know
-------

- **Original 2007 and Film Sound of 2007** need the first BioShock on the same PC. Who owns the remaster on GOG or Steam usually has it too. The mod looks in the folders next to the remaster and where GOG and Steam have it installed. If it is somewhere else, write its folder into `BioShockReborn\BioShockReborn.ini`, under `[Sound]`: `originalGame=D:\Games\BioShock`. Nothing of that game is in the mod, and none of its files is changed. The sound of 2007 is compressed too, only much less.
- **A new choice under Textures needs a restart of the game.** When you leave the page Image Quality with another choice, the menu asks: Yes closes the game and starts it again with the new textures, No keeps the ones you had. Save first, because progress since your last save is lost. Fix Wrong Textures works the same way.
- **What Original 2007 leaves as it is in the remaster:** how the game plays (enemies, items, physics, controls), the menus and the HUD, the films and the sounds. Effects that start in the course of the game mostly look like 2007 too, but a few small ones exist only in one of the two games. The museum, the challenge rooms and the main menu are not in the first game and look as with Reborn. The mod's own picture options (shadows, anti-aliasing, reflections and the rest) keep working; for the plain picture press Restore the Original Look on the page Color, and answer No when it asks for a restart. With Yes the textures become the remaster's untouched ones.
- The movie files of the game are 1280 pixels wide. They fill the screen in their own shape, but have no more detail than that.
- The game has no eye adaptation, color grading, motion blur, god rays or sun glare of its own. Those are additions. They are off as they come, and the color values change nothing until you move them.
- Sun Rays are the rays that come down through the sea. You see them at the very start of the game, in the sea after the crash.
- The fog inside the rooms is very faint in the game itself. Most of the haze you see is light shafts.
- Shadows come from the lamps the level makers chose. The engine has no others, and the mod does not add any.
- The files of the levels stay as they are. The mod puts things right in memory while the game loads and plays them. What is known and not fixed is in [TESTS.md](TESTS.md).


Performance
-------

Radeon RX 9070 XT, 3840x2160, no limit, frames per second, the average of three places in each level. "The game alone" is the game at its own highest settings:

| Level | The game alone | Mod, original look | Mod, its own settings | The same with DirectX 11 |
| --- | --- | --- | --- | --- |
| Medical Pavilion | 748 | 736 | 241 | 239 |
| Arcadia | 721 | 590 | 194 | 199 |
| Fort Frolic | 984 | 502 | 191 | 193 |
| Hephaestus | 589 | 595 | 221 | 221 |
| Apollo Square | 631 | 562 | 200 | 200 |
| Free of the game's 4 GB | 192 to 269 MB | 1,483 to 1,700 MB | 1,483 to 1,700 MB | 1,313 to 1,422 MB |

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

- The list of what is wrong in the remaster comes from players: [PCGamingWiki](https://www.pcgamingwiki.com/wiki/BioShock_Remastered), [MulderLoad](https://github.com/Mulderland/MulderLoad) and the descriptions of PhantomThief06's [mods on Nexus](https://www.nexusmods.com/bioshock/mods/90). No file, texture or code of those mods is in this one. Everything here was made anew from the game's own files.
- [DXVK](https://github.com/doitsujin/dxvk) (zlib licence), [SDL 3](https://www.libsdl.org/) (zlib licence), [MinHook](https://github.com/TsudaKageyu/minhook) (BSD 2-clause), [SMAA](https://github.com/iryoku/smaa) (MIT), [GamepadMotionHelpers](https://github.com/JibbSmart/GamepadMotionHelpers) (MIT) and the controller layouts of [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) (zlib licence).

BioShock Remastered Reborn is released under the MIT licence. BioShock is © Take-Two Interactive Software and 2K.
