#ifndef BMS_H
#define BMS_H

#include <Arduino.h>
#include "rs485.h"

// ============================================
// Global BMS Telemetry Variables (Declarations)
// ============================================
extern int batSOC;
extern int batSOH;
extern float batVPack;
extern float batCurrent;
extern int batVCell[25];
extern int batTemp[4];

// Arrays formatted for display
extern float cells[16];
extern int cell_indices[16];
extern float cell_temps[4];

// Status and Error Flags from BMS
extern bool errUnderVoltage;
extern bool errOverVoltage;
extern bool errOverTemperature;
extern bool errOverCurrentCharge;
extern bool errOverCurrentDischarge;
extern bool errShortCircuit;
extern bool errAngsuran;
extern bool errPrecharge;

// BMS online status and timeout tracking
extern bool bmsOnline;
extern unsigned long lastValidModbusTime;

// ============================================
// BMS Functions
// ============================================
void initBMS();
void sendBmsRequest(uint8_t index);
void parseBMSResponse(uint8_t *frame, uint8_t len);
void sendBmsResetCommand();
void updateTelemetryData();

#endif // BMS_H
