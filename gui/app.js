// API Base URL
const API_BASE = '';

// State
let currentContact = null;
let contacts = [];
let messages = [];
let isConnected = false;
let eventSource = null;

// DOM Elements
const statusIndicator = document.getElementById('statusIndicator');
const statusText = document.getElementById('statusText');
const connectionPanel = document.getElementById('connectionPanel');
const contactsList = document.getElementById('contactsList');
const contactsContainer = document.getElementById('contactsContainer');
const welcomeScreen = document.getElementById('welcomeScreen');
const chatWindow = document.getElementById('chatWindow');
const chatTitle = document.getElementById('chatTitle');
const messagesContainer = document.getElementById('messagesContainer');
const messageInput = document.getElementById('messageInput');
const sendBtn = document.getElementById('sendBtn');
const connectBtn = document.getElementById('connectBtn');
const addContactBtn = document.getElementById('addContactBtn');
const addContactModal = document.getElementById('addContactModal');
const closeModalBtn = document.getElementById('closeModalBtn');
const submitContactBtn = document.getElementById('submitContactBtn');

// API Functions
async function apiCall(endpoint, method = 'GET', body = null) {
    try {
        const options = {
            method,
            headers: {
                'Content-Type': 'application/json',
            }
        };
        
        if (body) {
            options.body = JSON.stringify(body);
        }
        
        const response = await fetch(API_BASE + endpoint, options);
        const data = await response.json();
        return data;
    } catch (error) {
        console.error('API call failed:', error);
        return { error: error.message };
    }
}

async function checkStatus() {
    const status = await apiCall('/api/status');
    if (status.connected) {
        setConnected(true);
        await loadContacts();
    } else {
        setConnected(false);
    }
    return status;
}

async function connect(host, port) {
    const result = await apiCall('/api/connect', 'POST', { host, port });
    if (result.success) {
        setConnected(true);
        await loadContacts();
        startEventSource();
    } else {
        alert('Failed to connect: ' + (result.error || 'Unknown error'));
    }
    return result;
}

async function sendMessage(to, text) {
    const result = await apiCall('/api/send', 'POST', { to, text });
    if (result.success) {
        addMessage({ from: 'You', text, timestamp: Date.now(), sent: true });
        messageInput.value = '';
    } else {
        alert('Failed to send message: ' + (result.error || 'Unknown error'));
    }
    return result;
}

async function loadContacts() {
    const result = await apiCall('/api/contacts');
    if (result.contacts) {
        contacts = result.contacts;
        renderContacts();
        if (contacts.length > 0) {
            contactsList.style.display = 'flex';
        }
    }
}

async function addContact(name, pubkey) {
    const result = await apiCall('/api/contacts/add', 'POST', { name, pubkey });
    if (result.success) {
        await loadContacts();
        addContactModal.style.display = 'none';
        document.getElementById('contactName').value = '';
        document.getElementById('contactPubkey').value = '';
    } else {
        alert('Failed to add contact: ' + (result.error || 'Unknown error'));
    }
}

async function loadMessages() {
    const result = await apiCall('/api/messages');
    if (result.messages) {
        messages = result.messages;
        renderMessages();
    }
}

// UI Functions
function setConnected(connected) {
    isConnected = connected;
    const dot = statusIndicator.querySelector('.status-dot');
    if (connected) {
        dot.classList.add('connected');
        statusText.textContent = 'Connected';
        connectionPanel.style.display = 'none';
        messageInput.disabled = false;
        sendBtn.disabled = false;
    } else {
        dot.classList.remove('connected');
        statusText.textContent = 'Disconnected';
        connectionPanel.style.display = 'block';
        messageInput.disabled = true;
        sendBtn.disabled = true;
        if (eventSource) {
            eventSource.close();
            eventSource = null;
        }
    }
}

function renderContacts() {
    contactsContainer.innerHTML = '';
    contacts.forEach(contact => {
        const div = document.createElement('div');
        div.className = 'contact-item';
        div.innerHTML = `
            <div class="contact-name">${escapeHtml(contact.name)}</div>
            <div class="contact-status">Online</div>
        `;
        div.addEventListener('click', () => selectContact(contact));
        contactsContainer.appendChild(div);
    });
}

function selectContact(contact) {
    currentContact = contact;
    chatTitle.textContent = contact.name;
    
    // Update active state
    document.querySelectorAll('.contact-item').forEach(item => {
        item.classList.remove('active');
    });
    event.target.closest('.contact-item')?.classList.add('active');
    
    welcomeScreen.style.display = 'none';
    chatWindow.style.display = 'flex';
    
    // Load messages for this contact
    loadMessages();
}

function renderMessages() {
    messagesContainer.innerHTML = '';
    const filteredMessages = currentContact 
        ? messages.filter(m => m.from === currentContact.name || m.from === 'You')
        : messages;
    
    filteredMessages.forEach(msg => {
        addMessage(msg, false);
    });
    
    scrollToBottom();
}

function addMessage(msg, scroll = true) {
    const div = document.createElement('div');
    div.className = `message ${msg.sent || msg.from === 'You' ? 'sent' : 'received'}`;
    
    let content = escapeHtml(msg.text);
    if (!msg.sent && msg.from !== 'You') {
        content = `<div class="message-sender">${escapeHtml(msg.from)}</div>${content}`;
    }
    
    const time = new Date(msg.timestamp || Date.now()).toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
    div.innerHTML = `
        ${content}
        <div class="message-meta">${time}</div>
    `;
    
    messagesContainer.appendChild(div);
    
    if (scroll) {
        scrollToBottom();
    }
}

function scrollToBottom() {
    messagesContainer.scrollTop = messagesContainer.scrollHeight;
}

function escapeHtml(text) {
    const div = document.createElement('div');
    div.textContent = text;
    return div.innerHTML;
}

function startEventSource() {
    if (eventSource) {
        eventSource.close();
    }
    
    // Use polling for now (SSE implementation would go here)
    setInterval(async () => {
        if (isConnected) {
            await loadMessages();
        }
    }, 1000);
}

// Event Listeners
connectBtn.addEventListener('click', async () => {
    const host = document.getElementById('serverHost').value;
    const port = parseInt(document.getElementById('serverPort').value);
    await connect(host, port);
});

sendBtn.addEventListener('click', async () => {
    if (currentContact && messageInput.value.trim()) {
        await sendMessage(currentContact.name, messageInput.value.trim());
    }
});

messageInput.addEventListener('keypress', (e) => {
    if (e.key === 'Enter' && !e.shiftKey) {
        e.preventDefault();
        sendBtn.click();
    }
});

addContactBtn.addEventListener('click', () => {
    addContactModal.style.display = 'flex';
});

closeModalBtn.addEventListener('click', () => {
    addContactModal.style.display = 'none';
});

submitContactBtn.addEventListener('click', async () => {
    const name = document.getElementById('contactName').value.trim();
    const pubkey = document.getElementById('contactPubkey').value.trim();
    
    if (name && pubkey) {
        await addContact(name, pubkey);
    } else {
        alert('Please fill in both fields');
    }
});

// Close modal when clicking outside
addContactModal.addEventListener('click', (e) => {
    if (e.target === addContactModal) {
        addContactModal.style.display = 'none';
    }
});

// Initialize
checkStatus();
setInterval(checkStatus, 5000);  // Check status every 5 seconds

