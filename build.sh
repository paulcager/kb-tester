#!/bin/bash

# Build script for kb-tester
# Sets up environment and builds the project

set -e

# Set Pico SDK path
export PICO_SDK_PATH=/home/paul/pico/pico-sdk

# Create build directory if it doesn't exist
if [ ! -d "build" ]; then
    echo "Creating build directory..."
    mkdir build
fi

cd build

# Configure with CMake if not already configured
if [ ! -f "Makefile" ]; then
    echo "Configuring with CMake..."
    cmake ..
fi

# Build
echo "Building kb-tester..."
make -j4

echo ""
echo "==================================="
echo "Build complete!"
echo "==================================="
echo ""
echo "Generated files:"
ls -lh kb_tester.uf2 kb_tester.elf kb_tester.bin
echo ""
echo "To flash to Pico:"
echo "1. Hold BOOTSEL button while plugging in Pico"
echo "2. Copy build/kb_tester.uf2 to the Pico drive"
echo "3. Pico will reboot and start typing after 3 seconds"
echo ""
