# Tests, benchmarks and known issues

Version 1.00, tested on 27 December 2026 with the GOG version of BioShock Remastered (1.0.122872) on one PC: Radeon RX 9070 XT, 3840x2160 at 120 Hz, Windows 11. What was not tested is listed at the end.

The tests were run in the game itself. The mod has commands for that (see [BUILDING.txt](source/BUILDING.txt)): they load levels, move the camera the same way twice, press keys, move a test controller, count and time every picture, and take pictures to compare.

Four small changes came last: Weapon Sway, where a window opens, the place of the mod's page in the menu film, and closing with Alt+F4. Each was tested by itself, and the whole menu test and the ordinary starts were run again after the menu's change. The level check, the stress runs, the benchmarks and the long watch for shadows were done before them and not repeated.


Benchmarks
-------

3840x2160, no limit, no vertical sync, three places in each level, frames per second. "The game alone" is the game without the mod's work, at its own highest settings, with only the counting added.

| Level | The game alone | Mod, original look | Mod, its own settings | The same with DirectX 11 |
| --- | --- | --- | --- | --- |
| Medical Pavilion | 743 / 564 / 937 | 606 / 450 / 762 | 218 / 169 / 253 | 221 / 173 / 264 |
| Arcadia | 962 / 635 / 567 | 640 / 591 / 516 | 205 / 205 / 198 | 208 / 212 / 199 |
| Fort Frolic | 1000 / 832 / 1120 | 592 / 732 / 553 | 201 / 240 / 207 | 209 / 241 / 208 |
| Hephaestus | 556 / 661 / 549 | 790 / 702 / 482 | 279 / 239 / 205 | 273 / 233 / 209 |
| Apollo Square | 687 / 525 / 680 | 657 / 525 / 488 | 237 / 185 / 192 | 249 / 196 / 200 |
| Free of the game's 4 GB | 192 to 269 MB | 1,660 to 1,740 MB | 1,678 to 1,765 MB | 1,356 to 1,484 MB |
| Video memory used | 2.8 to 3.0 GB | 2.6 to 3.1 GB | 2.8 to 3.4 GB | 3.6 to 4.4 GB |

With the mod's own settings 99% of the pictures took 4.0 to 6.1 ms at these places.

The game alone ended with an error (out of memory) while it loaded a second level, so it was started again for each one. With the mod 18 levels were loaded in a row.

The mod's own settings cost frames because they do more: 4096 shadow maps with 16 samples for each edge, ambient occlusion, TAA with SMAA, 16-bit color and full size reflections. Restore the Original Look on the page Color gives most of them back.


What was tested
-------

