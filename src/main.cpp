#include <Arduino.h>
#include "bess_tft.h"
#include "rs485.h"
#include "bms.h"
#include "inverter.h"
#include "wifi_mqtt.h"
#include "modbus_task.h"
// #include "amethyst.h"

// ============================================
// Pin Definitions for Buttons
// ============================================
#define PIN_BUTTON_ENTER 18
#define PIN_BUTTON_BACK  5
#define PIN_BUTTON_UP    19
#define PIN_BUTTON_DOWN  23

// (Backlight control pin TFT_BL removed as it is not used)


// ============================================
// Objects Initialization
// ============================================
BessTFT myTft;
#define RealSerial Serial

void handleButtonPress(bool enter, bool back, bool up, bool down);
void sendBmsResetCommand();
void processSerialCommand(String cmd);


// BMS telemetry variables are defined in bms.cpp and declared extern in bms.h

// ============================================
// TFT-RS485 Pin Share Control Helpers
// ============================================
void startTftWrite() {
  digitalWrite(33, LOW); // Select TFT CS (Active LOW)
}

void endTftWrite() {
  digitalWrite(33, HIGH); // Deselect TFT CS
}

// ============================================
// Timing & Control Variables
// ============================================
unsigned long lastDisplayUpdate = 0;
const unsigned long displayUpdateInterval = 250;  // 250ms for fast real-time update
unsigned long lastBtnTime = 0;                     // Global physical button debounce timer

// BMS modbus variables are now defined in bms.cpp

// ============================================
// Page & Touch State
// ============================================
int currentPage = 0;      // 0: Dashboard (Gauges), 1: Cells Grid
bool showModal = false;   // State detail modal (only in Cells page)
int modalType = 0;        // 1: Cell, 2: Temp
int modalId = 0;          // ID 1-16 or 1-4
bool isBooting = true;    // Booting/starting screen phase
unsigned long bootStartTime = 0; // Timestamp when boot/logo phase started

// ============================================
// Preferences & System Settings Variables
// ============================================
#include <Preferences.h>
Preferences preferences;
bool localDebugEnabled = true;  // Toggle to enable/disable local serial debugging spam

// --- LOGIKA SLEEP MODE ---
bool isSleeping = false;
unsigned long lastActivityTime = 0;
const unsigned long sleepTimeout = 60000;    // 10 seconds timeout

// --- LOGIKA ANIMASI JALUR SIRKUIT ---
unsigned long lastAnimUpdate = 0;
const unsigned long animInterval = 80;       // Update every 80ms
int animStep = 0;
int prev_x1 = 0, prev_y1 = 0;
int prev_x2 = 0, prev_y2 = 0;
int prev_x3 = 0, prev_y3 = 0;
int prev_x4 = 0, prev_y4 = 0;

// ============================================
// Functions Declarations
// ============================================
void goToSleep();
void wakeUp();
// Telemetry and Modbus functions are declared in bms.h and inverter.h

void setup() {
  Serial.begin(115200);
  Serial.println("Initializing BESS Integrated System (Wi-Fi Removed)...");

  // (Backlight control initialization removed as it is not used)

  // 1. Initialize Display
  pinMode(33, OUTPUT);
  digitalWrite(33, HIGH); // Keep display deselected initially
  myTft.init();
  Serial.println("TFT Display initialized.");
  
  // Initialize physical buttons
  pinMode(PIN_BUTTON_ENTER, INPUT_PULLUP);
  pinMode(PIN_BUTTON_BACK, INPUT_PULLUP);
  pinMode(PIN_BUTTON_UP, INPUT_PULLUP);
  pinMode(PIN_BUTTON_DOWN, INPUT_PULLUP);
  
  // Initialize Preferences and load System Debug settings
  preferences.begin("sys_config", false);
  localDebugEnabled = preferences.getBool("localDebug", true); // Default to true
  preferences.end();
  Serial.printf("Local Debug Logging: %s\n", localDebugEnabled ? "ENABLED" : "DISABLED");

  // Initialize communication background tasks
  initWiFiMQTT();
  initModbusTask();

  // 4. Initialize Amethyst Network Client (Disabled)
  /*
  amethyst.init();
  if (currentNetMode == 1) {
    amethyst.enqueueCommand("AT+NETMODE=1");
  } else {
    amethyst.enqueueCommand("AT+NETMODE=2");
  }
  */

  // Initialize display data placeholders
  for (int i = 0; i < 24; i++) {
    batVCell[i] = 3300; // 3.3V default placeholder
  }
  for (int i = 0; i < 16; i++) {
    cells[i] = 3.300;
  }
  batTemp[0] = 28; // 28C default placeholder
  for (int i = 0; i < 4; i++) {
    cell_temps[i] = 28.0;
  }

  // Render starting screen during boot phase
  startTftWrite();
  myTft.drawBootScreen();
  endTftWrite();

  lastActivityTime = millis();
  lastValidModbusTime = millis();
  Serial.println("Setup Completed. Running Loop...");
}

