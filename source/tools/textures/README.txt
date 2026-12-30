How the pictures in BioShockReborn\textures were made
=====================================================

The Remaster lost a few textures of the game of 2007. The pictures here take their place. They were
made with make.py and walls.py out of the Remaster's own pictures: its stone, wood, paper and metal. No picture of the game of 2007 is in the mod, in
this folder or in the download.

What was taken from the game of 2007 are places and measures:
 - which part of a shape was which material (both games have the same shapes with other coordinates on
   the picture; for each point of the new outline the nearest point of the old one is looked up)
 - how bright and how colored a picture is on the whole or in its parts, and where the parts lie. These
   numbers are in src/materials.cpp (kPaint), src/pictures.cpp (the poster) and walls.py

  walls.py      the stone wall, the wallpaper, the wooden star pattern, the herringbone corner, the stand of the
                fossils and the light of the paper doors. Patterns are drawn there, with their numbers
  make.py       the sign and the television, and the packing into .pst files (DXT1 or DXT5 with all
                smaller sizes; the format is described in src/pictures.cpp)
  bake.py       carries a picture from one outline to the other
  surf.py       a level's shapes and what they wear
  geo.py        reads shapes, tex.py reads pictures, pk.py and unz.py read the games' files

They want Python with numpy, scipy, OpenCV and Pillow and both games; BSR_GAME and BSR_2007 say where these
are. The scripts are here to show how it was done. Nobody needs them, or the game of 2007, to play or to
build the mod: the finished pictures are in BioShockReborn\textures.
