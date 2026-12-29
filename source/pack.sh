#!/bin/sh
# pack.sh <version>: the release's ZIP, out/BioShock-Remastered-Reborn-<version>.zip
set -e
cd "$(dirname "$0")"; V=${1:?version}; O=out/pack; rm -rf $O; mkdir -p $O/BioShockReborn/dxvk $O/BioShockReborn/licenses $O/BioShockReborn/textures
cp out/d3d11.dll $O/; cp deps/dxvk-3.2.1/x32/d3d11.dll deps/dxvk-3.2.1/x32/dxgi.dll $O/BioShockReborn/dxvk/
cp pkg/textures/*.pst $O/BioShockReborn/textures/
cp pkg/licenses/* $O/BioShockReborn/licenses/; cp pkg/gamecontrollerdb.txt $O/BioShockReborn/; sed "s/@VERSION@/$V/" pkg/README.txt | sed 's/$/\r/' > $O/BioShockReborn/README.txt
rm -f "out/BioShock-Remastered-Reborn-$V.zip"; (cd $O && zip -qr9 "../BioShock-Remastered-Reborn-$V.zip" .); unzip -l "out/BioShock-Remastered-Reborn-$V.zip"
