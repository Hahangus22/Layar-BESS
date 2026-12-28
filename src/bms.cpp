#include "bms.h"

// ============================================
// Global BMS Telemetry Variables (Definitions)
// ============================================
int batSOC = 100;
int batSOH = 100;
float batVPack = 52.8;
float batCurrent = 0.0;
int batVCell[25] = {3300, 3300, 3300, 3300, 3300, 3300, 3300, 3300, 3300, 3300, 
                    3300, 3300, 3300, 3300, 3300, 3300, 3300, 3300, 3300, 3300, 
                    3300, 3300, 3300, 3300, 3300};
int batTemp[4] = {28, 28, 28, 28};

// Arrays formatted for display
float cells[16] = {3.3, 3.3, 3.3, 3.3, 3.3, 3.3, 3.3, 3.3, 
                   3.3, 3.3, 3.3, 3.3, 3.3, 3.3, 3.3, 3.3};
int cell_indices[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
float cell_temps[4] = {28.0, 28.0, 28.0, 28.0};

// Status and Error Flags from BMS
bool errUnderVoltage = false;
bool errOverVoltage = false;
bool errOverTemperature = false;
bool errOverCurrentCharge = false;
bool errOverCurrentDischarge = false;
bool errShortCircuit = false;
bool errAngsuran = false;
bool errPrecharge = false;

// BMS online status and timeout tracking
bool bmsOnline = false;
unsigned long lastValidModbusTime = 0;

// References to shared configurations and ports
extern bool localDebugEnabled;
extern RS485 rs485;

void initBMS() {
  lastValidModbusTime = millis();
}

void sendBmsRequest(uint8_t index) {
  uint8_t txFrame[8] = {0};
  
  txFrame[0] = 0x99; // BMS address
  txFrame[1] = 0x01; // Read function

  switch (index) {
    case 0:
      txFrame[2] = 0x00; // Pack data
      txFrame[3] = 0x00;
      break;
    case 1:
      txFrame[2] = 0x01; // Cells 1 - 5
      txFrame[3] = 0x00;
      break;
    case 2:
      txFrame[2] = 0x01; // Cells 6 - 10
      txFrame[3] = 0x01;
      break;
    case 3:
      txFrame[2] = 0x01; // Cells 11 - 15
      txFrame[3] = 0x02;
      break;
    case 4:
      txFrame[2] = 0x01; // Cells 16 - 20
      txFrame[3] = 0x03;
      break;
    case 5:
      txFrame[2] = 0x01; // Cells 21 - 24
      txFrame[3] = 0x04;
      break;
    case 6:
      txFrame[2] = 0x02; // Temperature
      txFrame[3] = 0x00;
      break;
    case 7:
      txFrame[2] = 0x03; // Status/Error Channel
      txFrame[3] = 0x00;
      break;
    default:
      return;
  }

  // Calculate CRC
  uint16_t crc = rs485.modbusCRC(txFrame, 6);
  txFrame[6] = crc & 0xFF;
  txFrame[7] = (crc >> 8) & 0xFF;

  rs485.modbusSend(txFrame, 8);
  

}

void parseBMSResponse(uint8_t *frame, uint8_t len) {
  bmsOnline = true;
  lastValidModbusTime = millis();
  
  uint8_t channel = frame[2];
  
  // 1. Pack Data Channel (SOC, SOH, Pack V, Current)
  if (channel == 0x00) {
    batSOC = frame[4];
    batSOH = frame[5];
    batVPack = ((frame[6] << 8) | frame[7]) / 100.0;
    
    uint16_t rawCurrent = (frame[8] << 8) | frame[9];
    if (frame[10] == 0x01) { // 1 = discharge (negative)
      batCurrent = rawCurrent / -100.0;
    } else { // 0 = charge (positive)
      batCurrent = rawCurrent / 100.0;
    }
    

  }
  // 2. Cell Voltages Channel
  else if (channel == 0x01) {
    uint8_t subChannel = frame[3];
    if (subChannel == 0x00) { // Cells 1 - 5
      batVCell[0] = (frame[4] << 8) | frame[5];
      batVCell[1] = (frame[6] << 8) | frame[7];
      batVCell[2] = (frame[8] << 8) | frame[9];
      batVCell[3] = (frame[10] << 8) | frame[11];
      batVCell[4] = (frame[12] << 8) | frame[13];


    }
    else if (subChannel == 0x01) { // Cells 6 - 10
      batVCell[5] = (frame[4] << 8) | frame[5];
      batVCell[6] = (frame[6] << 8) | frame[7];
      batVCell[7] = (frame[8] << 8) | frame[9];
      batVCell[8] = (frame[10] << 8) | frame[11];
      batVCell[9] = (frame[12] << 8) | frame[13];
      

    }
    else if (subChannel == 0x02) { // Cells 11 - 15
      batVCell[10] = (frame[4] << 8) | frame[5];
      batVCell[11] = (frame[6] << 8) | frame[7];
      batVCell[12] = (frame[8] << 8) | frame[9];
      batVCell[13] = (frame[10] << 8) | frame[11]; // Cell 14
      batVCell[14] = (frame[12] << 8) | frame[13]; // Cell 15
      

    }
    else if (subChannel == 0x03) { // Cells 16 - 20
      batVCell[15] = (frame[4] << 8) | frame[5];
      batVCell[16] = (frame[6] << 8) | frame[7];
      batVCell[17] = (frame[8] << 8) | frame[9];
      batVCell[18] = (frame[10] << 8) | frame[11];
      batVCell[19] = (frame[12] << 8) | frame[13];
      

    }
    else if (subChannel == 0x04) { // Cells 21 - 25
      batVCell[20] = (frame[4] << 8) | frame[5];
      batVCell[21] = (frame[6] << 8) | frame[7];
      batVCell[22] = (frame[8] << 8) | frame[9];
      batVCell[23] = (frame[10] << 8) | frame[11];
      batVCell[24] = (frame[12] << 8) | frame[13];
      

    }
  }
  // 3. Temperature Channel
  else if (channel == 0x02) {
    batTemp[0] = frame[4];
    batTemp[1] = frame[5];
    batTemp[2] = frame[6];
    batTemp[3] = frame[7];
    

  }
  // 4. Status/Error Channel
  else if (channel == 0x03) {
    uint8_t errorCode = frame[4];
    
    errPrecharge             = ((errorCode & (1 << 7)) != 0);
    errAngsuran              = ((errorCode & (1 << 6)) != 0);
    errShortCircuit          = ((errorCode & (1 << 5)) != 0);
    errOverCurrentDischarge  = ((errorCode & (1 << 4)) != 0);
    errOverCurrentCharge     = ((errorCode & (1 << 3)) != 0);
    errOverTemperature       = ((errorCode & (1 << 2)) != 0);
    errOverVoltage           = ((errorCode & (1 << 1)) != 0);
    errUnderVoltage          = ((errorCode & (1 << 0)) != 0);
    

  }
  
  updateTelemetryData();
}

void sendBmsResetCommand() {
  uint8_t txFrame[8] = {0};
  txFrame[0] = 0x99; // BMS address
  txFrame[1] = 0x05; // Write / Command Function
  txFrame[2] = 0x00;
  txFrame[3] = 0x10; // Reset command code (0x01 is distinct from 0x00, 0xFF, 0x7F)
  txFrame[4] = 0x00;
  txFrame[5] = 0x00;
  
  uint16_t crc = rs485.modbusCRC(txFrame, 6);
  txFrame[6] = crc & 0xFF;
  txFrame[7] = (crc >> 8) & 0xFF;

  rs485.modbusSend(txFrame, 8);
  
  if (localDebugEnabled) {
    Serial.print("[BMS Reset TX]: ");
    for (int i = 0; i < 8; i++) {
      Serial.printf("%02X ", txFrame[i]);
    }
    Serial.println();
  }
}

void updateTelemetryData() {
  if (bmsOnline) {
    int activeIdx = 0;
    for (int i = 0; i < 25; i++) {
      float v = batVCell[i] / 1000.0;
      if (v >= 0.7) {
        if (activeIdx < 16) {
          cells[activeIdx] = v;
          cell_indices[activeIdx] = i + 1; // 1-based original index from BMS
          activeIdx++;
        }
      }
    }
    for (int i = activeIdx; i < 16; i++) {
      cells[i] = 0.0;
      cell_indices[i] = 0;
    }
    
    cell_temps[0] = batTemp[0];
    cell_temps[1] = batTemp[1];
    cell_temps[2] = batTemp[2];
    cell_temps[3] = batTemp[3];
  } else {
    for (int i = 0; i < 16; i++) {
      cells[i] = 0.0;
      cell_indices[i] = 0;
    }
    for (int i = 0; i < 4; i++) {
      cell_temps[i] = 0.0;
    }
  }
}
