#!/bin/bash
# Quick Preview Script - Build and launch standalone for UI testing
set -e

echo "🎨 Quick UI Preview - Building..."

# Navigate to build directory
cd "$(dirname "$0")/build"

# Build only the standalone target (faster than building all formats)
make -j$(sysctl -n hw.ncpu) NullReverb_Standalone

echo "🚀 Launching Standalone App..."

# Kill any existing instance
pkill -f "Null Reverb.app" 2>/dev/null || true

# Launch the standalone app
open "NullReverb_artefacts/Standalone/Null Reverb.app"

echo "✅ Preview launched! Make changes and run this script again."
