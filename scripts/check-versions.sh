#!/bin/sh
# Checks the version of TunerBase (docs/releasing.md):
#   - VERSION has the form 1.0.0 or 1.0.0-dev
#   - every copy of the number says the same, without -dev: src/tunerbase.h, library.json,
#     library.properties and idf_component.yml (CMakeLists.txt reads VERSION: no copy)
#   - a released version (no -dev) has its heading with a date in CHANGELOG.md
#   - a -dev heading in CHANGELOG.md has the number VERSION says
#   - a released version has its tag (only a warning: the tag is made after this check runs)
# Ends with status 1 if there is any error (✗); a warning (⚠) does not stop it.
#
#   scripts/check-versions.sh

cd "$(dirname "$0")/.." || exit 1

if [ -t 1 ]; then red=$(printf '\033[31m'); yellow=$(printf '\033[33m'); green=$(printf '\033[32m'); off=$(printf '\033[0m')
else red=; yellow=; green=; off=; fi

errors=0
problems=
fail() { problems="$problems    ${red}✗ $1${off}
"; errors=$((errors + 1)); }
warn() { problems="$problems    ${yellow}⚠ $1${off}
"; }

# check_copy <file> <number found in it>
check_copy() {
    [ "$2" = "$plain" ] || fail "$1 says ${2:-nothing}, VERSION says $plain"
}

check_copies() {
    check_copy src/tunerbase.h "$(awk '
        $1 == "#define" && $2 ~ /^TB_VERSION_(MAJOR|MINOR|PATCH)$/ { n[$2] = $3 }
        END { print n["TB_VERSION_MAJOR"] "." n["TB_VERSION_MINOR"] "." n["TB_VERSION_PATCH"] }
    ' src/tunerbase.h)"
    check_copy library.json "$(sed -n 's/^  "version": "\(.*\)",$/\1/p' library.json)"
    check_copy library.properties "$(sed -n 's/^version=//p' library.properties)"
    check_copy idf_component.yml "$(sed -n 's/^version: "\(.*\)"$/\1/p' idf_component.yml)"
}

check_changelog() {
    if [ ! -f CHANGELOG.md ]; then fail "CHANGELOG.md is missing"; return; fi
    if [ "$version" = "$plain" ] &&
        ! grep -Eq "^## $version — [0-9]{4}-[0-9]{2}-[0-9]{2}\$" CHANGELOG.md; then
        fail "CHANGELOG.md: \"## $version — <date>\" is missing"
    fi
    for found in $(sed -n 's/^## \([0-9][^ ]*-dev\).*$/\1/p' CHANGELOG.md); do
        [ "$found" = "$version" ] || fail "CHANGELOG.md: \"## $found\", but VERSION says $version"
    done
}

version=$(cat VERSION 2>/dev/null)
plain=${version%-dev}
if [ -z "$version" ]; then
    fail "VERSION is missing or empty"
elif ! printf '%s' "$version" | tr '\n' ' ' | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+(-dev)?$'; then
    fail "VERSION says \"$version\", not 1.0.0 or 1.0.0-dev"
else
    check_copies
    check_changelog
    if [ "$version" = "$plain" ] &&
        ! git rev-parse -q --verify "refs/tags/v$version" > /dev/null 2>&1; then
        warn "no tag v$version yet"
    fi
fi

if [ -z "$problems" ]; then mark=" ${green}✓${off}"; else mark=; fi
printf 'tunerbase %s%s\n%s' "${version:-?}" "$mark" "$problems"
[ "$errors" -eq 0 ] || exit 1
