# Building Lament E2EE Chat

## Prerequisites

- **C Compiler**: GCC or Clang
- **libsodium**: Cryptographic library

## Installing Dependencies

### Linux (Ubuntu/Debian)
```bash
sudo apt-get update
sudo apt-get install build-essential libsodium-dev
```

### Linux (Arch)
```bash
sudo pacman -S base-devel libsodium
```

### macOS
```bash
brew install libsodium
```

### Windows (MSYS2/MinGW)
```bash
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-libsodium
```

Or download libsodium pre-built binaries from: https://download.libsodium.org/libsodium/releases/

## Building

### Linux/macOS
```bash
make clean
make all
```

This will create:
- `bin/lament-server` - The relay server
- `bin/lament-cli` - The client application

### Windows
Use the Windows-specific Makefile:
```bash
make -f Makefile.windows clean
make -f Makefile.windows all
```

Or compile manually:
```bash
gcc -o bin/lament-server.exe src/*.c src/net/*.c src/crypto/*.c src/storage/*.c src/util/*.c -lsodium -lws2_32
gcc -o bin/lament-cli.exe src/client_main.c src/cli.c src/net/*.c src/crypto/*.c src/storage/*.c src/util/*.c -lsodium -lws2_32
```

## Running

### Start the Server
```bash
./bin/lament-server --port 9000
```

### Start a Client
```bash
# Generate keys first
./bin/lament-cli gen-keys

# Run client
./bin/lament-cli --name Alice
```

## Troubleshooting

### libsodium not found
- Ensure libsodium is installed: `pkg-config --libs libsodium`
- Check library path: `ldconfig -p | grep sodium` (Linux)
- On Windows, ensure libsodium.dll is in PATH or same directory as executable

### Compilation errors
- Ensure all source files are present
- Check that libsodium headers are in include path
- Try: `gcc -I/usr/include -L/usr/lib -lsodium ...`

### Connection refused
- Check firewall settings
- Ensure server is running and listening on correct port
- Verify port is not blocked

## Development

### Debug Build
```bash
make CFLAGS="-Wall -Wextra -g -DDEBUG" all
```

### Clean Build
```bash
make clean
make all
```

### Run Tests (when implemented)
```bash
make test
```

