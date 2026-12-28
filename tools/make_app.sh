#!/bin/zsh
# Builds "Red Frontier.app" and the disk image players download, in build-app/. Nothing is uploaded unless asked below.
# Run: tools/make_app.sh
#   RF_SIGN_ID="Developer ID Application: ..."  sign with this certificate (its name becomes visible to players)
#   RF_NOTARY=PROFILE                           also send the image to Apple for checking (see README)
set -euo pipefail
cd "${0:a:h}/.."
MACOS=13.0
VERSION=$(sed -nE 's/^project\(RedFrontier VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
OUT=$PWD/build-app
APP="$OUT/Red Frontier.app"
DMG="$OUT/Red-Frontier-$VERSION-mac.dmg"

cmake -S . -B "$OUT/build" -G Ninja -DRF_APP=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_OSX_DEPLOYMENT_TARGET=$MACOS -DCMAKE_OSX_ARCHITECTURES=arm64 >/dev/null
cmake --build "$OUT/build" --target red_frontier

rm -rf "$APP"
RES="$APP/Contents/Resources"
mkdir -p "$APP/Contents/MacOS" "$RES/shaders" "$RES/Licences"
cp "$OUT/build/red_frontier" "$APP/Contents/MacOS/Red Frontier"
strip -x "$APP/Contents/MacOS/Red Frontier"
sed -e "s/@VERSION@/$VERSION/" -e "s/@MACOS@/$MACOS/" packaging/Info.plist.in > "$APP/Contents/Info.plist"
plutil -lint -s "$APP/Contents/Info.plist"
cp packaging/icon.icns "$RES/icon.icns"
cp -R assets data "$RES/"
mkdir "$APP/Contents/Frameworks"
FW="$APP/Contents/Frameworks/Sparkle.framework"
ditto third_party/sparkle/Sparkle.framework "$FW"
rm -rf "$FW"/{Headers,PrivateHeaders,Modules} "$FW"/Versions/B/{Headers,PrivateHeaders,Modules} # only for building
cp third_party/sparkle/LICENSE "$RES/Licences/Sparkle.txt"
cp "$OUT"/build/shaders/*.msl "$RES/shaders/"
cp third_party/SDL3/LICENSE.txt "$RES/Licences/SDL3.txt"
cp third_party/enet/LICENSE "$RES/Licences/ENet.txt"
cp third_party/glm/copying.txt "$RES/Licences/GLM.txt"
cp assets/ui/OFL-1.1.txt "$RES/Licences/Inter-font.txt"
sed -n '/^ \* Copyright (c) .*Kuhlmann/,/^ \*\/$/p' third_party/cgltf/cgltf.h | sed -E 's/^ \*\/?( |$)//' > "$RES/Licences/cgltf.txt"
sed -n '/Copyright (c) 2010 Serge/,/SOFTWARE/p' third_party/cgltf/cgltf.h | sed -E 's/^ \*\/?( |$)//' > "$RES/Licences/jsmn.txt"
sed -n '/^ALTERNATIVE A - MIT License/,/^ALTERNATIVE B/p' third_party/stb/stb_image.h | sed '1d;$d' | sed '/^-----/d' > "$RES/Licences/stb.txt"
print "Ground, rock and building textures: Poly Haven (polyhaven.com), CC0.\nModels, sounds and pictures: made for this game." > "$RES/Licences/Textures-and-the-rest.txt"
for f in "$RES"/Licences/*; do [[ $(wc -c < "$f") -gt 80 ]] || { print "Empty licence: $f"; exit 1; }; done
find "$APP" -name .DS_Store -delete
xattr -cr "$APP"

# What would only show on somebody else's computer
if grep -rqF -e "$HOME" -e "$PWD" "$APP"; then print "The app names a folder of this computer"; exit 1; fi
if otool -L "$APP/Contents/MacOS/Red Frontier" | tail -n +2 | grep -vE '^\s+(/usr/lib/|/System/Library/|@rpath/Sparkle\.framework/)'; then print "The app needs a library that others do not have"; exit 1; fi

# Apple's check needs a time stamp from Apple's server. Without RF_NOTARY nothing is asked of Apple at all.
STAMP=--timestamp=none; if [[ -n ${RF_NOTARY:-} ]]; then STAMP=--timestamp; fi
for part in "$FW/Versions/B/Autoupdate" "$FW/Versions/B/Updater.app" "$FW" "$APP"; do # from the inside out
  if [[ -n ${RF_SIGN_ID:-} ]]; then codesign --force --options runtime $STAMP --sign "$RF_SIGN_ID" "$part"
  else codesign --force --sign - "$part"; fi
done
codesign --verify --strict --deep "$APP"

if [[ -f tools/make_dmg.py ]]; then
  /usr/bin/python3 tools/make_dmg.py "$APP" "$DMG" ${${RF_SIGN_ID:+signed}:-unsigned}
  if [[ -n ${RF_SIGN_ID:-} ]]; then codesign --force $STAMP --sign "$RF_SIGN_ID" "$DMG"; fi
  if [[ -n ${RF_NOTARY:-} ]]; then xcrun notarytool submit "$DMG" --keychain-profile "$RF_NOTARY" --wait; xcrun stapler staple "$DMG"; fi
  print "$DMG"
fi
