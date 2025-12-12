# Quick Start Guide

## Step 1: Install Dependencies

### Linux (Ubuntu/Debian)
```bash
sudo apt-get install build-essential libsodium-dev
```

### macOS
```bash
brew install libsodium
```

### Windows
Download libsodium from https://download.libsodium.org/ or use MSYS2:
```bash
pacman -S mingw-w64-x86_64-libsodium
```

## Step 2: Build

```bash
make clean
make all
```

This creates:
- `bin/lament-server` - The relay server
- `bin/lament-cli` - The client

## Step 3: Generate Your Keys

```bash
./bin/lament-cli gen-keys
```

This creates `~/.lament/id_private.key` and shows your public key.

## Step 4: Start the Server (Terminal 1)

```bash
./bin/lament-server --port 9000
```

You should see:
```
[INFO] Starting Lament E2EE Chat Server
[INFO] Server listening on port 9000
[INFO] Server running...
```

## Step 5: Start Client 1 (Terminal 2)

```bash
./bin/lament-cli --name Alice
```

## Step 6: Start Client 2 (Terminal 3)

```bash
./bin/lament-cli --name Bob
```

## How Two People Can Communicate

### Complete Setup Process

Follow these steps to enable secure communication between two users (Alice and Bob):

#### 1. Both Users Generate Keys

**On Alice's machine:**
```bash
./bin/lament-cli gen-keys
# Save the public key that's displayed (e.g., a1b2c3d4e5f6...)
```

**On Bob's machine:**
```bash
./bin/lament-cli gen-keys
# Save the public key that's displayed (e.g., f6e5d4c3b2a1...)
```

#### 2. Exchange Public Keys

Alice and Bob need to exchange their public keys through a **trusted channel** (in person, via another secure messenger, etc.).

**Alice's public key:** `a1b2c3d4e5f6...` (64 hex characters)  
**Bob's public key:** `f6e5d4c3b2a1...` (64 hex characters)

#### 3. Start the Server

On one machine or a shared server:
```bash
./bin/lament-server --port 9000
```

**Note:** For internet communication, you'll need to:
- Open port 9000 in your firewall
- Use the server's public IP address (not localhost)
- Or deploy the server on a cloud VPS

#### 4. Alice Connects and Adds Bob

**Alice's client:**
```bash
./bin/lament-cli --name Alice
```

In the CLI:
```
alice> /show-pubkey
# Share this key with Bob through a trusted channel

alice> /connect localhost:9000
# (or use the server's IP address if remote)

alice> /add contact Bob f6e5d4c3b2a1...
# Add Bob's public key

alice> /contacts
# Verify Bob is in your contacts list

alice> /msg Bob Hello Bob! This is encrypted!
```

#### 5. Bob Connects and Adds Alice

**Bob's client:**
```bash
./bin/lament-cli --name Bob
```

In the CLI:
```
bob> /show-pubkey
# Share this key with Alice through a trusted channel

bob> /connect localhost:9000
# (or use the server's IP address if remote)

bob> /add contact Alice a1b2c3d4e5f6...
# Add Alice's public key

bob> /contacts
# Verify Alice is in your contacts list

bob> /msg Alice Hi Alice! Messages are encrypted end-to-end!
```

#### 6. Exchange Messages

Now both users can send encrypted messages:

**Alice:**
```
alice> /msg Bob How are you doing?
Message sent to Bob
```

**Bob (message appears automatically):**
```
[Alice]: How are you doing?
bob> /msg Alice Great! The encryption is working!
Message sent to Alice
```

### Key Commands Reference

```
/help              - Show help
/gen-keys          - Generate identity keys (run once)
/show-pubkey       - Display your public key (share with contacts)
/connect <host:port> - Connect to server
/add contact <name> <pubkey_hex> - Add a contact's public key
/contacts          - List all contacts
/msg <name> <text> - Send encrypted message to contact
/quit              - Exit
```

### Security Notes

✅ **End-to-End Encryption:** Messages are encrypted with ChaCha20-Poly1305  
✅ **Perfect Forward Secrecy:** Ephemeral keys used per session  
✅ **Message Signing:** Messages are signed with Ed25519 for authentication  
✅ **Zero-Knowledge Server:** Server cannot read message contents (only routes encrypted envelopes)

⚠️ **Important:**
- **Public Key Exchange:** Share public keys through a trusted channel before first use
- **Verify Keys:** Compare key fingerprints if possible (first/last 8 characters)
- **Server Trust:** Server only routes messages; cannot decrypt them
- **Network Security:** For production use, consider using TLS between client and server

### Troubleshooting Two-Person Communication

**Messages not received:**
- Verify both clients are connected (`/connect` successful)
- Check that contacts are added correctly (`/contacts`)
- Ensure public keys match exactly (case-sensitive hex)
- Check server logs for routing errors

**Decryption fails:**
- Verify contact's public key was entered correctly
- Make sure both users generated keys with `/gen-keys`
- Check that handshake completed successfully (see connection logs)

**Connection issues:**
- For remote connections, use server's public IP, not `localhost`
- Check firewall rules (port 9000 must be open)
- Verify server is running and accessible

### Example Complete Session

**Alice's Side:**
```bash
$ ./bin/lament-cli --name Alice
alice> /connect 192.168.1.100:9000
Connected! Performing handshake...
Handshake complete! Ready to send encrypted messages.
alice> /add contact Bob f6e5d4c3b2a1a2b3c4d5e6f7a8b9c0d1e2f3a4b5c6d7e8f9a0b1c2d3e4f5f6
Contact Bob added successfully
alice> /msg Bob Hello from Alice!
Message sent to Bob

[Bob]: Hi back! This is working great!
alice> /quit
```

**Bob's Side:**
```bash
$ ./bin/lament-cli --name Bob
bob> /connect 192.168.1.100:9000
Connected! Performing handshake...
Handshake complete! Ready to send encrypted messages.
bob> /add contact Alice a1b2c3d4e5f6a7b8c9d0e1f2a3b4c5d6e7f8a9b0c1d2e3f4a5b6c7d8e9f0a1
Contact Alice added successfully

[Alice]: Hello from Alice!
bob> /msg Alice Hi back! This is working great!
Message sent to Alice
bob> /quit
```

This demonstrates a complete encrypted conversation between two users! 🔒

## Testing Locally

To test the basic server:
```bash
# Terminal 1
./bin/lament-server --port 9000

# Terminal 2
telnet localhost 9000
# Type a message and press Enter - server will echo it back
```

## Troubleshooting

**libsodium not found:**
```bash
# Check installation
pkg-config --libs libsodium

# If not found, install:
sudo apt-get install libsodium-dev  # Ubuntu/Debian
brew install libsodium              # macOS
```

**Compilation errors:**
- Ensure you have GCC/Clang installed
- Check that libsodium headers are accessible
- Try: `make clean && make all`

**Connection refused:**
- Ensure server is running
- Check firewall settings
- Verify port is not in use: `netstat -an | grep 9000`

