#!/bin/zsh
set -euo pipefail
cd "${0:A:h:h:h}"
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
config=Development
folder=visor-release
if [[ "${1:-}" = "shipping" ]]; then
    config=Shipping
    folder=skybound-shipping
fi
'/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/RunUAT.sh' BuildCookRun -project="$PWD/unreal/PulsebreakUE.uproject" -noP4 -platform=Mac -clientconfig="$config" -build -cook -allmaps -stage -pak -package -archive -archivedirectory="$PWD/build/$folder" -utf8output
