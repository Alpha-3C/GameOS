#!/bin/bash
set -eu
mkdir -p cache build
fetch() {
    local file="cache/$1" digest="$2" url="$3"
    if [ ! -f "$file" ]; then
        curl -fLsS --retry 3 "$url" -o "$file.part"
        echo "$digest  $file.part" | sha256sum -c -
        mv "$file.part" "$file"
    fi
    echo "$digest  $file" | sha256sum -c -
}
fetch mgba.tar.gz 91d6fbd32abcbdf030d58d3f562de25ebbc9d56040d513ff8e5c19bee9dacf14 https://codeload.github.com/mgba-emu/mgba/tar.gz/refs/tags/0.10.5
fetch game.gba 1ee588b00e4d9aec8301117c6f7a8e90161f3d7107801fdcefbb3aaee166a8ee https://raw.githubusercontent.com/Sherlono/Javreak-Out/3b168d7f20eb950c1c74d3bbb9b4ffa6e5bcebc8/Javreak-Out.gba
fetch probe.wav 0d61518bcd3f13b0c709a5298e939caf698b80d31d71d50475365ee0e5536cc9 https://raw.githubusercontent.com/alsa-project/alsa-utils/master/speaker-test/samples/Front_Center.wav
