#!/bin/bash

# Null Reverb - Mac Installer Script
# Usage: ./create_installer.sh

# Configuration
PLUGIN_NAME="NullReverb"
VERSION="1.0.0"
IDENTIFIER="com.nullinvocation.nullreverb"
BUILD_DIR="../../build/NullReverb_artefacts"
RESOURCES_DIR="../../Resources"
OUTPUT_DIR="Output"
STAGING_DIR="Staging"

# Create output and staging directories
mkdir -p "$OUTPUT_DIR"
mkdir -p "$STAGING_DIR"

echo "Creating installer for $PLUGIN_NAME v$VERSION..."

# 1. Create VST3 Package
echo "Building VST3 package..."
mkdir -p "$STAGING_DIR/VST3"
cp -R "$BUILD_DIR/VST3/Null Reverb.vst3" "$STAGING_DIR/VST3/"

pkgbuild --root "$STAGING_DIR/VST3" \
         --identifier "$IDENTIFIER.vst3" \
         --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/VST3" \
         "$OUTPUT_DIR/${PLUGIN_NAME}_VST3.pkg"

# 2. Create AU Package
echo "Building AU package..."
mkdir -p "$STAGING_DIR/AU"
cp -R "$BUILD_DIR/AU/Null Reverb.component" "$STAGING_DIR/AU/"

pkgbuild --root "$STAGING_DIR/AU" \
         --identifier "$IDENTIFIER.au" \
         --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/Components" \
         "$OUTPUT_DIR/${PLUGIN_NAME}_AU.pkg"

# 3. Create Resources Package
echo "Building Resources package..."
mkdir -p "$STAGING_DIR/Resources/Library/Application Support/Null-Invocation/${PLUGIN_NAME}/Resources"
cp "$RESOURCES_DIR/"*.png "$STAGING_DIR/Resources/Library/Application Support/Null-Invocation/${PLUGIN_NAME}/Resources/"

pkgbuild --root "$STAGING_DIR/Resources" \
         --identifier "$IDENTIFIER.resources" \
         --version "$VERSION" \
         --install-location "/" \
         "$OUTPUT_DIR/${PLUGIN_NAME}_Resources.pkg"

# Clean up staging
rm -rf "$STAGING_DIR"

# 4. Create Distribution XML
echo "Creating distribution XML..."
cat > "$OUTPUT_DIR/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
    <title>$PLUGIN_NAME</title>
    <options customize="always" require-scripts="false"/>
    <domains enable_localSystem="true"/>
    <choices-outline>
        <line choice="choice_vst3"/>
        <line choice="choice_au"/>
        <line choice="choice_resources"/>
    </choices-outline>
    <choice id="choice_vst3" title="VST3 Plugin">
        <pkg-ref id="$IDENTIFIER.vst3"/>
    </choice>
    <choice id="choice_au" title="Audio Unit Plugin">
        <pkg-ref id="$IDENTIFIER.au"/>
    </choice>
    <choice id="choice_resources" title="Resources (Required)" visible="false" selected="true">
        <pkg-ref id="$IDENTIFIER.resources"/>
    </choice>
    <pkg-ref id="$IDENTIFIER.vst3" version="$VERSION" onConclusion="none">${PLUGIN_NAME}_VST3.pkg</pkg-ref>
    <pkg-ref id="$IDENTIFIER.au" version="$VERSION" onConclusion="none">${PLUGIN_NAME}_AU.pkg</pkg-ref>
    <pkg-ref id="$IDENTIFIER.resources" version="$VERSION" onConclusion="none">${PLUGIN_NAME}_Resources.pkg</pkg-ref>
</installer-gui-script>
EOF

# 5. Build Final Product
echo "Building final product..."
productbuild --distribution "$OUTPUT_DIR/distribution.xml" \
             --package-path "$OUTPUT_DIR" \
             "$OUTPUT_DIR/${PLUGIN_NAME}_Installer_Mac.pkg"

echo "Done! Installer created at $OUTPUT_DIR/${PLUGIN_NAME}_Installer_Mac.pkg"

# 6. Compress Installer
echo "Compressing installer..."
cd "$OUTPUT_DIR"
zip -r "${PLUGIN_NAME}_Mac_v${VERSION}.zip" "${PLUGIN_NAME}_Installer_Mac.pkg"
echo "Done! Zip created at $OUTPUT_DIR/${PLUGIN_NAME}_Mac_v${VERSION}.zip"

# 7. Upload to Azure
echo "Starting Azure Upload..."
cd ..
./upload_to_azure.sh "$OUTPUT_DIR/${PLUGIN_NAME}_Mac_v${VERSION}.zip"
