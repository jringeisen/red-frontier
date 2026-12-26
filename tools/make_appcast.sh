#!/bin/zsh
# Writes build-app/feed/appcast.xml: the signed note that tells installed games about a new version. Nothing is uploaded.
# Run: tools/make_appcast.sh        after make_app.sh, for the finished image: Apple's stamp changes the file
# The text players read is packaging/whats-new.md. The secret key stays in this Mac's keychain (account red-frontier).
# Every release on GitHub needs this file next to its image, because installed games read it from the latest release.
set -euo pipefail
cd "${0:a:h}/.."
VERSION=$(sed -nE 's/^project\(RedFrontier VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
NAME=Red-Frontier-$VERSION-mac
FEED=$PWD/build-app/feed
xcrun stapler validate -q "build-app/$NAME.dmg" >/dev/null || { print "Apple has not checked build-app/$NAME.dmg yet"; exit 1; }
grep -q "$VERSION" packaging/whats-new.md || { print "packaging/whats-new.md does not mention $VERSION"; exit 1; }
rm -rf "$FEED"; mkdir -p "$FEED"
cp "build-app/$NAME.dmg" "$FEED/"; cp packaging/whats-new.md "$FEED/$NAME.md"
third_party/sparkle/bin/generate_appcast --account red-frontier --maximum-deltas 0 --embed-release-notes \
  --download-url-prefix "https://github.com/jringeisen/red-frontier/releases/download/v$VERSION/" "$FEED"
grep -q "sparkle:edSignature" "$FEED/appcast.xml"
print "$FEED/appcast.xml"