| Test | Result |
| --- | --- |
| Level check: 15 levels, 10 places each, the same frozen view with the mod and with the original look | Passed. Nothing had gone dark, bright or missing in 150 pairs. The largest difference is 0.7% of a picture, from shadows and ambient occlusion |
| Stress, Vulkan, 12 minutes: 439 random settings, 115 places, 141 walks, 78 shots, 57 pauses, 18 level changes | Passed. No crash. Free memory went from 1,885 to about 1,610 MB in the first five levels and stayed there |
| Stress, DirectX 11, 6 minutes: 248 random settings, 54 places, 10 level changes | Passed after a fix. No crash, free memory level from the sixth level on |
| Everything on or at its highest at once, 27 options, at 4K and drawn at 8K (200%) | Passed. 8K: 36 and 39 fps, 5.8 GB of video memory, 1,875 MB of memory free |
| Display modes: fullscreen 4K 120 Hz, 1440p 120 Hz, 1080p 60 Hz; borderless whole, 21:9, 32:9, 4:3; windows of three sizes | Passed: window, screen mode and picture as asked |
| Another program in front, and minimized, in each display mode | Passed |
| 83 random switches between display modes, 0.7 to 2 s apart, then Alt+Tab | Passed after a fix: in the first 54, four windows opened off the middle. In the last 29 none did |
| Interface, menus and loading screens at 4:3, 16:10, 16:9, 21:9 and 32:9, interface at 70, 100 and 130% | Passed by pictures: at the edges, nothing stretched |
| Field of view 60, 90, 120, and 120 with another one for the weapon | Passed by pictures: nothing missing at the edges |
| Frame rate limit 30, 60, 117, and vertical sync | Passed: 30.0, 60.0, 117.0 and 120.0 fps, 99% of the pictures within 0.3 ms |
| Game speed, height and time of a jump, length of a walk from 30 to 195 fps | Passed: the same |
| 13 changed settings after a restart | Passed: all kept |
| Every page and every line of the mod's menu with the keyboard | Passed: 470 of 470 checks |
| The same with a controller | Passed: 466 of 466 checks |
| The same with the mouse: moving onto each line, arrows, sliders, clicks, back | Passed: 489 of 489 checks |
| Test controller (made in software): look speeds, curves, dead zones, triggers, A and B swapped, remapping and the pictures that follow, look centering | Passed: 42 of 42 checks, after the response curves and the A and B swap were fixed |
| Gyro of the test controller: 1.00 and 3.00, inverted, vertical share, four spaces, only while aiming (left trigger, zoomed in), slower when zoomed in | Passed. At 1.00 the view turns exactly as far as the controller |
| Vibration of the test controller | Passed: the game's own vibration for a shot arrives, at 100, 50 and 0% strength |
| Button pictures for Xbox, DualShock 4, DualSense and Switch | Passed by pictures |
| TAA against the same view drawn at 200%, standing, turning and moving | TAA is closer to it than SMAA or no anti-aliasing in every case but one, where it is even. No trails in films of a reloading weapon and of a fighting splicer |
| Vulkan against DirectX 11 | The same picture (mean difference 0.02 of 255) |
| No Vulkan, and a damaged Vulkan library | Passed: the game starts with DirectX 11 by itself |
| Update question: No, Never Show Again, Yes without a connection, a dead address | Passed. Nothing is changed when it does not work |
| Update files: damaged, cut off, another mod's, and one with files for other folders | Passed: refused, or only the mod's own files are taken |
| Installing 1.01 over 1.00 while the game runs | Passed: the next start is 1.01, settings kept |
| Save backups: seven quick saves | Passed: the newest five are kept |
| A save made before, loaded from the game's menu | Passed |
| Hitches: 30 places of a level one after the other in 25 s | Longest picture 27 ms in Apollo Square, 28 ms in Neptune's Bounty (median 4.6 and 4.5 ms). The driver's shader cache was filled |
| Switches for every effect | Seen working, in pictures or measured: bloom, depth of field, fog, indoor fog, light shafts, heat haze, eye adaptation, color tint, soft particles, motion blur, god rays, halo glow, lens flare, lens dirt, vignette, chromatic aberration, film grain, lens distortion, every slider of the page Color, head bob, weapon sway, camera shake, recoil, screen space reflections, ambient occlusion. The others are listed under "Not tested" |
| Shadows and flicker: 12.7 minutes watched by a program, 14 levels, 3 places each, standing, turning and moving, 233,495 pictures compared one with the next | Passed. About half as many dots flash as in the original look. Every place that stood out was looked at: fire, falling water, a strobing lamp and a moving room, all of them in the game itself. No shadow or wall flickers by itself |
| Camera switches, measured on the view itself | Head bob 4.6 units across and 3.0 up and down, 0.35 and 0 when off. Recoil 2.0 degrees, 0 when off. Shake 1.5 units, 0 when off. Weapon sway 32 pixels at 4K, 0 when off |
| Cutscene lock at a field of view of 110 | Passed with a scene faked by the test: 75 while the scene has the camera, 110 before and after |
| An ordinary start without any test commands, with the settings as they come | Passed: Vulkan, startup movies, main menu, an option changed, Alt+Enter, Exit. With the movies skipped the main menu is there after 7 seconds |
| The start after one where Vulkan never got to a picture | Passed: DirectX 11 by itself, Vulkan again at the next one |
| Alt+F4 and the X of the window | Passed with the window's own close message: the game ends cleanly in 0.14 s |
| Map, training text and radio messages | Passed by pictures at 16:9, the map and the training text at 21:9 too |


