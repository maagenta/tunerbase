#!/bin/sh
# Builds, tests and packs tuner-cli for one platform. If a test fails, nothing is packed.
#
#   scripts/build-release.sh <platform>      e.g. linux-x86_64, freebsd-x86_64, macos-universal
#
# Leaves dist/tuner-cli-<version>-<platform>.tar.gz. Used by .github/workflows/release.yml.
set -eu
cd "$(dirname "$0")/.."

platform=${1:?usage: scripts/build-release.sh <platform>}
version=$(cat VERSION)
name=tuner-cli-${version%-dev}-$platform
build=build-release

# One macOS program for Apple silicon and Intel.
case $platform in
    macos-universal)
        set -- "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 ;;
    *) set -- ;;
esac

rm -rf "$build" "dist/$name" "dist/$name.tar.gz"
# A new warning in somebody else's compiler must not stop a release: the tests decide.
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DTB_WERROR=OFF "$@"
cmake --build "$build" --parallel 3
ctest --test-dir "$build" --parallel 2 --output-on-failure --no-tests=error

mkdir -p "dist/$name"
cp "$build/tuner-cli" LICENSE "dist/$name/"
cp cli/README.md "dist/$name/README.md"
tar -czf "dist/$name.tar.gz" -C dist "$name"
rm -rf "dist/$name"
echo "dist/$name.tar.gz"
