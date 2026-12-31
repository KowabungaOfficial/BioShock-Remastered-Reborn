# Tests, benchmarks and known issues

Version 1.04, tested on 30 and 31 December 2026 (what is new in 1.03 and 1.04), 29 December 2026 (what is new in 1.01 and 1.02) and 27 December 2026 (everything else, with version 1.00) with the GOG version of BioShock Remastered (1.0.122872) on one PC: Radeon RX 9070 XT, 3840x2160 at 120 Hz, Windows 11. What was not tested is listed at the end.

The tests were run in the game itself. The mod has commands for that (see [BUILDING.txt](source/BUILDING.txt)): they load levels, move the camera the same way twice, press keys, move a test controller, count and time every picture, and take pictures to compare.

Four small changes came last in 1.00: Weapon Sway, where a window opens, the place of the mod's page in the menu film, and closing with Alt+F4. Each was tested by itself, and the whole menu test and the ordinary starts were run again after the menu's change. The level check, the stress runs and the long watch for shadows were done before them and not repeated.


New in 1.04
-------

The option Textures with its three choices: Reborn, Remaster and Original 2007. Remaster points things with a wrong texture or none to the right one in the game's own files, and uses none of the textures made for this mod. The tests with Original 2007 used the GOG version of BioShock (2007), which lay next to the remaster.

