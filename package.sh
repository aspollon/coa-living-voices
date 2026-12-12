#!/usr/bin/env bash
# dist/CoA64-Voices-<version>.zip: Plugins\LivingVoices64.dll, the Companion Voice add-on (CoA64 fork) and, in CoA64\,
# the CoA64.exe that loads plugins (AFK Realm puts it in place when the game's own exe cannot), its VulkanShaders,
# forever_data and DBFilesClient\*.cdbc (Azeroth Remastered and Living Azeroth data).
# The voice data (Living Voices MPQs, Companion Voice engine and voices) comes from the upstream releases; AFK Realm adds it.
set -euo pipefail
cd "$(dirname "$0")"
v="${1:-dev}"
plugin/build.sh
rm -rf dist/stage && mkdir -p dist/stage/Plugins dist/stage/Interface/AddOns
cp plugin/build/LivingVoices64.dll dist/stage/Plugins/
cp -r addons/CompanionVoice dist/stage/Interface/AddOns/
mkdir -p dist/stage/CoA64 && cp exe/CoA64.exe exe/XvidDecoder.dll exe/Lumenveil64.dll exe/Visuals.txt exe/COA-CUSTOM-VERSION.txt exe/RetailPrefetch.txt dist/stage/CoA64/
# Housing prefetch list and the full retail race map: AFK Realm copies both into the game folder.
mkdir -p dist/stage/CoA64/Data/Retail && cp exe/Data/Retail/RetailRaces.csv dist/stage/CoA64/Data/Retail/
(cd dist/stage/CoA64 && unzip -q ../../../exe/VulkanShaders.zip)
(cd dist/stage/CoA64 && unzip -q ../../../exe/GraphicsData.zip)
cp LICENSE README.md dist/stage/
(cd dist/stage && rm -f "../CoA64-Voices-$v.zip" && zip -qr "../CoA64-Voices-$v.zip" .)
ls -la "dist/CoA64-Voices-$v.zip"
