#include "inverter.h"

static uint8_t lastSentRequestIndex = 0;

// Global instance of telemetry
DeyeTelemetry deyeTelemetry = {
  .dayActiveEnergy = 0.0f,
  .totalActiveEnergy = 0.0f,
  .inverterPower = 0,
  .gridPower = 0,
  .loadPower = 0,
  .radiatorTemp = 0.0f,
  .acGridVoltage = 0.0f,
  .acGridFreq = 0.0f,
  .batterySoc = 0,
  .batteryVoltage = 0.0f,
  .batteryCurrent = 0.0f,
  .batteryPower = 0,
  .pv1Voltage = 0.0f,
  .pv1Current = 0.0f,
  .pv2Voltage = 0.0f,
  .pv2Current = 0.0f,
  .gridL1Voltage = 0.0f,
  .gridL1Freq = 0.0f,
  .gridL2Voltage = 0.0f,
  .loadL1Voltage = 0.0f,
  .loadL2Voltage = 0.0f,
  .gridL1Current = 0.0f,
  .gridL2Current = 0.0f,
  .loadL1Current = 0.0f,
  .loadL2Current = 0.0f,
  .online = false,
  .lastValidTime = 0
};

extern bool localDebugEnabled;
extern RS485 rs485;

void initInverter() {
  deyeTelemetry.online = false;
  deyeTelemetry.lastValidTime = millis();
}

void sendInverterRequest(uint8_t index) {
  uint8_t modbusTXframe[8] = {0};

  if (index == 0)
  {
    // Request inverter address 60 - 97
    modbusTXframe[0] = 0x01; // inverter address
    modbusTXframe[1] = 0x03; // function 0x03
    modbusTXframe[2] = 0x00; // starting address (H)
    modbusTXframe[3] = 0x3C; // starting address (L)
    modbusTXframe[4] = 0x00; // Number of register (H)
    modbusTXframe[5] = 0x26; // Number of register (L)
  }
  else if (index == 1)
  {
    // Request inverter address 101 - 124
    modbusTXframe[0] = 0x01; // inverter address
    modbusTXframe[1] = 0x03; // function 0x03
    modbusTXframe[2] = 0x00; // starting address (H)
    modbusTXframe[3] = 0x65; // starting address (L)
    modbusTXframe[4] = 0x00; // Number of register (H)
    modbusTXframe[5] = 0x18; // Number of register (L)
  }
  else if (index == 2)
  {
    // Request inverter address 150 - 188
    modbusTXframe[0] = 0x01; // inverter address
    modbusTXframe[1] = 0x03; // function 0x03
    modbusTXframe[2] = 0x00; // starting address (H)
    modbusTXframe[3] = 0x96; // starting address (L)
    modbusTXframe[4] = 0x00; // Number of register (H)
    modbusTXframe[5] = 0x27; // Number of register (L)
  }
  else if (index == 3)
  {
    // Request inverter address 189 - 192
    modbusTXframe[0] = 0x01; // inverter address
    modbusTXframe[1] = 0x03; // function 0x03
    modbusTXframe[2] = 0x00; // starting address (H)
    modbusTXframe[3] = 0xBD; // starting address (L)
    modbusTXframe[4] = 0x00; // Number of register (H)
    modbusTXframe[5] = 0x04; // Number of register (L)
  }
  else if (index == 4)
  {
    // Request inverter address setting (249 - 279)
    modbusTXframe[0] = 0x01; // inverter address
    modbusTXframe[1] = 0x03; // function 0x03
    modbusTXframe[2] = 0x00; // starting address (H)
    modbusTXframe[3] = 0xF8; // starting address (L)
    modbusTXframe[4] = 0x00; // Number of register (H)
    modbusTXframe[5] = 0x20; // Number of register (L)
  }
  else if (index == 5)
  {
    // Request inverter address 22 - 24 (time stamp)
    modbusTXframe[0] = 0x01; // inverter address
    modbusTXframe[1] = 0x03; // function 0x03
    modbusTXframe[2] = 0x00; // starting address (H)
    modbusTXframe[3] = 0x16; // starting address (L)
    modbusTXframe[4] = 0x00; // Number of register (H)
    modbusTXframe[5] = 0x03; // Number of register (L)
  }
  else
  {
    return;
  }

  lastSentRequestIndex = index;

  // Calculate CRC
  uint16_t crc = rs485.modbusCRC(modbusTXframe, 6);
  modbusTXframe[6] = crc & 0xFF;        // CRC Low
  modbusTXframe[7] = (crc >> 8) & 0xFF; // CRC High

  rs485.modbusSend(modbusTXframe, 8);
  

}

