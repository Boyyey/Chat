CC = gcc
CFLAGS = -Wall -Wextra -O2 -g -std=c11 -Isrc
LDFLAGS = -lsodium -lm

# Detect Windows and add Winsock library
ifeq ($(OS),Windows_NT)
    LDFLAGS += -lws2_32
else
    # Check if we're on MinGW/MSYS2
    ifneq ($(wildcard /mingw64/bin/gcc.exe),)
        LDFLAGS += -lws2_32
    endif
endif

# Try to find libsodium using pkg-config
PKG_CONFIG := $(shell which pkg-config 2>/dev/null)
ifneq ($(PKG_CONFIG),)
    SODIUM_CFLAGS := $(shell $(PKG_CONFIG) --cflags libsodium 2>/dev/null)
    SODIUM_LDFLAGS := $(shell $(PKG_CONFIG) --libs libsodium 2>/dev/null)
    ifneq ($(SODIUM_CFLAGS),)
        CFLAGS += $(SODIUM_CFLAGS)
    endif
    ifneq ($(SODIUM_LDFLAGS),)
        LDFLAGS := $(filter-out -lsodium,$(LDFLAGS)) $(SODIUM_LDFLAGS)
    endif
endif

# Fallback: Check common MSYS2/MinGW paths
ifndef SODIUM_CFLAGS
    ifneq ($(wildcard /mingw64/include/sodium.h),)
        CFLAGS += -I/mingw64/include
        LDFLAGS := -L/mingw64/lib $(LDFLAGS)
    else ifneq ($(wildcard /usr/include/sodium.h),)
        CFLAGS += -I/usr/include
        LDFLAGS := -L/usr/lib $(LDFLAGS)
    else ifneq ($(wildcard /usr/local/include/sodium.h),)
        CFLAGS += -I/usr/local/include
        LDFLAGS := -L/usr/local/lib $(LDFLAGS)
    endif
endif

# Directories
SRC_DIR = src
OBJ_DIR = obj
BIN_DIR = bin

# Source files
CRYPTO_SRC = $(SRC_DIR)/crypto/keys.c $(SRC_DIR)/crypto/aead.c $(SRC_DIR)/crypto/handshake.c $(SRC_DIR)/crypto/sig.c
NET_SRC = $(SRC_DIR)/net/server.c $(SRC_DIR)/net/client.c $(SRC_DIR)/net/peer_session.c $(SRC_DIR)/net/session.c $(SRC_DIR)/net/message.c $(SRC_DIR)/net/client_state.c $(SRC_DIR)/net/http_server.c
GUI_SRC = $(SRC_DIR)/gui_api.c
STORAGE_SRC = $(SRC_DIR)/storage/messages.c $(SRC_DIR)/storage/ks.c $(SRC_DIR)/storage/contacts.c
UTIL_SRC = $(SRC_DIR)/util/json.c $(SRC_DIR)/util/base64.c $(SRC_DIR)/util/logging.c
CLI_SRC = $(SRC_DIR)/cli.c

SERVER_SRC = $(SRC_DIR)/server_main.c $(NET_SRC) $(CRYPTO_SRC) $(STORAGE_SRC) $(UTIL_SRC)
CLIENT_SRC = $(SRC_DIR)/client_main.c $(CLI_SRC) $(NET_SRC) $(CRYPTO_SRC) $(STORAGE_SRC) $(UTIL_SRC)
GUI_CLIENT_SRC = $(SRC_DIR)/gui_main.c $(GUI_SRC) $(NET_SRC) $(CRYPTO_SRC) $(STORAGE_SRC) $(UTIL_SRC)

# Object files
SERVER_OBJ = $(SERVER_SRC:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)
CLIENT_OBJ = $(CLIENT_SRC:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)
GUI_CLIENT_OBJ = $(GUI_CLIENT_SRC:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)

# Targets
SERVER_BIN = $(BIN_DIR)/lament-server
CLIENT_BIN = $(BIN_DIR)/lament-cli
GUI_BIN = $(BIN_DIR)/lament-gui

.PHONY: all clean server client gui test install-deps

all: server client gui

server: $(SERVER_BIN)
client: $(CLIENT_BIN)
gui: $(GUI_BIN)

# Create directories
$(OBJ_DIR):
	mkdir -p $(OBJ_DIR)/net $(OBJ_DIR)/crypto $(OBJ_DIR)/storage $(OBJ_DIR)/util $(OBJ_DIR)/gui

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

# Server
$(SERVER_BIN): $(SERVER_OBJ) | $(BIN_DIR)
	$(CC) $(SERVER_OBJ) -o $@ $(LDFLAGS)

# Client
$(CLIENT_BIN): $(CLIENT_OBJ) | $(BIN_DIR)
	$(CC) $(CLIENT_OBJ) -o $@ $(LDFLAGS)

# GUI Client
$(GUI_BIN): $(GUI_CLIENT_OBJ) | $(BIN_DIR)
ifeq ($(OS),Windows_NT)
	$(CC) $(GUI_CLIENT_OBJ) -o $@ $(LDFLAGS)
else
	$(CC) $(GUI_CLIENT_OBJ) -o $@ $(LDFLAGS) -pthread
endif

# Compile rules
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Dependencies
-include $(OBJ_DIR)/*.d

# Install dependencies (libsodium)
install-deps:
	@echo "Installing libsodium..."
	@if command -v apt-get > /dev/null 2>&1; then \
		echo "Detected apt-get, installing libsodium-dev..."; \
		sudo apt-get update && sudo apt-get install -y libsodium-dev; \
	elif command -v brew > /dev/null 2>&1; then \
		echo "Detected Homebrew, installing libsodium..."; \
		brew install libsodium; \
	elif command -v pacman > /dev/null 2>&1; then \
		echo "Detected pacman (Arch/MSYS2), installing libsodium..."; \
		pacman -S --needed mingw-w64-x86_64-libsodium 2>/dev/null || pacman -S --needed libsodium; \
	else \
		echo ""; \
		echo "Cannot auto-detect package manager."; \
		echo "Please install libsodium manually:"; \
		echo "  MSYS2: pacman -S mingw-w64-x86_64-libsodium"; \
		echo "  Ubuntu/Debian: sudo apt-get install libsodium-dev"; \
		echo "  macOS: brew install libsodium"; \
		echo "  Or download from: https://download.libsodium.org/"; \
	fi

clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)

test: all
	@echo "Running tests..."
	@# Add test commands here

