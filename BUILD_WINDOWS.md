# Building on Windows

## Option 1: MSYS2 (Recommended)

### Install MSYS2
1. Download from https://www.msys2.org/
2. Install and update: `pacman -Syu`

### Install Dependencies
```bash
pacman -S mingw-w64-x86_64-gcc
pacman -S mingw-w64-x86_64-libsodium
pacman -S make
```

### Build
```bash
make clean
make all
```

## Option 2: Install libsodium Manually

### Download libsodium
1. Download from https://download.libsodium.org/libsodium/releases/
2. Extract to a folder (e.g., `C:\libsodium`)

### Update Makefile
Add include and library paths:

```makefile
CFLAGS = -Wall -Wextra -O2 -g -std=c11 -IC:/libsodium/include
LDFLAGS = -lsodium -lws2_32 -LC:/libsodium/lib
```

Or set environment variables:
```bash
export CPATH=/c/libsodium/include
export LIBRARY_PATH=/c/libsodium/lib
export PATH=$PATH:/c/libsodium/bin  # For DLL
```

### Build
```bash
make clean
make all
```

## Option 3: vcpkg

```bash
# Install vcpkg (if not installed)
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
./bootstrap-vcpkg.sh  # or bootstrap-vcpkg.bat on Windows

# Install libsodium
./vcpkg install libsodium:x64-windows

# Build with vcpkg toolchain
cmake -DCMAKE_TOOLCHAIN_FILE=[vcpkg root]/scripts/buildsystems/vcpkg.cmake
```

## Option 4: Using pkg-config (if available)

```bash
# Install pkg-config
pacman -S mingw-w64-x86_64-pkg-config

# Verify libsodium
pkg-config --cflags --libs libsodium

# Build
make clean
make all
```

## Troubleshooting

### "sodium.h: No such file or directory"

**Check if libsodium is installed:**
```bash
pacman -Q | grep libsodium
```

**If not installed:**
```bash
pacman -S mingw-w64-x86_64-libsodium
```

**Check include path:**
```bash
ls /mingw64/include/sodium.h
# or
ls /usr/include/sodium.h
```

**Manual include path:**
If libsodium is in a non-standard location, add to Makefile:
```makefile
CFLAGS = -Wall -Wextra -O2 -g -std=c11 -I/path/to/libsodium/include
```

### "cannot find -lsodium"

**Check library path:**
```bash
ls /mingw64/lib/libsodium.a
ls /mingw64/lib/libsodium.dll.a
```

**Add library path to Makefile:**
```makefile
LDFLAGS = -lsodium -lws2_32 -L/path/to/libsodium/lib
```

### DLL not found at runtime

Copy `libsodium.dll` to:
- Same directory as executable
- Or add to PATH: `export PATH=$PATH:/mingw64/bin`

### Alternative: Static Linking

Download pre-built static library or build from source:
```bash
# Build static
LDFLAGS = -lsodium -lws2_32 -static
```

## Quick Check Script

Create `check-deps.sh`:
```bash
#!/bin/bash
echo "Checking dependencies..."

if pkg-config --exists libsodium; then
    echo "✓ libsodium found"
    pkg-config --cflags --libs libsodium
else
    echo "✗ libsodium not found"
    echo "Install with: pacman -S mingw-w64-x86_64-libsodium"
fi

if command -v gcc &> /dev/null; then
    echo "✓ GCC found: $(gcc --version | head -n1)"
else
    echo "✗ GCC not found"
fi
```

Run: `bash check-deps.sh`

