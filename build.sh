#!/bin/bash
set -e

if [ ! -d "build" ]; then
    cmake -B build -DCMAKE_BUILD_TYPE=Release
fi

cmake --build build -j$(sysctl -n hw.ncpu)

MAJOR=$(grep "^#define TTSS2_VERSION_MAJOR" Source/Version.h | awk '{print $3}')
MINOR=$(grep "^#define TTSS2_VERSION_MINOR" Source/Version.h | awk '{print $3}')
PATCH=$(grep "^#define TTSS2_VERSION_PATCH" Source/Version.h | awk '{print $3}')

echo "Built TTSS2 v${MAJOR}.${MINOR}.${PATCH}"
echo "  Standalone: build/TTSS2_artefacts/Release/Standalone/TTSS2.app"
echo "  AU:         build/TTSS2_artefacts/Release/AU/TTSS2.component"
