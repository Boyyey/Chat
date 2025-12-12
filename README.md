# Lament - End-to-End Encrypted Terminal Chat

A secure, terminal-based chat application built in C with end-to-end encryption, perfect forward secrecy, and support for both server-relayed and P2P communication.

## Features

- 🔐 **End-to-End Encryption** using ChaCha20-Poly1305
- 🔑 **Identity & Session Keys** via Ed25519 and X25519
- 🛡️ **Perfect Forward Secrecy** with ephemeral key exchange
- ✍️ **Message Signing** with Ed25519 signatures
- 💾 **Encrypted Message Storage** on client side
- 🌐 **Server-Relayed** and **P2P** modes
- 📱 **CLI Interface** with interactive commands
- 🖥️ **Web GUI** with modern WhatsApp-like interface

## Building

### Prerequisites

- GCC compiler
- libsodium (crypto library)

### Install Dependencies

```bash
make install-deps
```

Or install manually:
- **Ubuntu/Debian**: `sudo apt-get install libsodium-dev`
- **macOS**: `brew install libsodium`
- **Arch**: `sudo pacman -S libsodium`

### Compile

```bash
make all
```

This will create:
- `bin/lament-server` - The relay server
- `bin/lament-cli` - The client application

## Usage

### 1. Generate Identity Keys

```bash
./bin/lament-cli gen-keys --name "Alice"
```

This creates:
- `~/.lament/id_public.key`
- `~/.lament/id_private.key` (encrypted)

### 2. Start the Server

```bash
./bin/lament-server --port 9000
```

### 3. Connect as Client

```bash
./bin/lament-cli connect --server localhost:9000 --name Alice
```

### 4. Add Contact

```
> /add contact Bob <bob_public_key_hex>
```

### 5. Send Message

```
> /msg Bob Hello, this is encrypted!
```

## Protocol Overview

### Handshake (Noise-XX-like)

1. **A → B**: `A_ID_pub`, `A_EK_pub`, `signature`
2. **B → A**: `B_ID_pub`, `B_EK_pub`, `signature`
3. Both compute shared secret: `X25519(A_EK_priv, B_EK_pub)`
4. Derive session keys via HKDF
5. Begin encrypted messaging

### Message Format

```json
{
  "version": 1,
  "from": "user_id",
  "to": "recipient_id",
  "timestamp": 1700000000,
  "kid": "key-id",
  "nonce": "base64...",
  "ciphertext": "base64...",
  "sig": "base64..."
}
```

## Security Features

- ✅ Confidentiality (ChaCha20-Poly1305)
- ✅ Integrity (Ed25519 signatures)
- ✅ Authentication (Identity keys)
- ✅ Replay protection (Nonces + timestamps)
- ✅ Perfect Forward Secrecy (Ephemeral keys)
- ✅ Zero-knowledge server (server cannot read messages)

## Project Structure

```
chat-e2ee/
├── src/
│   ├── net/          # Network layer (server, client, p2p)
│   ├── crypto/       # Cryptographic primitives
│   ├── storage/      # Message and key storage
│   ├── util/         # Utilities (JSON, base64, logging)
│   ├── cli.c/h       # CLI interface
│   ├── server_main.c # Server entry point
│   └── client_main.c # Client entry point
├── tests/            # Test suite
├── docs/             # Documentation
└── Makefile
```

## Development Roadmap

- [x] Phase 1: Basic structure & compilation
- [ ] Phase 2: Key generation & storage
- [ ] Phase 3: Handshake protocol
- [ ] Phase 4: Encrypted messaging
- [ ] Phase 5: Server-relayed communication
- [ ] Phase 6: P2P mode with NAT traversal
- [ ] Phase 7: Group chats (Sender Keys)
- [ ] Phase 8: File transfer
- [ ] Phase 9: UX polish & hardening

## Security Notice

⚠️ **This is an educational project**. While implementing strong cryptographic primitives, a full security audit is required before production use. Use with trusted peers only for testing and learning.

## License

MIT License - See LICENSE file for details

## Contributing

This is a learning project. Feel free to fork and experiment!