Found and fixed
-------

In the game:

- Every menu picture was kept twice and never given back, which filled the game's 4 GB. It crashed with "out of memory" while loading the next level.
- A change of the resolution left two pictures of the size of the screen behind each time.
- After a change of the resolution the game went on using pictures that were gone, and tinted a picture that was not there yet. Both could end the game.
- On 16:10 every menu, loading screen and the interface was squeezed by 10%. After a change from a wide shape to another one they stood in the old place.
- Wide screens lost the top and bottom of the view. The field of view is now measured across a 16:9 picture, whatever the screen.
- Camera animations (steps, swings, blows) ran at 60 steps a second and stuttered at higher frame rates.
- Small things, lights and effects disappeared early, and people changed to simpler models close by.
- Things far down a room had no shadow.
- A connected controller turned the mouse off.
- A container with something for the story could be searched again (the Scrounger tonic) and lose it.
- The game waited up to ten seconds for its launcher at every start.
- Alt+F4 and the X of the window did nothing.

In the mod, by these tests:

- With DirectX 11 the mod's passes did not run at all, because Windows exchanges the functions they are hooked to.
- With DirectX 11 and another window over the game, everything that was loaded piled up until the memory was full.
- Black shapes with the soft shadow edges in a few rooms of Fort Frolic.
- The three response curves for sticks were not used: every small move turned at full speed.
- The list of pages did not react to the mouse.
- The question about an update never came.
- After Reborn Options the counters for dollars and ADAM in the pause menu showed 0000, and two empty ones stood on the page Options.
- Windows opened off the middle of the screen after a full screen of another size.
- Weapon Sway changed next to nothing: the game never plays the animation it was made for. It now holds the hands still.
- The pointer jumped to the middle of the screen after some settings.
- A damaged Vulkan library stopped the start with a message of Windows.
- Ambient occlusion took 2.4 ms at 4K. It takes 0.95 now and looks the same.


Not fixed, and why
-------

- **Movies** are 1280 pixels wide files with compressed sound. They fill the screen in their own shape, with no more detail than they have.
- **Shadows** come only from the lamps the level makers chose, and from one side of a wall. The engine has no others. A lamp that flickers also makes its shadows flicker.
- **Light shafts and most fog** are flat pictures in the level, not light. They can be turned off, not turned into real light.
- **Mistakes in the levels and scripts** that players know of are still there: the curtains in Fort Frolic, the Hypnotize plasmid at Rapture Records, the photo of a Spider Splicer that does not count. They sit in the game's own scripts, which the mod does not change.
- **Reverb** that the first version of the game had with EAX is not in the remaster's sound engine.
- **Memory:** the game is a 32-bit program. It has 4 GB, whatever the PC has.


Not tested
-------

- **Real controllers.** All controller tests used a controller made in software. Vibration, gyro and pictures on a real DualSense, DualShock 4, Xbox or Switch controller were not tried.
- **Linux and the Steam Deck.** The steps in the README come from how Wine and Proton work, not from a test.
- **Other graphics cards** (GeForce, Arc, older Radeons), other versions of Windows and screens larger than 4K. 8K was only drawn, on a 4K screen.
- **Loading a real release.** There was none yet to load. The check, the question and the installing were tested each by itself.
- **These switches were not seen at work,** because the tests did not find a place or a moment where the game uses the effect: sun rays, sun glare, atmospheric effects, radial blur, gaussian blur, blood and water on the screen, idle animations.
- **Containers with something for the story.** The fix is in, but no such container was searched twice in a test.
- **Real cutscenes on ultrawide.** The lock was tested with a faked scene, and the start of the game was looked at in 21:9.
- **The whole game.** The levels were tested one by one for minutes each, not played from start to end.
- **The first minutes on a new PC,** when the graphics driver has not yet kept any shaders. Short stutters are to be expected then.