void parseInverterResponse(uint8_t *frame, uint8_t len) {
  // Verify Slave Address (0x01), Function Code (0x03) and CRC
  if (len >= 5 && frame[0] == 0x01 && frame[1] == 0x03) {
    uint16_t calcCrc = rs485.modbusCRC(frame, len - 2);
    uint16_t rxCrc = frame[len - 2] | (frame[len - 1] << 8);
    
    if (calcCrc == rxCrc) {
      deyeTelemetry.online = true;
      deyeTelemetry.lastValidTime = millis();
      uint8_t byteCount = frame[2];

      // Parse depending on which request was sent
      switch (lastSentRequestIndex) {
        case 0: // Registers 60 - 97 (38 regs, expected byte count = 76)
          if (byteCount == 76 && len >= 81) {
            deyeTelemetry.dayActiveEnergy = ((frame[3 + 24 * 2] << 8) | frame[3 + 24 * 2 + 1]) * 0.1f; // Reg 84 (Today Load Energy)
            
            uint16_t reg85 = (frame[3 + 25 * 2] << 8) | frame[3 + 25 * 2 + 1];
            uint16_t reg86 = (frame[3 + 26 * 2] << 8) | frame[3 + 26 * 2 + 1];
            deyeTelemetry.totalActiveEnergy = ((uint32_t)(reg86 << 16) | reg85) * 0.1f; // Reg 85-86 (Total Load Energy)
            
            deyeTelemetry.batteryDayCharge = ((frame[3 + 10 * 2] << 8) | frame[3 + 10 * 2 + 1]) * 0.1f; // Reg 70
            deyeTelemetry.batteryDayDischarge = ((frame[3 + 11 * 2] << 8) | frame[3 + 11 * 2 + 1]) * 0.1f; // Reg 71
            
            deyeTelemetry.acGridFreq = ((frame[3 + 19 * 2] << 8) | frame[3 + 19 * 2 + 1]) * 0.01f; // Reg 79 (Grid Freq)


          }
          break;

        case 1: // Registers 101 - 124 (24 regs, expected byte count = 48)
          if (byteCount == 48 && len >= 53) {
            deyeTelemetry.pv1Voltage = ((frame[3 + 8 * 2] << 8) | frame[3 + 8 * 2 + 1]) * 0.1f; // Reg 109
            deyeTelemetry.pv1Current = ((frame[3 + 9 * 2] << 8) | frame[3 + 9 * 2 + 1]) * 0.1f; // Reg 110
            deyeTelemetry.pv2Voltage = ((frame[3 + 10 * 2] << 8) | frame[3 + 10 * 2 + 1]) * 0.1f; // Reg 111
            deyeTelemetry.pv2Current = ((frame[3 + 11 * 2] << 8) | frame[3 + 11 * 2 + 1]) * 0.1f; // Reg 112


          }
          break;

        case 2: // Registers 150 - 188 (39 regs, expected byte count = 78)
          if (byteCount == 78 && len >= 83) {
            deyeTelemetry.acGridVoltage = ((frame[3 + 0 * 2] << 8) | frame[3 + 0 * 2 + 1]) * 0.1f; // Reg 150 (Grid L1 voltage)
            deyeTelemetry.gridL1Voltage = deyeTelemetry.acGridVoltage;
            deyeTelemetry.gridL2Voltage = ((frame[3 + 1 * 2] << 8) | frame[3 + 1 * 2 + 1]) * 0.1f; // Reg 151
            
            deyeTelemetry.loadL1Voltage = ((frame[3 + 7 * 2] << 8) | frame[3 + 7 * 2 + 1]) * 0.1f; // Reg 157
            deyeTelemetry.loadL2Voltage = ((frame[3 + 8 * 2] << 8) | frame[3 + 8 * 2 + 1]) * 0.1f; // Reg 158
            
            deyeTelemetry.gridPower = (int16_t)((frame[3 + 19 * 2] << 8) | frame[3 + 19 * 2 + 1]) * 10; // Reg 169 (Grid side power, scaled x10)
            deyeTelemetry.loadPower = (int16_t)((frame[3 + 28 * 2] << 8) | frame[3 + 28 * 2 + 1]) * 10; // Reg 178 (Load side power, scaled x10)
            
            // Calculate currents dynamically for accuracy based on active power and voltage
            deyeTelemetry.loadL1Current = (deyeTelemetry.loadL1Voltage > 0.0f) ? ((float)deyeTelemetry.loadPower / deyeTelemetry.loadL1Voltage) : 0.0f;
            deyeTelemetry.loadL2Current = 0.0f;
            deyeTelemetry.gridL1Current = (deyeTelemetry.acGridVoltage > 0.0f) ? ((float)abs(deyeTelemetry.gridPower) / deyeTelemetry.acGridVoltage) : 0.0f;
            deyeTelemetry.gridL2Current = 0.0f;
            
            deyeTelemetry.batteryVoltage = ((frame[3 + 33 * 2] << 8) | frame[3 + 33 * 2 + 1]) * 0.01f; // Reg 183
            deyeTelemetry.batterySoc = (frame[3 + 34 * 2] << 8) | frame[3 + 34 * 2 + 1]; // Reg 184
          }
          break;

        case 3: // Registers 189 - 192 (4 regs, expected byte count = 8)
          if (byteCount == 8 && len >= 13) {
            deyeTelemetry.batteryPower = (int16_t)((frame[3 + 1 * 2] << 8) | frame[3 + 1 * 2 + 1]); // Reg 190 (raw Watts)
            deyeTelemetry.batteryCurrent = (int16_t)((frame[3 + 2 * 2] << 8) | frame[3 + 2 * 2 + 1]) * 0.1f; // Reg 191 (0.1A)
            deyeTelemetry.gridL1Freq = ((frame[3 + 3 * 2] << 8) | frame[3 + 3 * 2 + 1]) * 0.01f; // Reg 192 (Load frequency)
          }
          break;

        case 4: // Registers 248 - 279 (32 regs, expected byte count = 64)
          if (byteCount == 64 && len >= 69) {

          }
          break;

        case 5: // Registers 22 - 24 (timestamp, 3 regs, expected byte count = 6)
          if (byteCount == 6 && len >= 11) {
            uint16_t reg22 = (frame[3 + 0] << 8) | frame[3 + 1];
            uint16_t reg23 = (frame[3 + 2] << 8) | frame[3 + 3];
            uint16_t reg24 = (frame[3 + 4] << 8) | frame[3 + 5];
            

          }
          break;

        default:
          break;
      }
    }
  }
}
