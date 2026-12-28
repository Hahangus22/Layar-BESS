// State & Global Variables
let mqttClient = null;
let lastDataTime = 0;
let dataTimeoutInterval = null;
const TELEMETRY_TIMEOUT_MS = 10000; // 10 seconds timeout for BESS disconnect

// Default Connection Settings
const defaultSettings = {
    host: 'mqtt.elbisolo.id',
    port: '1883',
    path: '',
    ssl: 'false',
    user: 'dev',
    pass: 'administrator',
    topic: 'BESS-10KW/sensor-dev'
};

// Initialize Dashboard on Page Load
document.addEventListener('DOMContentLoaded', () => {
    loadSettings();
    initCellsGrid();
    connectMQTT();
    
    // Start timeout monitor
    startDataTimeoutMonitor();
});

// Load Settings from LocalStorage or Defaults
function loadSettings() {
    const host = localStorage.getItem('mqtt_host') || defaultSettings.host;
    const port = localStorage.getItem('mqtt_port') || defaultSettings.port;
    const path = localStorage.getItem('mqtt_path') || defaultSettings.path;
    const ssl = localStorage.getItem('mqtt_ssl') || defaultSettings.ssl;
    const user = localStorage.getItem('mqtt_user') || defaultSettings.user;
    const pass = localStorage.getItem('mqtt_pass') || defaultSettings.pass;
    const topic = localStorage.getItem('mqtt_topic') || defaultSettings.topic;

    document.getElementById('mqtt-host').value = host;
    document.getElementById('mqtt-port').value = port;
    document.getElementById('mqtt-path').value = path;
    document.getElementById('mqtt-ssl').value = ssl;
    document.getElementById('mqtt-user').value = user;
    document.getElementById('mqtt-pass').value = pass;
    document.getElementById('mqtt-topic').value = topic;
    
    document.getElementById('footer-broker-url').innerText = `${host}:${port}${path}`;
}

// Save Settings and Reconnect
function saveAndReconnect(event) {
    event.preventDefault();
    
    const host = document.getElementById('mqtt-host').value.trim();
    const port = document.getElementById('mqtt-port').value.trim();
    const path = document.getElementById('mqtt-path').value.trim();
    const ssl = document.getElementById('mqtt-ssl').value;
    const user = document.getElementById('mqtt-user').value.trim();
    const pass = document.getElementById('mqtt-pass').value.trim();
    const topic = document.getElementById('mqtt-topic').value.trim();

    localStorage.setItem('mqtt_host', host);
    localStorage.setItem('mqtt_port', port);
    localStorage.setItem('mqtt_path', path);
    localStorage.setItem('mqtt_ssl', ssl);
    localStorage.setItem('mqtt_user', user);
    localStorage.setItem('mqtt_pass', pass);
    localStorage.setItem('mqtt_topic', topic);

    document.getElementById('footer-broker-url').innerText = `${host}:${port}${path}`;
    toggleSettings(); // Collapse panel after saving
    
    connectMQTT();
}

// Toggle Settings Form Collapse
function toggleSettings() {
    const card = document.getElementById('settings-card');
    const icon = document.getElementById('settings-toggle-icon');
    if (card.classList.contains('collapsed')) {
        card.classList.remove('collapsed');
        icon.innerText = '▲';
    } else {
        card.classList.add('collapsed');
        icon.innerText = '▼';
    }
}

// Connect to MQTT Broker via Websocket
function connectMQTT() {
    const host = document.getElementById('mqtt-host').value.trim();
    const port = parseInt(document.getElementById('mqtt-port').value.trim());
    const path = document.getElementById('mqtt-path').value.trim();
    const ssl = document.getElementById('mqtt-ssl').value === 'true';
    const user = document.getElementById('mqtt-user').value.trim();
    const pass = document.getElementById('mqtt-pass').value.trim();
    
    // Update status badge
    updateMqttStatus('connecting', 'Connecting...');
    
    if (mqttClient) {
        try {
            mqttClient.disconnect();
        } catch (e) {
            console.log("Disconnecting previous client error: ", e);
        }
    }
    
    const clientId = 'bess_web_' + Math.random().toString(16).substr(2, 8);
    mqttClient = new Paho.MQTT.Client(host, port, path, clientId);
    
    // Set callback handlers
    mqttClient.onConnectionLost = onConnectionLost;
    mqttClient.onMessageArrived = onMessageArrived;
    
    const connectOptions = {
        timeout: 5,
        useSSL: ssl,
        onSuccess: onConnectSuccess,
        onFailure: onConnectFailure,
        keepAliveInterval: 30
    };
    
    if (user !== "") {
        connectOptions.userName = user;
    }
    if (pass !== "") {
        connectOptions.password = pass;
    }
    
    console.log(`Connecting to MQTT at ${host}:${port}${path}...`);
    try {
        mqttClient.connect(connectOptions);
    } catch (err) {
        console.error("MQTT connection error: ", err);
        updateMqttStatus('disconnected', 'Connection Error');
        setTimeout(connectMQTT, 5000);
    }
}

