#ifndef INVERTER_H
#define INVERTER_H

#include <Arduino.h>
#include "rs485.h"

// ============================================
// DEYE Inverter Telemetry Structure
// ============================================
struct DeyeTelemetry {
  // Group 0: Registers 60 - 97
  float dayActiveEnergy;     // Reg 60 (0.1 kWh)
  float totalActiveEnergy;   // Reg 63-64 (0.1 kWh)
  float batteryDayCharge;    // Reg 72 (0.1 kWh)
  float batteryDayDischarge; // Reg 73 (0.1 kWh)
  int16_t inverterPower;     // Reg 70 (W)
  int16_t gridPower;         // Reg 76 (W)
  int16_t loadPower;         // Reg 79 (W)
  float radiatorTemp;        // Reg 84 (0.1 C)
  float acGridVoltage;       // Reg 86 (0.1 V)
  float acGridFreq;          // Reg 87 (0.01 Hz)

  // Group 1: Registers 101 - 124
  int batterySoc;            // Reg 109 (%)
  float batteryVoltage;      // Reg 110 (0.01 V)
  float batteryCurrent;      // Reg 111 (0.01 A)
  int16_t batteryPower;      // Reg 112 (W)

  // Group 2: Registers 150 - 188
  float pv1Voltage;          // Reg 166 (0.1 V)
  float pv1Current;          // Reg 167 (0.1 A)
  float pv2Voltage;          // Reg 168 (0.1 V)
  float pv2Current;          // Reg 169 (0.1 A)
  float gridL1Voltage;       // Reg 175 (0.1 V)
  float gridL1Freq;          // Reg 186 (0.01 Hz)
  
  float gridL2Voltage;
  float loadL1Voltage;
  float loadL2Voltage;
  float gridL1Current;
  float gridL2Current;
  float loadL1Current;
  float loadL2Current;
  
  // Status
  bool online;
  unsigned long lastValidTime;
};

extern DeyeTelemetry deyeTelemetry;

// ============================================
// Inverter Functions
// ============================================
void initInverter();
void sendInverterRequest(uint8_t index);
void parseInverterResponse(uint8_t *frame, uint8_t len);

#endif // INVERTER_H
