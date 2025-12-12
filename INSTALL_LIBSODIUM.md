# Installing libsodium on Windows (MSYS2)

Since you're using MSYS2 MINGW64, you need to install libsodium in your MSYS2 terminal.

## Quick Install

Open your **MSYS2 MINGW64** terminal (the same one where you ran `make`) and run:

```bash
pacman -S mingw-w64-x86_64-libsodium
```

Press `Y` when prompted.

## Verify Installation

After installing, verify it worked:

```bash
# Check if header file exists
ls /mingw64/include/sodium.h

# Check if library exists
ls /mingw64/lib/libsodium*.a
```

Or check with pkg-config:
```bash
pkg-config --cflags --libs libsodium
```

You should see output like:
```
-ID:/msys64/mingw64/include -LD:/msys64/mingw64/lib -lsodium
```

## Rebuild

After installing libsodium, try building again:

```bash
make clean
make all
```

## If Installation Fails

If `pacman` says the package is not found, try updating your package database:

```bash
pacman -Syu
pacman -S mingw-w64-x86_64-libsodium
```

## Alternative: Manual Installation

If pacman doesn't work, you can download libsodium manually:

1. Download from: https://download.libsodium.org/libsodium/releases/
2. Extract to a folder (e.g., `C:\libsodium`)
3. Update Makefile to include the path:
   ```makefile
   CFLAGS = -Wall -Wextra -O2 -g -std=c11 -IC:/libsodium/include
   LDFLAGS = -lsodium -lws2_32 -lm -LC:/libsodium/lib
   ```

## Still Having Issues?

The Makefile now auto-detects libsodium. If it still can't find it, check:

1. Are you in the MINGW64 terminal (not PowerShell/CMD)?
2. Did you install the correct package (`mingw-w64-x86_64-libsodium`)?
3. Check if the file exists: `ls /mingw64/include/sodium.h`

