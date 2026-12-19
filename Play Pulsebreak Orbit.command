#!/bin/zsh
set -eu
cd "${0:A:h}"
game="$PWD/build/orbit21-release/Mac/PulsebreakUE.app"
if [[ ! -d "$game" ]]; then
    echo 'Build the Unreal game first with zsh tools/orbit21/package.sh'
    exit 1
fi
exec open "$game" --args -windowed -ResX=1440 -ResY=900