void loop() {
  unsigned long now = millis();

  // Exit boot screen phase after 5 seconds
  if (isBooting && now - bootStartTime >= 3000) {
    isBooting = false;
    startTftWrite();
    if (currentPage == 0) {
      myTft.drawStaticDashboard();
      float power = (batVPack * batCurrent) / 1000.0;
      myTft.updateDashboard(batVPack, batCurrent, batSOC, batSOH, cell_temps[0], power, bmsOnline, true);
    } else {
      myTft.drawStaticCells(cells);
      if (modalType != 0) {
        myTft.highlightCell(modalType, modalId);
      }
      myTft.updateCells(cells, cell_temps, true);
      if (showModal) {
        myTft.drawModal(modalType, modalId, cells, cell_temps);
      }
    }
    endTftWrite();
    lastActivityTime = now; // Reset activity timer
  }


  // Pass-through & Manual Command Parser:
  // Forward PC Serial input to Amethyst module directly.
  static String serialInputBuffer = "";
  static unsigned long lastCharTime = 0;
  while (Serial.available() > 0) {
    char c = Serial.read();
    now = millis();
    lastCharTime = now;
    
    // Echo the character back to the Serial Monitor so the user knows they are typing
    RealSerial.write(c);
    
    if (c == '\n' || c == '\r') {
      if (serialInputBuffer.length() > 0) {
        processSerialCommand(serialInputBuffer);
        serialInputBuffer = "";
      }
    } else {
      if (c >= 32 && c <= 126) { // Only append printable ASCII characters
        if (serialInputBuffer.length() < 128) {
          serialInputBuffer += c;
        }
      }
    }
  }

  // Timeout flush: if there is text in the buffer and no new characters for 1000ms,
  // process it as a command (handles "No line ending" in serial monitor)
  if (serialInputBuffer.length() > 0 && (now - lastCharTime > 1000)) {
    processSerialCommand(serialInputBuffer);
    serialInputBuffer = "";
  }

  // Update non-blocking Amethyst state machine (Disabled)
  // amethyst.update();

  // Update telemetry and SD logging periodically (every 1 second)
  if (now - lastDisplayUpdate >= displayUpdateInterval) {
    lastDisplayUpdate = now;
    updateTelemetryData();
    
    // SD Card logging removed
    // Update display only if awake and not booting
    if (!isSleeping && !isBooting) {
      startTftWrite();
      if (currentPage == 0) {
        float power = (batVPack * batCurrent) / 1000.0;
        myTft.updateDashboard(batVPack, batCurrent, batSOC, batSOH, cell_temps[0], power, bmsOnline, false);
      } else if (currentPage == 1) {
        if (!showModal) {
          myTft.updateCells(cells, cell_temps);
        } else {
          myTft.updateModalContent(modalType, modalId, cells, cell_temps);
        }
      }
      endTftWrite();
    }
  }

  // Circuit path animation enabled (caching makes parallel bus overhead very low now)
  if (!isSleeping && !isBooting && currentPage == 0 && (now - lastAnimUpdate >= animInterval)) {
    lastAnimUpdate = now;
    startTftWrite();
    myTft.updateCircuitAnimation(animStep, prev_x1, prev_y1, prev_x2, prev_y2, prev_x3, prev_y3, prev_x4, prev_y4);
    endTftWrite();
  }

  // Check inactivity timeout for Sleep Mode
  if (!isSleeping && (now - lastActivityTime >= sleepTimeout)) {
    goToSleep();
  }

  // Check physical buttons press
  const unsigned long btnDebounce = 250; // 250ms debounce
  
  if (!isBooting) {
    bool enterPressed = (digitalRead(PIN_BUTTON_ENTER) == LOW);
    bool backPressed = (digitalRead(PIN_BUTTON_BACK) == LOW);
    bool upPressed = (digitalRead(PIN_BUTTON_UP) == LOW);
    bool downPressed = (digitalRead(PIN_BUTTON_DOWN) == LOW);
    
    if (now - lastBtnTime >= btnDebounce) {
      if (enterPressed || backPressed || upPressed || downPressed) {
        lastBtnTime = now;
        lastActivityTime = now; // Reset sleep timer
        
        if (isSleeping) {
          wakeUp();
        } else {
          handleButtonPress(enterPressed, backPressed, upPressed, downPressed);
        }
      }
    }
  }
}

// BMS Modbus implementation has been moved to bms.cpp

// BMS reset command has been moved to bms.cpp

