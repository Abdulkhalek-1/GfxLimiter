#!/usr/bin/env sh
# Builds the release zip from the MinGW build:
#   scripts/package.sh            -> release/GfxLimiter-<version>-GTAV-Legacy.zip
# Requires: cmake, ninja, x86_64-w64-mingw32 toolchain, zip.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
VERSION=$(sed -n 's/^    VERSION \([0-9.]*\)$/\1/p' CMakeLists.txt | head -n1)
[ -n "$VERSION" ] || { echo "version not found in CMakeLists.txt" >&2; exit 1; }

cmake -S . -B build-mingw -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw

NAME="GfxLimiter-$VERSION-GTAV-Legacy"
STAGE="build-mingw/package/$NAME"
rm -rf "build-mingw/package"
mkdir -p "$STAGE"
cmake --install build-mingw --prefix "$STAGE/GTAV"

sed "s/@VERSION@/$VERSION/g" packaging/README.txt | sed 's/$/\r/' > "$STAGE/README.txt"
sed 's/$/\r/' LICENSE > "$STAGE/LICENSE.txt"
sed 's/$/\r/' THIRD_PARTY_NOTICES.md > "$STAGE/THIRD_PARTY_NOTICES.txt"
sed 's/$/\r/' CHANGELOG.md > "$STAGE/CHANGELOG.txt"

mkdir -p release
rm -f "release/$NAME.zip"
(cd build-mingw/package && zip -qr -X "$ROOT/release/$NAME.zip" "$NAME")
sed "s/@VERSION@/$VERSION/g" packaging/MOD_PAGE.md > "release/$NAME-mod-page.txt"
echo "release/$NAME.zip"
