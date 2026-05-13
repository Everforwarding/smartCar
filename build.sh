#!/bin/bash

echo "=========================================="
echo "Cleaning build directory..."
echo "=========================================="
rm -rf *

echo "=========================================="
echo "Running CMake..."
echo "=========================================="
cmake ..

if [ $? -ne 0 ]; then
    echo "CMake configuration failed!"
    exit 1
fi

echo "=========================================="
echo "Building with make -j4..."
echo "=========================================="
make -j4

if [ $? -eq 0 ]; then
    echo "=========================================="
    echo "Build completed successfully!"
    echo "=========================================="
else
    echo "=========================================="
    echo "Build failed!"
    echo "=========================================="
    exit 1
fi

scp 0smartCar.exe root@192.168.16.163:~
if [ $? -eq 0 ]; then
    echo "=========================================="
    echo "scp completed successfully!"
    echo "=========================================="
else
    echo "=========================================="
    echo "scp failed!"
    echo "=========================================="
    exit 1
fi