void processSerialCommand(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;

  if (cmd.equalsIgnoreCase("AT+DEBUG=1")) {
    localDebugEnabled = true;
    preferences.begin("sys_config", false);
    preferences.putBool("localDebug", true);
    preferences.end();
    RealSerial.println("\n[System] Serial output logging: ENABLED");
  } 
  else if (cmd.equalsIgnoreCase("AT+DEBUG=0")) {
    localDebugEnabled = false;
    preferences.begin("sys_config", false);
    preferences.putBool("localDebug", false);
    preferences.end();
    RealSerial.println("\n[System] Serial output logging: DISABLED");
  }
  else if (cmd.equalsIgnoreCase("AT+RESETBMS") || cmd.equalsIgnoreCase("AT+RESET") || cmd.equalsIgnoreCase("RESET")) {
    sendBmsResetCommand();
    RealSerial.println("\n[System] BMS Reset Command (0x01) sent via Serial command!");
  }
  else {
    RealSerial.printf("\n[System] Unknown command: %s\n", cmd.c_str());
  }
}

// ============================================
// Sleep Mode Transitions
// ============================================
void goToSleep() {
  isSleeping = true;
  
  startTftWrite();
  myTft.clearScreen(); // Draw a black screen
  // Do NOT send the sleep command to the LCD controller. Putting the controller to sleep 
  // turns the pixels transparent/white on normally-white screens when the backlight is always ON.
  // myTft.sleep(); 
  endTftWrite();
  
  prev_x1 = 0; // Reset animation coordinates
  Serial.println("LCD entered Sleep Mode (Black screen saver).");
}

void wakeUp() {
  startTftWrite();
  // Show boot screen first when waking up
  myTft.drawBootScreen();
  endTftWrite();
  
  prev_x1 = 0;
  isBooting = true;
  bootStartTime = millis();
  isSleeping = false;
  lastActivityTime = millis();
  Serial.println("LCD woken up, showing boot screen.");
}

// updateTelemetryData has been moved to bms.cpp

// ============================================
// Physical Button Operations Handler
// ============================================
void handleButtonPress(bool enter, bool back, bool up, bool down) {
  if (currentPage == 0) {
    if (up && down) {
      resetWiFiCredentials();
      Serial.println("Buttons: UP + DOWN combo pressed on Dashboard. WiFi credentials reset triggered!");
    } else if (enter) {
      currentPage = 1;
      showModal = false;
      prev_x1 = 0;
      if (modalType == 0) {
        modalType = 1;
        modalId = 1;
      }
      
      startTftWrite();
      myTft.drawStaticCells(cells);
      myTft.highlightCell(modalType, modalId);
      myTft.updateCells(cells, cell_temps, true);
      endTftWrite();
      
      Serial.println("Buttons: Navigated to Cells Page.");
    }
  } else if (currentPage == 1) {
    if (showModal) {
      if (enter || back) {
        showModal = false;
        
        startTftWrite();
        myTft.drawStaticCells(cells);
        if (modalType != 0) {
          myTft.highlightCell(modalType, modalId);
        }
        myTft.updateCells(cells, cell_temps, true);
        endTftWrite();
        
        Serial.println("Buttons: Closed modal.");
      }
    } else {
      if (back) {
        currentPage = 0;
        prev_x1 = 0;
        
        startTftWrite();
        myTft.drawStaticDashboard();
        float power = (batVPack * batCurrent) / 1000.0;
        myTft.updateDashboard(batVPack, batCurrent, batSOC, batSOH, cell_temps[0], power, bmsOnline, true);
        endTftWrite();
        
        Serial.println("Buttons: Navigated back to Dashboard.");
      } else if (enter) {
        bool canOpen = false;
        if (bmsOnline) {
          if (modalType == 1) {
            if (cells[modalId - 1] >= 0.7) {
              canOpen = true;
            }
          } else if (modalType == 2) {
            canOpen = true;
          }
        }
        
        if (canOpen) {
          showModal = true;
          startTftWrite();
          myTft.highlightCell(modalType, modalId);
          delay(150);
          myTft.drawModal(modalType, modalId, cells, cell_temps);
          endTftWrite();
          Serial.printf("Buttons: Opened modal for Type=%d, Id=%d\n", modalType, modalId);
        }
      } else if (up || down) {
        startTftWrite();
        if (modalType != 0) {
          myTft.clearHighlightCell(modalType, modalId);
        }
        
        int currentIdx = 0;
        if (modalType == 1) {
          currentIdx = modalId - 1; // 0 to 15
        } else if (modalType == 2) {
          currentIdx = 15 + modalId; // 16 to 19
        }
        
        if (down) {
          currentIdx = (currentIdx + 1) % 20;
        } else if (up) {
          currentIdx = (currentIdx - 1 + 20) % 20;
        }
        
        if (currentIdx < 16) {
          modalType = 1;
          modalId = currentIdx + 1;
        } else {
          modalType = 2;
          modalId = currentIdx - 15;
        }
        
        myTft.highlightCell(modalType, modalId);
        myTft.updateCells(cells, cell_temps);
        endTftWrite();
        
        Serial.printf("Buttons: Moved selection to Type=%d, Id=%d\n", modalType, modalId);
      }
    }
  }
}