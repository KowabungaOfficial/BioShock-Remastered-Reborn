BioShock Remastered Reborn 1.04
================================

Modern PC fixes and options for BioShock Remastered (GOG).

All settings are in the game: Options, then Reborn Options, in the main menu
and in the pause menu. They work with a controller, the keyboard and the mouse.


INSTALL
-------
1. Copy d3d11.dll and the BioShockReborn folder to Build\Final in the game's
   folder, next to BioshockHD.exe.
2. Start the game as ever.

None of the game's files is changed. The mod's settings are in
BioShockReborn\BioShockReborn.ini.

UNINSTALL
  Delete d3d11.dll and the BioShockReborn folder.


LINUX AND STEAM DECK
--------------------
Wine and Proton have a d3d11.dll of their own and use that one unless they are
told otherwise:

  Heroic       Settings of the game, Advanced, Environment Variables:
               WINEDLLOVERRIDES with the value d3d11=n,b
  Lutris       Configure, Runner options, DLL overrides:
               d3d11 with the value n,b
  Steam        launch options (as a non-Steam game with Proton):
               WINEDLLOVERRIDES="d3d11=n,b" %command%
  Wine alone   WINEDLLOVERRIDES="d3d11=n,b" wine BioshockHD.exe

The driver has to have Vulkan 1.3. This was not tested on Linux yet.


UPDATES
-------
A few seconds after the start the mod asks GitHub's list of releases whether
there is a newer version
(github.com/KowabungaOfficial/BioShock-Remastered-Reborn). Nothing else is
sent. When there is one, the main menu asks once:

  Update Available (1.04 -> 1.05)
  Would you like to download and install the latest update?
  [Yes]  [No]  [Never Show Again]

  Yes               the ZIP of the release is loaded, looked over and put in
                    place, and the game starts again. Settings and saved games
                    are not touched
  No                it asks again after the next start
  Never Show Again  it does not look any more. The page Game, Sound, Updates
                    turns it on again
Nothing is ever downloaded or installed without your Yes.


SAVED GAMES
-----------
Each time the game saves, the mod keeps a copy. The last five are in
Documents\BioshockHD\Bioshock\Save Backups, Backup 1 is the newest. To go back
to one, copy it to the folder SaveGames next to it. The page Game, Sound,
Updates turns this off.



THREE LOOKS
-----------
Reborn Options, Image Quality, Textures:

  Reborn         the default: the remaster with every repair and all the remade
                 textures of this mod
  Remaster       the remaster's own textures. Things with the wrong one or none
                 get the right one out of the game's own files. None of the
                 remade textures are used
  Original 2007  the world as in the first BioShock: its textures, models,
                 characters, weapons, lamps and light. It is read out of your
                 own copy of that game, which has to be on this PC

A new choice needs a restart of the game. The menu asks for it when you leave
the page. Save first: progress since your last save is lost. Saved games go
with all three.


WHERE THE GAME OF 2007 IS
-------------------------
Original 2007 and the film sound below need the first BioShock (not
Remastered) on this PC. The mod looks in the folders next to the remaster and
where GOG and Steam have it installed. If it is somewhere else, write its
folder into BioShockReborn\BioShockReborn.ini:

  [Sound]
  originalGame=D:\Games\BioShock

The help text of the option says whether it was found. Nothing of that game is
in the mod, and none of its files is changed.


FILM SOUND OF 2007
------------------
The remaster's movies have more strongly compressed sound than those of the
game of 2007. When that game (BioShock, not Remastered) is on this PC, the mod
plays the remaster's picture with its sound.


WHEN SOMETHING IS WRONG
-----------------------
  No picture with Vulkan    the next start uses DirectX 11 by itself. To choose
                            it: page Display, Renderer
  A setting went wrong      delete BioShockReborn\BioShockReborn.ini, or press
                            Restore the Original Look on the page Color
  What the mod did          BioShockReborn\BioShockReborn.log


LICENCES
--------
The mod: MIT. DXVK, SDL 3, MinHook, GamepadMotionHelpers, SMAA and
SDL_GameControllerDB: see BioShockReborn\licenses.
