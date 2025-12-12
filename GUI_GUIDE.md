# Running Lament with GUI

This guide explains how to run the Lament E2EE chat application with the web-based GUI.

## Prerequisites

1. **Build the project** (if not already done):
   ```bash
   make clean
   make all
   ```

   This will create:
   - `bin/lament-server` - The chat server
   - `bin/lament-cli` - The terminal client (optional)
   - `bin/lament-gui` - The GUI client

2. **Ensure GUI files exist**:
   Make sure the `gui/` directory exists in the project root and contains:
   - `gui/index.html`
   - `gui/style.css`
   - `gui/app.js`

## Running the Server

1. **Start the chat server** in one terminal:
   ```bash
   ./bin/lament-server --port 9000
   ```

   You should see:
   ```
   [INFO] Starting Lament E2EE Chat Server
   [INFO] Server listening on port 9000
   [INFO] Server running...
   ```

## Running the GUI Client

1. **Start the GUI client** in another terminal (or same terminal if running server in background):
   ```bash
   ./bin/lament-gui --name YourName
   ```

   Replace `YourName` with your desired username (e.g., `alice`, `bob`, `sun-tzu`).

   You should see:
   ```
   [INFO] Starting Lament E2EE Chat GUI Client
   [INFO] HTTP server initialized on port 8080, serving from ./gui
   
   ========================================
     Lament E2EE Chat GUI
     Open your browser and go to:
     http://localhost:8080
   ========================================
   ```

2. **Open your web browser** and navigate to:
   ```
   http://localhost:8080
   ```

## Using the GUI

### 1. Connect to Server

In the browser interface:
1. You'll see a connection panel in the sidebar
2. Enter the server details:
   - **Host**: `localhost` (or the server's IP address)
   - **Port**: `9000` (or whatever port your server is using)
3. Click **"Connect"** button
4. The status indicator should turn green and show "Connected"

### 2. Add Contacts

Before you can message someone, you need to add them as a contact:

1. Click the **"+"** button in the contacts header
2. In the modal that appears:
   - Enter the **contact name** (must match their username)
   - Enter their **public key** (64-character hex string)
3. Click **"Add"**

**To get someone's public key:**
- They need to share their public key with you
- They can get it by running: `./bin/lament-cli` (it shows after key generation)
- Or from `~/.lament/id_public.key` file

### 3. Send Messages

1. **Select a contact** from the sidebar (click on their name)
2. Type your message in the input field at the bottom
3. Press **Enter** or click **"Send"**

### 4. Receive Messages

- Messages from contacts will appear in the chat window automatically
- Sent messages appear on the right (green), received messages on the left (white)
- Each message shows the sender name and timestamp

## Example: Two Users Chatting

### Terminal 1 (Server):
```bash
./bin/lament-server --port 9000
```

### Terminal 2 (Alice's GUI):
```bash
./bin/lament-gui --name alice
```
Then open browser to `http://localhost:8080` and connect to `localhost:9000`

### Terminal 3 (Bob's GUI):
```bash
./bin/lament-gui --name bob --port 8081
```
Then open another browser (or incognito window) to `http://localhost:8081` and connect to `localhost:9000`

**Note:** If running multiple GUI clients on the same machine, use different ports:
- First GUI: `./bin/lament-gui --name alice --port 8080` (default)
- Second GUI: `./bin/lament-gui --name bob --port 8081`

## Sharing Public Keys

To chat with someone, you both need each other's public keys:

1. **Get your public key**:
   - Check `~/.lament/id_public.key` (on Unix/Mac)
   - Or `C:\Users\YourUsername\.lament\id_public.key` (on Windows)
   - Or it's displayed when keys are first generated

2. **Share it securely** with the person you want to chat with (via email, another messaging app, etc.)

3. **Add their public key** as a contact in the GUI

## Troubleshooting

### GUI won't load / 404 errors
- Make sure you're running `lament-gui` from the project root directory
- Check that `gui/` directory exists and contains the HTML/CSS/JS files
- Try copying `gui/` directory to `bin/gui/` if running from `bin/` directory

### Can't connect to server
- Make sure the server is running first
- Check that the host and port are correct
- Verify firewall isn't blocking the connection

### Messages not decrypting
- Make sure you've added the sender as a contact with their correct public key
- Both users must have each other's public keys added as contacts
- Verify the public key is exactly 64 hex characters (128 hex digits)

### GUI crashes on startup
- Rebuild: `make clean && make all`
- Check that libsodium is properly installed
- Try running with `--port` to use a different port

## Command Line Options

### lament-gui
```
Usage: ./bin/lament-gui [OPTIONS]

Options:
  --port PORT    HTTP server port (default: 8080)
  --name NAME    Your username (default: User)
  --help, -h     Show this help message
```

### lament-server
```
Usage: ./bin/lament-server [OPTIONS]

Options:
  --port PORT    Server port (default: 9000)
  --help, -h     Show this help message
```

## GUI Features

- ✅ WhatsApp-like modern interface
- ✅ Real-time message updates
- ✅ Contact management
- ✅ End-to-end encrypted messaging
- ✅ Connection status indicator
- ✅ Message timestamps
- ✅ Responsive design

Enjoy secure chatting! 🔐💬

