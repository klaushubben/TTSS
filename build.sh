#!/bin/bash
# TTSS2 Build Script with Version Reporting

set -e

# Configure if needed
if [ ! -d "build" ]; then
    echo "Configuring CMake..."
    cmake -B build
    echo ""
fi

# Build (triggers AutoVersion)
echo "Building..."
cmake --build build --config Release
echo ""

# Extract version from generated Version.h
MAJOR=$(grep "^#define TTSS2_VERSION_MAJOR" Source/Version.h | awk '{print $3}')
MINOR=$(grep "^#define TTSS2_VERSION_MINOR" Source/Version.h | awk '{print $3}')
PATCH=$(grep "^#define TTSS2_VERSION_PATCH" Source/Version.h | awk '{print $3}')
VERSION="${MAJOR}.${MINOR}.${PATCH}"

echo "╔════════════════════════════════════════╗"
echo "║     BUILD COMPLETE                     ║"
echo "║     Version: ${VERSION}                      ║"
echo "╚════════════════════════════════════════╝"
echo ""
echo "Plugin location:"
echo "  AU: build/TTSS2_artefacts/AU/TTSS2.component"
echo ""
echo "To install:"
echo "  cp -R build/TTSS2_artefacts/AU/TTSS2.component ~/Library/Audio/Plug-Ins/Components/"