function onConnectSuccess() {
    console.log("MQTT Connection Succeeded.");
    updateMqttStatus('connected', 'MQTT Connected');
    
    const topic = document.getElementById('mqtt-topic').value.trim();
    console.log(`Subscribing to topic: ${topic}`);
    mqttClient.subscribe(topic);
}

function onConnectFailure(responseObject) {
    console.error("MQTT Connection Failed: ", responseObject.errorMessage);
    updateMqttStatus('disconnected', 'MQTT Connection Failed');
    setTimeout(connectMQTT, 5000); // Try to reconnect in 5s
}

function onConnectionLost(responseObject) {
    if (responseObject.errorCode !== 0) {
        console.warn("MQTT Connection Lost: " + responseObject.errorMessage);
        updateMqttStatus('disconnected', 'MQTT Reconnecting...');
        setTimeout(connectMQTT, 5000); // Try to reconnect in 5s
    }
}

// Update MQTT Badge State
function updateMqttStatus(status, text) {
    const badge = document.getElementById('mqtt-status-badge');
    const label = document.getElementById('mqtt-status-text');
    
    badge.className = 'status-badge ' + status;
    label.innerText = text;
}

// Handle Incoming MQTT messages
function onMessageArrived(message) {
    const topic = message.destinationName;
    const payload = message.payloadString;
    
    console.log(`Message arrived [${topic}]`);
    
    try {
        const payloadJson = JSON.parse(payload);
        
        // Display Raw JSON
        document.getElementById('val-raw-json').innerText = JSON.stringify(payloadJson, null, 2);
        
        // Process BESS Telemetry Data
        processTelemetry(payloadJson);
    } catch (e) {
        console.error("Error parsing payload JSON: ", e);
    }
}

// Initialize placeholders for 16 cells in grid
function initCellsGrid() {
    const container = document.getElementById('cells-container');
    container.innerHTML = '';
    
    for (let i = 1; i <= 16; i++) {
        const box = document.createElement('div');
        box.className = 'cell-box';
        box.id = `cell-card-${i}`;
        box.innerHTML = `
            <span class="cell-num">CELL ${i}</span>
            <span class="cell-val" id="cell-v-${i}">-- mV</span>
            <div class="cell-bar"><div class="cell-fill" id="cell-fill-${i}" style="width: 0%"></div></div>
        `;
        container.appendChild(box);
    }
}

