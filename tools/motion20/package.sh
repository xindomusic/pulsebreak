#!/bin/zsh
set -euo pipefail
cd "${0:A:h:h:h}"
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
'/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/RunUAT.sh' BuildCookRun -project="$PWD/unreal/PulsebreakUE.uproject" -noP4 -platform=Mac -clientconfig=Development -build -cook -allmaps -stage -pak -package -archive -archivedirectory="$PWD/build/motion20-release" -utf8output
