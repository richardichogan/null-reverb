#!/bin/bash
set -e

PLUGIN_NAME="Ambient Bloom"
VERSION_NUMBER="1.13.00"
VERSION_TAG="v$VERSION_NUMBER"
VST3_TARGET_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
AU_TARGET_DIR="$HOME/Library/Audio/Plug-Ins/Components"

refresh_local_plugins() {
    local repo_root="$1"
    local artefact_root="$repo_root/build/NullReverb_artefacts"
    local vst3_source="$artefact_root/VST3/$PLUGIN_NAME.vst3"
    local au_source="$artefact_root/AU/$PLUGIN_NAME.component"

    if [ ! -d "$vst3_source" ] || [ ! -d "$au_source" ]; then
        echo "⚠️  Artefacts not found ($artefact_root). Skipping local plug-in refresh."
        return
    fi

    echo "🧹 Cleaning previous version-tagged plug-ins..."
    if [ -d "$VST3_TARGET_DIR" ]; then
        find "$VST3_TARGET_DIR" -maxdepth 1 -type d -name "$PLUGIN_NAME v*.vst3" -exec echo "   Deleting {}" \; -exec rm -rf {} +
    fi
    if [ -d "$AU_TARGET_DIR" ]; then
        find "$AU_TARGET_DIR" -maxdepth 1 -type d -name "$PLUGIN_NAME v*.component" -exec echo "   Deleting {}" \; -exec rm -rf {} +
    fi

    # Explicitly remove the main plugin to avoid "cp -R" nesting issues
    rm -rf "$VST3_TARGET_DIR/$PLUGIN_NAME.vst3"
    rm -rf "$AU_TARGET_DIR/$PLUGIN_NAME.component"

    echo "📥 Copying fresh builds into plug-in folders..."
    mkdir -p "$VST3_TARGET_DIR" "$AU_TARGET_DIR"

    cp -R "$vst3_source" "$VST3_TARGET_DIR/$PLUGIN_NAME.vst3"
    cp -R "$vst3_source" "$VST3_TARGET_DIR/$PLUGIN_NAME $VERSION_TAG.vst3"

    cp -R "$au_source" "$AU_TARGET_DIR/$PLUGIN_NAME.component"
    cp -R "$au_source" "$AU_TARGET_DIR/$PLUGIN_NAME $VERSION_TAG.component"

    # Ad-hoc sign the local copies to ensure they load on Apple Silicon
    echo "🔏 Ad-hoc signing local copies..."
    codesign --force --deep -s - "$VST3_TARGET_DIR/$PLUGIN_NAME.vst3"
    codesign --force --deep -s - "$VST3_TARGET_DIR/$PLUGIN_NAME $VERSION_TAG.vst3"
    codesign --force --deep -s - "$AU_TARGET_DIR/$PLUGIN_NAME.component"
    codesign --force --deep -s - "$AU_TARGET_DIR/$PLUGIN_NAME $VERSION_TAG.component"

    echo "✅ Local plug-in folders refreshed (current tag: $VERSION_TAG)."
}

echo "🚀 Starting Null Reverb Build & Deploy..."

# 1. Build C++ Binaries
echo "🛠️  Compiling Plugin..."
cd "$(dirname "$0")"
REPO_ROOT="$(pwd)"

# Create build directory if it doesn't exist
if [ ! -d "build" ]; then
    mkdir build
    cd build
    cmake ..
else
    cd build
fi

cmake --build . --config Release

if [ $? -ne 0 ]; then
    echo "❌ Build failed."
    exit 1
fi

# 2. Create Installer & Upload
echo "📦 Packaging and Uploading..."
cd ../installers/mac
./create_installer.sh

# 3. Refresh local plug-in folders for DAW testing
cd "$REPO_ROOT"
refresh_local_plugins "$REPO_ROOT"

echo "✅ Null Reverb Build Complete!"