// Process Telemetry Payload and Update UI
function processTelemetry(json) {
    // Check if the payload is in the expected BESS format
    if (!json.device_id || !json.data) {
        console.warn("Telemetry format not matching expected structure.");
        return;
    }
    
    // Reset Data Timeout Timer
    lastDataTime = Date.now();
    updateBessStatus(true);
    
    // System Information
    document.getElementById('val-device-id').innerText = json.device_id;
    document.getElementById('val-hw').innerText = json.hw || 'N/A';
    document.getElementById('val-net').innerText = json.net || 'N/A';
    document.getElementById('val-last-updated').innerText = new Date().toLocaleTimeString();
    
    const bmsData = json.data.bms && json.data.bms[0];
    if (bmsData) {
        // SOC & SOH
        const soc = parseInt(bmsData.soc) || 0;
        const soh = parseInt(bmsData.soh) || 0;
        
        document.getElementById('val-soc').innerText = soc;
        document.getElementById('val-soh').innerText = soh;
        
        // Update Gauge Progress Bar (circumference = 283)
        const socOffset = 283 - (283 * soc) / 100;
        const sohOffset = 283 - (283 * soh) / 100;
        document.getElementById('soc-progress').style.strokeDashoffset = socOffset;
        document.getElementById('soh-progress').style.strokeDashoffset = sohOffset;
        
        // Electrical Specs
        const vpack = parseFloat(bmsData.vpack) || 0.0;
        const ipack = parseFloat(bmsData.ipack) || 0.0;
        const power = (vpack * ipack) / 1000.0; // kW
        
        document.getElementById('val-vpack').innerText = vpack.toFixed(2);
        document.getElementById('val-ipack').innerText = ipack.toFixed(2);
        document.getElementById('val-power').innerText = Math.abs(power).toFixed(3);
        
        // Update Spec Item Icon for Power flow direction
        const powerLabel = document.querySelector('.spec-item:nth-child(3) .label');
        if (ipack < 0) {
            powerLabel.innerText = "Power Discharge";
            document.querySelector('.spec-item:nth-child(3) .icon').innerText = "🔋";
        } else if (ipack > 0) {
            powerLabel.innerText = "Power Charge";
            document.querySelector('.spec-item:nth-child(3) .icon').innerText = "🔌";
        } else {
            powerLabel.innerText = "Power Output";
            document.querySelector('.spec-item:nth-child(3) .icon').innerText = "⚡";
        }
        
        // Temperature Sensors
        const temps = bmsData.temp || [];
        for (let i = 0; i < 4; i++) {
            const valEl = document.getElementById(`val-temp-${i+1}`);
            const boxEl = valEl ? valEl.parentElement : null;
            if (valEl) {
                const tempVal = temps[i] !== undefined ? temps[i] : '--';
                valEl.innerText = `${tempVal}°C`;
                
                // Styling based on high temperature alert
                if (boxEl) {
                    if (typeof tempVal === 'number' && tempVal > 45) {
                        boxEl.classList.add('hot');
                    } else {
                        boxEl.classList.remove('hot');
                    }
                }
            }
        }
        
        // Cell Voltages (16 Cells)
        const cellVoltages = bmsData.cell_voltage || [];
        let minCell = 9999;
        let maxCell = 0;
        
        for (let i = 1; i <= 16; i++) {
            const cellVal = cellVoltages[i-1];
            const valEl = document.getElementById(`cell-v-${i}`);
            const cardEl = document.getElementById(`cell-card-${i}`);
            const fillEl = document.getElementById(`cell-fill-${i}`);
            
            if (cellVal !== undefined) {
                valEl.innerText = `${cellVal} mV`;
                
                // Track min and max cells
                if (cellVal < minCell) minCell = cellVal;
                if (cellVal > maxCell) maxCell = cellVal;
                
                // Calculate fill percentage relative to normal cell range (2500 - 3650 mV)
                let pct = ((cellVal - 2500) / (3600 - 2500)) * 100;
                pct = Math.max(0, Math.min(100, pct));
                if (fillEl) fillEl.style.width = `${pct}%`;
                
                // Style cell cards based on thresholds
                if (cardEl) {
                    cardEl.className = 'cell-box';
                    if (cellVal < 3000) {
                        cardEl.classList.add('danger');
                    } else if (cellVal < 3200) {
                        cardEl.classList.add('warning');
                    } else {
                        cardEl.classList.add('good');
                    }
                }
            } else {
                valEl.innerText = `-- mV`;
                if (fillEl) fillEl.style.width = `0%`;
                if (cardEl) cardEl.className = 'cell-box';
            }
        }
        
        // Cell Stats
        if (minCell !== 9999 && maxCell !== 0) {
            const minV = (minCell / 1000).toFixed(3);
            const maxV = (maxCell / 1000).toFixed(3);
            const delta = maxCell - minCell;
            
            document.getElementById('val-cell-min').innerText = `${minV} V`;
            document.getElementById('val-cell-max').innerText = `${maxV} V`;
            document.getElementById('val-cell-delta').innerText = `${delta} mV`;
        }
    }
    
    // Location Data
    const loc = json.data.loc;
    if (loc) {
        document.getElementById('val-lat').innerText = loc.lat || '0.0000000';
        document.getElementById('val-long').innerText = loc.long || '0.0000000';
        document.getElementById('val-alt').innerText = `${loc.alt || 0} m`;
        document.getElementById('val-speed').innerText = `${loc.speed || 0} km/h`;
        
        if (loc.accuracy) {
            document.getElementById('val-pdop').innerText = loc.accuracy.pdop || '--';
            document.getElementById('val-hdop').innerText = loc.accuracy.hdop || '--';
            document.getElementById('val-vdop').innerText = loc.accuracy.vdop || '--';
        }
    }
}

// Update BESS Status and toggle warning overlay
function updateBessStatus(isOnline) {
    const badge = document.getElementById('bess-status-badge');
    const text = document.getElementById('bess-status-text');
    const overlay = document.getElementById('bess-disconnect-overlay');
    
    if (isOnline) {
        badge.className = 'status-badge online';
        text.innerText = 'BESS Online';
        overlay.classList.remove('active');
    } else {
        badge.className = 'status-badge offline';
        text.innerText = 'BESS Disconnect';
        overlay.classList.add('active');
    }
}

// Timeout monitor checking if BESS goes quiet
function startDataTimeoutMonitor() {
    if (dataTimeoutInterval) clearInterval(dataTimeoutInterval);
    
    dataTimeoutInterval = setInterval(() => {
        if (lastDataTime === 0 || (Date.now() - lastDataTime > TELEMETRY_TIMEOUT_MS)) {
            // No telemetry received or exceeded timeout threshold
            updateBessStatus(false);
        }
    }, 1000);
}

// Copy Raw JSON to Clipboard
function copyRawJson() {
    const rawPre = document.getElementById('val-raw-json');
    const text = rawPre.innerText;
    
    navigator.clipboard.writeText(text).then(() => {
        const btn = document.querySelector('.btn-copy');
        btn.innerText = 'Copied!';
        setTimeout(() => {
            btn.innerText = 'Copy JSON';
        }, 1500);
    }).catch(err => {
        console.error('Failed to copy text: ', err);
    });
}
