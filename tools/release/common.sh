# Sourced from the repository root by the packaging scripts.
set -euo pipefail
root=$PWD
work=$root/.blood/release
dist=$work/dist
mkdir -p "$work/downloads" "$dist"
version=$(sed -n 's/^    version: "\([0-9.]*\)".*/\1/p' package.blood)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
export BLOOD_CPU=generic

fetch() {
    local url=$1 digest=$2 file="$work/downloads/${1##*/}"
    if [[ ! -f $file ]]; then
        curl --fail --location --silent --show-error --retry 3 "$url" -o "$file.partial" || return 1
        mv "$file.partial" "$file" || return 1
    fi
    # Callers use command substitution, which clears errexit in Bash.
    (cd "$work/downloads" && echo "$digest  ${file##*/}" | shasum -a 256 -c - >&2) || return 1
    echo "$file"
}

build_sdl() {
    local build=$1 src
    shift
    src=$(fetch https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz \
        5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165)
    mkdir -p "$build/src"
    tar xzf "$src" --strip-components=1 -C "$build/src"
    cmake -S "$build/src" -B "$build/build" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_INSTALL_PREFIX="$build/sdl" \
        -DCMAKE_INSTALL_LIBDIR=lib -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF "$@"
    cmake --build "$build/build" --parallel 4
    cmake --install "$build/build"
}

# Blood permits native headers for external packages under system include roots.
# CI uses a fresh runner. Locally, mount just this SDK in a private namespace.
with_headers() {
    local headers=$1
    shift
    if [[ ${GITHUB_ACTIONS:-} == true ]]; then
        sudo mkdir /usr/local/include/pagehound
        sudo cp -R "$headers/." /usr/local/include/pagehound/
        "$@"
    else
        bwrap --bind / / --dev /dev --tmpfs /usr/local/include --ro-bind "$headers" /usr/local/include/pagehound -- "$@"
    fi
}
