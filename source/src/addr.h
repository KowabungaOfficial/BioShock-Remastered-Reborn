// Places in BioshockHD.exe (GOG build 122872, linked to 0x10900000) that more than one part of the mod uses
#pragma once
namespace A {
constexpr unsigned DeviceMaterial = 0x10e2a620, ShaderLoaded = 0x10b55860, MeshLoaded = 0x10aef4b0, ActorLoaded = 0x10a963d0, MakeObject = 0x10d8bdd0, SavePackage = 0x10d89ec0, ErrorOut = 0x11a402dc, ListAdd = 0x10908bb0, NewLevel = 0x10bab0c0, CompileShader = 0x10e470c0;      // the drawing form of a material; a material, a shape, a thing were read from a file; a new object; a saved game is written; ...
constexpr unsigned TextureInit = 0x128, TextureFlags = 0xc8;      // a texture gets its first size (place in the table of its functions); its flags
constexpr int DeviceBind = 0x7c, DrawSlot = 4;      // in a material: its drawing forms; in a thread's own data: which of them that thread uses
constexpr int MaterialStep = 12;      // one entry of a shape's list of materials
constexpr int MeshUv = 0xb4, MeshIndex = 0xe0, MeshCorners = 0xe8;      // in a shape: its lists of places in the picture, its corners, how many
}