| Test | Result |
| --- | --- |
| Original 2007 next to the first game itself: six places in four levels (Medical Pavilion, Neptune's Bounty, Fort Frolic, Arcadia), the camera at the same spot in both games | Passed by pictures: the same walls, floors, things, plants, posters, lamps, light and mist. What differs is the picture itself, which is drawn with the mod's settings |
| All 14 levels in Original 2007, 24 pictures each at six places, next to the same views with Reborn | Passed by pictures: nothing black, missing or without its texture. Walls, floors and ceilings that go together: more than 99 of 100 in every level that was counted |
| Changing the choice: the question about the restart, in the main menu and in a level | Passed. No keeps the textures, and so does going back. Yes starts the game again with the new ones |
| All six ways to change it, one after the other in the pause menu: Reborn, Original 2007, Remaster, Reborn, Remaster, Original 2007, Reborn. After each restart the quick save of the choice before was loaded and saved again, and a second level loaded | Passed: no crash. Measured in two places, two pictures of the same choice differ by less than 0.4 of 255 whichever choice came before, so nothing of the old one stays behind |
| Saved games: saved with each choice and loaded with each other one, in the Medical Pavilion | Passed by pictures, and by reading the files: what a game saved with Original 2007 says about lamps and shapes is what the remaster says, and it names nothing of the first game |
| Saved with Original 2007, loaded with Reborn, loaded with Original 2007 again, in twelve levels | Passed: no crash |
| Loading a level with Original 2007 | 6 to 10 seconds in 15 levels, the first one 12. Medical Pavilion, the same way with both: 9.0 seconds, 7.7 with Reborn. A quick load: 7.5 seconds, 6.1 with Reborn |
| Memory with Original 2007: 15 levels one after the other, with a quick save in each | Passed: never less than 1,648 MB free |
| Memory with the same level loaded again and again | Grows by a few MB with each loading, with Reborn as well (about 6 MB with Original 2007, 3 MB with Reborn). Not enough to matter in a long evening: 1,759 MB were still free after 11 loadings |
| Stress, Vulkan: random settings, choices of Textures, places, walks, shots, level changes, quick saves and quick loads | Passed: 10 minutes, no crash. 283 settings, 66 places, 79 walks, 34 shots, 29 pauses, 16 levels, 19 changes of the weapon, 15 saves, never less than 1,229 MB of memory free |
| Twelve levels one after the other right after that, without closing the game: 29 quick saves and 36 quick loads, each with another choice | Passed: no crash, 1,075 MB of memory free at the end |
| Remaster next to the untouched remaster and to Reborn, nine things in six levels | Passed by pictures. The dead cats, the freezer steel, the black marble, the corners of the Fleet Hall and the stands of the fossils get what is in the game's own files. The tavern sign, the floor show poster, the wallpaper and the television are as in the untouched remaster. |
| Remaster and Reborn changed back and forth while the black marble is in view | Passed by pictures: each time the right one |
| Hands, wrench and pistol with Original 2007 | Passed by pictures: they are the first game's. The other weapons were not looked at one by one |
| The option in the menu, clicked through all three choices in the pause menu | Passed: each shows its own text, and the choice is kept in the settings |
| Without the first game on the PC | Passed: the menu says that the first game was not found, and the game looks as with Reborn. (Tested by telling the mod that it isn't there) |
| Settings of 1.03 with Remake Lost Textures off | Passed: Textures is Remaster. With Remake Lost Textures on, which was the default, it is Reborn |

Characters and shine, 31 December, with the finished build of 1.04 or one that differs from it only in the commands for tests:

| Test | Result |
| --- | --- |
| The people of twelve levels, living and dead, up to 27 in each, photographed from two or four sides, with Reborn and with Original 2007 | Passed by pictures: nobody without a skin, with the wrong one or with holes. In Olympus Heights the camera looked at the ceiling at first, so its people were taken again |
| Seams of the skins, Reborn and Remaster: the bodies as the graphics card gets them, and the color on both sides of every seam, for eight bodies with all their skins | Passed: the seams lie along the edges of the clothes. None can be seen on the elbows, arms or necks of the women, and the light on both sides of a seam is the same. The skins are the remaster's own, the mod changes none of them |
| Seams of the skins, Original 2007 | Two women's bodies were measured. The first game's own skins have a few seams, for example along Baby Jane's sleeves and sides. They are left as they are |
| Shine of the characters | With Reborn exactly the remaster's: the same materials and values. With Original 2007 it is the first game's, whose dresses shine more |
| Five dead bodies of the Medical Pavilion and Fort Frolic with Original 2007 next to the first game itself | Passed by pictures: the same skins and a similar shine. The angle was not the same in both games, so this was only judged by eye |
| Shine of everything that Reborn gives another texture or color, worked out from the materials and textures of the remaster, Reborn and 2007 | Nine were shinier than in the remaster without a reason, above all the walls and pillars of the laboratories in Point Prometheus, and one was too dull. All ten are corrected (below) |
| The untouched remaster next to Reborn: twelve places in each of 15 levels, and up to ten views of each changed texture, 469 pairs of pictures in all | Passed: no wrong and no missing texture, nothing shinier than in the remaster but what is named below, only the changes that Reborn makes on purpose. Lamps, mist and water move and are never quite the same. Four levels were taken again, because the light or the camera was not the same in both pictures |

Found and fixed with these tests:

- **A rare crash when a saved game or a level was loaded.** The mod kept using the lamp of a turret from the level before, when the new level happened to lie at the same place in memory. It was in 1.03 too and could happen with every choice of Textures. It is very likely also the crash that an earlier build of 1.04 had once in a stress run. After the fix: 17 times another level and then a quick load, 30 levels loaded in one go and a stress run of four minutes with eight levels and six saves, all without a crash.
- **Too much shine with Reborn:** the walls and pillars of the laboratories, the damaged plaster of the Farmer's Market, the curved stone walls, the wallpaper, the freezer steel, the television, the rounded corners of the Fleet Hall and the stands of the fossils shine as much as in the remaster now or as in 2007. The gray concrete blocks had lost half of their shine and have it back. The sign of the Fighting McDonagh's and the black marble shine as in 2007, on purpose.

The tests in this list changed the choice while the game ran, which the menu does not allow any more: it always restarts the game. That is easier on the game than what was tested.

Last of all the option moved to the top of the page Image Quality, and Remaster was changed so that it uses none of the remade textures. After that the menu, all three choices in several levels and a stress run of four minutes were tested again: no crash, no error of the engine. The long tests above were not repeated. Then came the restart, tested as the list says. At the very end the settings Fix Wrong Textures and Restore the Original Look went out: the fixes are always on now. The menu, the restart, the start with the settings of 1.03 and a stress run of two minutes with four levels were tested once more: no crash.

Found and fixed before the release: the first way of saving with Original 2007 left a broken saved game, and the lists of a level could name textures that were gone, which crashed the game while saving. Both are why the tests above save so often.

The menu's other pages, the controllers, DirectX 11 and the update are as in 1.02 and 1.03 and were not tested again.


New in 1.03
-------

| Test | Result |
| --- | --- |
| The remade textures (poster, corner of the Fleet Hall, stand of the fossils, paper doors, wallpaper, stone wall, wooden ceiling, tavern sign): the same frozen view with the texture of 2007, with the remaster's and with the new one, each level loaded anew for it | Passed by pictures: 15 views, same place and light. Measured in the game, the colors of wallpaper and corner are within 3 of 255 of those of 2007, the stone wall within 5, its golden band equal. The poster and the paper doors are a little brighter |
| The repairs on things that never move, which 1.02 left out: posters, rubble, curved walls, pillars in the laboratories | Passed by pictures in 22 places |
| Programs of the graphics card that are missing for the new textures | None, in every level loaded |
| Five levels one after the other, three times | Passed: 1,654, 1,623 and 1,616 MB of memory free after each round |
| Stress with 1.03, Vulkan: random settings, places, walks, shots and level changes | Passed with the finished file: 8 minutes, no crash and no error of the engine. 350 settings, 89 places, 86 walks, 58 shots, 34 pauses, 14 levels, 33 changes of the weapon, never less than 1,332 MB of memory free |
| Fix Wrong Textures and Remake Lost Textures (settings of 1.03; since 1.04 the fixes are always on), off and on | Passed by pictures: walls and wallpaper change at once, things that never move (posters, the corner of the Fleet Hall) after the next loading. The help text says so now, the only change after the tests |

The menu, the controllers, DirectX 11, the update and the saves are as in 1.02 and were not tested again.


New in 1.02
-------

| Test | Result |
| --- | --- |
| The whole way of an update: the question on the main menu, Yes, a ZIP loaded from GitHub, installed, the game started again | Passed. It took three seconds from Yes to the new start. The library was the one from the ZIP, and the settings file was the same as before. The ZIP was that of this page's main branch (1.01), because there was no release to load yet |
| The same question answered with No, and with Never Show Again | Passed. No: gone, the check stays on. Never Show Again: Look for Updates is off on the page Game, Sound, Updates, and can be turned on again there. In the options the question waits until the main menu is back |
| Loading screens of six levels, the interface, the pause menu and an options page at 4:3, 5:4, 16:10, 16:9, 21:9 and 32:9 | Passed by pictures: nothing stretched. Beside the loading screen stood the place one had left, with its interface: fixed, it is black now |
| Twenty screens at 4:3, 16:10, 16:9, 21:9 and 32:9: map, hacking, U-Invent, gene bank, shops, bathysphere, lock, manual, controls, comics, story movies and an ending | Passed, measured. Two mistakes of the game were found and fixed: on 16:10 the endings and Would You Kindly were 10% too high, on 4:3 they showed only their left part. Seen again after that at 4:3, 5:4, 16:10 and 16:9 |
| Startup movies at 21:9 and 4:3 | At first they were stretched over the whole picture on wide screens. Fixed, and seen again at 4:3, 16:10, 21:9 and 32:9: their own shape, with black bars |
| Fades, the combination lock, the bathysphere, the weapon selection and the weapon wheel at 32:9 and 16:9 | Passed by pictures after a fix: they covered or darkened only the middle, and the wheel was pulled to the left |
| The game's own page Graphics Options: every line changed and applied, and changed back in the same way | Passed after a fix: vertical sync, anti-aliasing, distortion, reflections, ripples, the texture filter and the window went back to their old value or did nothing with 1.01. Now the mod's settings follow. Another size and a window were asked for and not confirmed: after 15 seconds the picture was as before |
| Adjust Brightness from the options and before a new game, in borderless | Passed after a fix: the button was gray. The value is still there after a new start |
| The game's own settings file after starts, level changes and Apply | The lines the mod uses hold what they held before |
| Vertical sync | Passed after a fix: this PC's driver does not wait for the screen, 239 pictures a second came on a screen of 120 Hz. With the mod's own waiting it was 120.0 |
| Fullscreen at 2560x1440 on a 4K screen, twice another program in front | Passed: the same size and mode as before |
| Backups of saves, with made-up saves in a folder of their own | Passed: five are kept, an empty one is left out, and one made just before the end is backed up at the next start |
| The size of each shadow's own map in the Medical Pavilion | At Shadow Resolution 1024 the largest had 936 points, at 4096 up to 4,088, at 8192 up to 5,944. With this change taken out, as in 1.01, the largest had 600 at 4096 |
| Every switch of the page Effects, on and off in the same frozen moment | Passed by pictures: the ones that had not been seen at work before are radial blur (a boost of speed), gaussian blur (double vision), color tint (sepia and gray), depth of field, blood on the screen and sun rays (the sea after the crash). Two of them had never worked before and were fixed: Atmospheric Effects and Blood and Water on the Screen. A third, Sun Glare, switched something the game does not have; it is a real effect now, an addition and off as it comes |
| Idle Animations: the game's own choice asked 400 times for the wrench | On: 264 times the calm animation, 136 times another one. Off: 400 times the calm one |
| 15 levels, 24 places each, looking for things the graphics card has no program for | Passed after two fixes. The freezer steel of 1.01 had none and got no light from lamps. The black marble, taken out of 1.01 for the same reason, is back |
| Changing the level again and again, with pictures taken while loading | It crashed twice in about 90 changes, both times by a mistake of 1.01 (see "Found and fixed"). After the fix: 50 changes in four starts, no crash and no error of the engine |
| The same 15 levels in one go | Passed with the finished file: 2,068 MB of memory free in the first level, 1,201 MB in the last. A run with an earlier file went on with three levels three times more: 1,225, 1,209 and 1,193 MB in the Medical Pavilion. Each new level keeps a little, levels seen before do not. The game without the mod had 192 MB free in that level |
| Another sound device chosen in Windows | The mod notices it and sets the game's sound to it, and the sound goes on. The test PC has only one, so it could only be set to the same one again |
| Stress with 1.02, Vulkan: random settings, places, walks, shots and level changes | Passed with the finished file: 10 minutes, no crash and no error of the engine. 428 settings, 99 places, 120 walks, 67 shots, 68 pauses, 14 levels, 55 changes of the weapon, 1,376 MB of memory free at the end. The run before it, with the file before the last one, crashed after three and a half minutes while a level was loaded (the black sides, see "Found and fixed") |
| The same with DirectX 11 | Passed with the finished file: 6 minutes, no crash and no error of the engine. 265 settings, 75 places, 80 walks, 45 shots, 27 pauses, 9 levels, 29 changes of the weapon. 731 MB of memory were free at the end, after the next test, which had taken almost 400 MB with DirectX 11 |
| Two parts of a program meeting in Direct3D, forced: one minute of copies into a texture as fast as the processor can, while the game draws and nobody waits for the other | Passed with Vulkan (19.5 million copies, 5,943 pictures) and DirectX 11 (12.7 million). Without the guard the game crashed in less than a tenth of a second with Vulkan (not tried with DirectX 11) |
| Menu: every page and line of it with the keyboard, a controller and the mouse | Passed with the finished file: 493 checks with the keyboard, 513 with the mouse, 489 with the test controller, none failed |


New in 1.01
-------

| Test | Result |
| --- | --- |
| Every core in use, and one thread of the game after the other stopped at any moment for up to 4 ms (what Windows may do to a game on a busy PC, only far more often): 15 minutes in three levels, 422,888 stops | Passed. No crash and no error of the engine. 53 times two parts of the game wanted the sound at the same moment, and the mod made one of them wait. But 7 minutes and 197,736 stops without this fix did not crash either, so the known crash was never seen on this PC. The fix is for what the game's code allows to happen |
| Langford's safe, opened by the test and searched again as with the Scrounger tonic | Passed. The game would search it again, the mod does not let it, and what is needed is still in it |
| Silas Cobb: a splicer of his that never comes, and Cobb dead with the doors still locked | Passed after a fix: the doors did not open in the first try |
| The curtain of the Fleet Hall: a ride with the wrong bathysphere, and a save where it had happened | Passed |
| Spider Splicers: one photographed, the one in the window and the one in the hotel gone | Passed after a fix: after 15 seconds the first of them was back in the halls, alive and walking, and 15 seconds later the other one |
| Echo of the rooms, recorded in the game | Passed. In the hall of the Medical Pavilion the sounds are 1.7 times as loud next to the direct sound, as in the game of 2007. The echo of a cathedral dies away as it should. Nothing is cut off |
| Film sound of 2007: two films put together by the mod in the game and taken apart again, one played | Passed. The picture is the remaster's, and all five sound tracks are the same as in the game of 2007, bit for bit |
| Brightness, contrast and gamma of the game's options, in a window | Passed: the picture gets darker and brighter. In the middle, where the game starts, the mod leaves this step out |
| Reflective Water in the Medical Pavilion, Neptune's Bounty and Arcadia | Passed by pictures, after its colors were wrong at first |
| Textures: the same view with and without each change, compared dot by dot | Passed by pictures after a fix (rubble had holes at first). Seen to be right: the freezer steel and the paper doors of Arcadia (both small changes), the tavern's sign, Ryan's television, the dead cats, the corners of the Fleet Hall, the fossils' stands, the loose wood, and all sixteen colors. Other repairs were taken out again before the release, because the game did not need them, nothing changed on the screen, or they were wrong (black marble that came out as plain black) |
| 40 places of a freshly loaded level one after the other, 80 in all | Farmer's Market: one picture took 21 ms, all others less than 20. Apollo Square: none over 20 ms. With Keep Textures Loaded off it was the same, so the known stutter was not seen on this PC |
| Health stations, vents and water for splicers and Little Sisters, and the splash of falling water | The links are set right when a level is loaded, as the log says (in the Medical Pavilion 5 stations, 1 vent and 56 ways in water, in Fort Frolic 11, 5 and 19). No splicer was watched while he used one, and the splashes were not compared |
| Lamps of turrets | Passed by pictures after two fixes: ten turrets that had not seen anybody were dark in 16 pictures of 16, and lit in 24 of 24 without the mod's lamp. The lamp of one that shoots is lit. A quick save and load in between works |
| Stress with 1.01, Vulkan: 8, 5 and 6 minutes of random settings, places, walks, shots and level changes, the last with the finished file | Passed. No crash and no error of the engine. 884 settings, 211 places, 154 shots, 25 levels, never less than 1,490 MB of memory free |
| The same three levels one after the other, five times | Passed: 1,770 MB free at first, 1,712, 1,712, 1,706 and 1,706 MB after that |
| The mod's own work for all of this | 0.003 ms a picture, and 5 to 50 ms once while a level is loaded |
| Menu: every page and line of it with the keyboard, a controller and the mouse | Passed: 498 checks with the keyboard, 518 with the mouse, 494 with the test controller, none failed |

Benchmarks
-------

The mod's numbers were made with 1.02, the game's alone with 1.00, both with the game's own field of view of 100. (The numbers of 1.00 for the mod were made with a field of view of 75, so they were made again.) They were made with the file before the last one. The last one only adds the guard against two threads meeting, and with and without it one place gave the same: 231 and 231 frames a second with the mod's settings, 678 and 682 with its additions off, 227 and 228 with DirectX 11. Reflective Water takes about 0.05 ms of the graphics card for each picture (measured at one place in Neptune's Bounty).

3840x2160, no limit, no vertical sync, three places in each level, frames per second. "The game alone" is the game without the mod's work, at its own highest settings, with only the counting added.

| Level | The game alone | Mod, its additions off | Mod, its own settings | The same with DirectX 11 |
| --- | --- | --- | --- | --- |
| Medical Pavilion | 743 / 564 / 937 | 678 / 761 / 769 | 226 / 248 / 249 | 221 / 251 / 244 |
| Arcadia | 962 / 635 / 567 | 590 / 554 / 625 | 199 / 196 / 188 | 203 / 203 / 190 |
| Fort Frolic | 1000 / 832 / 1120 | 552 / 416 / 539 | 194 / 176 / 203 | 200 / 180 / 199 |
| Hephaestus | 556 / 661 / 549 | 696 / 707 / 383 | 237 / 241 / 187 | 235 / 235 / 191 |
| Apollo Square | 687 / 525 / 680 | 736 / 522 / 428 | 234 / 192 / 174 | 230 / 200 / 170 |
| Free of the game's 4 GB | 192 to 269 MB | 1,483 to 1,700 MB | 1,483 to 1,700 MB | 1,313 to 1,422 MB |
| Video memory used | 2.8 to 3.0 GB | 2.3 to 3.2 GB | 2.3 to 3.2 GB | 3.6 to 4.0 GB |

With the mod's own settings 99% of the pictures took 4.2 to 6.7 ms at these places.

The game alone ended with an error (out of memory) while it loaded a second level, so it was started again for each one. With the mod 18 levels were loaded in a row.

The mod's own settings cost frames because they do more: 4096 shadow maps with 16 samples for each edge, ambient occlusion, TAA with SMAA, 16-bit color and full size reflections. Switching these off gives most of them back.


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
- The startup movies were stretched over the whole of a wide screen. The endings and the story's movies were too high on 16:10, and cut off on 4:3 and 5:4.
- Beside the loading screen on wide screens stood the last picture of the level before.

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
- Atmospheric Effects and Blood and Water on the Screen did nothing: the mod looked at the wrong part of each effect. Sun Glare did nothing either, because the game has none.
- The freezer steel of 1.01 was not lit by lamps: the game has no shader for the way it was put together.
- **The field of view was 75 as it came.** The game's own is 100, so the picture looked zoomed in. It is 100 now. Who has 75 in the settings of 1.00 or 1.01 gets 100 with the update, and can go back to 75.
- **A higher Shadow Resolution changed little:** each shadow's own part of the map stayed nearly as small as before.
- "Shadows at Any Distance" and "Invert Mouse" were lines in the menu without any effect. The first is now "Detailed Far Shadows" and does what it says. The second is gone, as the game's own Customize Controls has it. All other lines were checked against the code.
- Most lines of the game's own Graphics Options had no effect with the mod, and Adjust Brightness was gray.
- Some of the mod's values were written into the game's own settings file and would have stayed there without the mod.
- Vertical sync did nothing with a graphics driver that does not wait for the screen.
- The weapon wheel for controllers was pulled to the left side of wide screens.
- After a quick move of the mouse the line next to the one under it could stay chosen, and a quick click into a slider did nothing now and then.
- A save made in the last three seconds before the game was closed got no backup.
- **The black sides next to a loading screen could crash the game.** They came with 1.02, and this was found and fixed before it was released. The game draws its loading screens in one thread and loads textures in another, with a lock around both. The mod drew the black sides without that lock, and once in all the tests both wrote to the same place at the same moment. Now the mod takes the lock whenever it draws. Direct3D also has a guard of its own against this, which the game leaves off. It is on now.
- **1.01 could crash after a change of the level.** It takes care of the list of everything in a level when that list grows, so that no other part of the game reads the old one. When the level ended, it went on taking the same place in memory for the list, and whatever the game put there next was copied wrongly when it grew. Two crashes in about 90 changes of the level led to it. Now it forgets the list with the level. In 12 changes of the level it was counted: three times something else grew at the old place, and nothing went wrong.
- Two more things the mod remembers (the dark lamp of turrets, the list of tasks) are looked at again before they are used, as they can be gone with their level.


Not fixed, and why
-------

- **Wrong textures that stay wrong.** Some of the known ones were looked at and left alone, because putting back what they should have changed nothing one could see, or took the shine away: the pillars, a floor border and the signs of the Medical Pavilion, suitcases, the poster "Evolution in a Bottle", and the glow of the tram, the consoles in Hephaestus, the electric buckshot and the splicers' flashlights.
- **Movies** are 1280 pixels wide. They fill the screen in their own shape, with no more detail than they have. Their better sound of 2007 needs that game on the same PC, and it is compressed as well: 94 to 184 kbit a second instead of 71 to 139.
- **Shadows** come only from the lamps the level makers chose, and from one side of a wall. The engine has no others. A lamp that flickers also makes its shadows flicker.
- **Light shafts and most fog** are flat pictures in the level, not light. They can be turned off, not turned into real light.
- **Memory:** the game is a 32-bit program. It has 4 GB, whatever the PC has.


Not tested
-------

- **Real controllers.** All controller tests used a controller made in software. Vibration, gyro and pictures on a real DualSense, DualShock 4, Xbox or Switch controller were not tried.
- **Linux and the Steam Deck.** The steps in the README come from how Wine and Proton work, not from a test.
- **Other graphics cards** (GeForce, Arc, older Radeons), other versions of Windows and screens larger than 4K. 8K was only drawn, on a 4K screen.
- **The file `core`** of a crash on Linux. The mod moves it away, but this was not tried there.
- **Loading a real release.** There was none yet to load. Everything from the question to the new start was tested with the ZIP of the main branch, and the check with the list of releases, which was empty.
- **Two sound devices.** The test PC has one.
- **Sun Glare and Atmospheric Effects** were looked at in a few places only.
- **Real cutscenes on ultrawide.** The lock was tested with a faked scene, and the start of the game was looked at in 21:9.
- **Original 2007 with other editions of the first game** (Steam, the disc version, other languages). They have the same files under the same names, but only the GOG version was there to try. The museum, the challenge rooms and the main menu have nothing in the first game and look as with Reborn.
- **The whole game.** The levels were tested one by one for minutes each, not played from start to end.
- **The first minutes on a new PC,** when the graphics driver has not yet kept any shaders. Short stutters are to be expected then.
