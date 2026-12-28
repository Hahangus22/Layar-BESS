#include "modbus_task.h"
#include "rs485.h"
#include "bms.h"
#include "inverter.h"

extern bool localDebugEnabled;

// Task function
static void modbusTask(void *pvParameters) {
  Serial.println("[ModbusTask] Started running on Core 0.");

  while (true) {
    unsigned long now = millis();

    // 1. Connection Watchdogs
    if (now - lastValidModbusTime > 30000 && now > 30000) {
      if (bmsOnline) {
        bmsOnline = false;
        if (localDebugEnabled) {
          Serial.println("[System] BMS Communication lost! Battery OFFLINE.");
        }
      }
    }

    if (now - deyeTelemetry.lastValidTime > 35000 && now > 35000) {
      if (deyeTelemetry.online) {
        deyeTelemetry.online = false;
        if (localDebugEnabled) {
          Serial.println("[System] DEYE Inverter communication lost! Inverter OFFLINE.");
        }
      }
    }

    // Auto-restart RS485 if offline
    static unsigned long lastResetTime = 0;
    if (!bmsOnline && (now - lastValidModbusTime > 45000) && (now > 45000)) {
      if (now - lastResetTime > 45000) {
        lastResetTime = now;
        if (localDebugEnabled) {
          Serial.println("[System] BMS Offline too long. Resetting RS485/Modbus port...");
        }
        rs485.reset();
      }
    }

    // --- PHASE 1: POLL BMS ---
    for (uint8_t bmsIndex = 0; bmsIndex < 8; bmsIndex++) {
      sendBmsRequest(bmsIndex);
      
      // Wait for reply (synchronous wait with timeout)
      unsigned long sendTime = millis();
      uint8_t rxBuf[128];
      uint8_t rxLen = 0;
      
      while (millis() - sendTime < 400) { // 400ms timeout for slow BMS ADC channels
        if (rs485.readModbus(rxBuf, rxLen)) {
          if (rxLen >= 5 && rxBuf[0] == 0x99) {
            parseBMSResponse(rxBuf, rxLen);
            break; // Reply received, break wait loop immediately
          }
        }
        vTaskDelay(pdMS_TO_TICKS(5)); // small yield to RTU/serial buffer
      }
      
      // Small inter-frame silent gap of 10ms for RS485 bus to settle
      vTaskDelay(pdMS_TO_TICKS(10));
    }

    // Settle delay between BMS and Inverter phases
    vTaskDelay(pdMS_TO_TICKS(200));

    // --- PHASE 2: POLL INVERTER ---
    for (uint8_t inverterIndex = 0; inverterIndex < 6; inverterIndex++) {
      sendInverterRequest(inverterIndex);
      
      // Wait for reply (synchronous wait with timeout)
      unsigned long sendTime = millis();
      uint8_t rxBuf[128];
      uint8_t rxLen = 0;
      
      while (millis() - sendTime < 150) { // 150ms timeout
        if (rs485.readModbus(rxBuf, rxLen)) {
          if (rxLen >= 5 && rxBuf[0] == 0x01) {
            parseInverterResponse(rxBuf, rxLen);
            break; // Reply received, break wait loop immediately
          }
        }
        vTaskDelay(pdMS_TO_TICKS(5)); // small yield
      }
      
      vTaskDelay(pdMS_TO_TICKS(10));
    }

    // --- ALL POLLS COMPLETED! PRINT SUMMARY ---
    if (localDebugEnabled) {
      Serial.println("\n=========================== TELEMETRY SUMMARY ===========================");
      Serial.printf("Device ID : %s | Status: 0x%02X\n", 
                    "Bess-PakTegar", (bmsOnline || deyeTelemetry.online) ? 0xFF : 0x00);
      Serial.println("-------------------------------------------------------------------------");

      // --- BMS Summary ---
      Serial.printf("[BMS DATA] (ID: 1) Status: %s\n", bmsOnline ? "ONLINE" : "OFFLINE");
      Serial.printf("  Pack  : SOC=%d%% | SOH=%d%% | VPack=%.2fV | Current=%.2fA | ErrorCode=0\n",
                    batSOC, batSOH, batVPack, batCurrent);
      Serial.printf("  Temps : T1=%dC | T2=%dC | T3=%dC | T4=%dC\n",
                    batTemp[0], batTemp[1], batTemp[2], batTemp[3]);
      Serial.print("  Cells (1-16):");
      for (int i = 0; i < 16; i++) {
        if (i % 8 == 0) Serial.print("\n    ");
        Serial.printf("C%d=%.3fV ", i + 1, cells[i]);
      }
      Serial.println();
      Serial.printf("  Alarms: UV=%d | OV=%d | OT=%d | OCC=%d | OCD=%d | SC=%d | ANG=%d | PRE=%d\n",
                    errUnderVoltage, errOverVoltage, errOverTemperature, errOverCurrentCharge,
                    errOverCurrentDischarge, errShortCircuit, errAngsuran, errPrecharge);
      
      Serial.println();

      // --- Inverter Summary ---
      Serial.printf("[INVERTER DATA] (ID: 1) Status: %s\n", deyeTelemetry.online ? "ONLINE" : "OFFLINE");
      Serial.printf("  Battery  : SOC=%d%% | Voltage=%.2fV | Current=%.2fA | Power=%dW\n",
                    deyeTelemetry.batterySoc, deyeTelemetry.batteryVoltage, 
                    deyeTelemetry.batteryCurrent, deyeTelemetry.batteryPower);
      
      int16_t pv1P = (int16_t)(deyeTelemetry.pv1Voltage * deyeTelemetry.pv1Current);
      int16_t pv2P = (int16_t)(deyeTelemetry.pv2Voltage * deyeTelemetry.pv2Current);
      int16_t totalPvP = pv1P + pv2P;
      Serial.printf("  Solar PV : PV1=%.1fV/%.1fA (%dW) | PV2=%.1fV/%.1fA (%dW) | Total PV Power=%dW\n",
                    deyeTelemetry.pv1Voltage, deyeTelemetry.pv1Current, pv1P,
                    deyeTelemetry.pv2Voltage, deyeTelemetry.pv2Current, pv2P,
                    totalPvP);
      
      Serial.printf("  AC Grid  : Voltage=%.1fV | Current=%.2fA | Freq=%.2fHz | Grid Power=%dW\n",
                    deyeTelemetry.acGridVoltage, deyeTelemetry.gridL1Current, 
                    deyeTelemetry.acGridFreq, deyeTelemetry.gridPower);
      
      Serial.printf("  AC Load  : Voltage=%.1fV | Current=%.2fA | Load Power=%dW | Load Freq=%.2fHz\n",
                    deyeTelemetry.loadL1Voltage, deyeTelemetry.loadL1Current,
                    deyeTelemetry.loadPower, deyeTelemetry.gridL1Freq);
      
      Serial.printf("  Generator: Power=0.0W | Energy=0.0kWh | Voltage=0.0V\n");
      
      Serial.printf("  Energy Counters:\n");
      Serial.printf("    Today Charge: %.1f kWh | Today Discharge: %.1f kWh\n",
                    deyeTelemetry.batteryDayCharge, deyeTelemetry.batteryDayDischarge);
      Serial.printf("    Today Load  : %.1f kWh | Total Load     : %.1f kWh\n",
                    deyeTelemetry.dayActiveEnergy, deyeTelemetry.totalActiveEnergy);
      Serial.printf("    Today Solar : %.1f kWh | Total Grid Buy : %.1f kWh\n",
                    deyeTelemetry.dayActiveEnergy, deyeTelemetry.totalActiveEnergy);

      Serial.println();
      
      // --- Container Summary ---
      Serial.printf("[CONTAINER DATA] (ID: 1) HVAC Temp: 28.0C\n");
      Serial.println("=========================================================================\n");
    }

    // Delay 200ms between full polling cycles to prevent bus hogging
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

void initModbusTask() {
  // Initialize driver and protocol libraries
  rs485.init();
  initBMS();
  initInverter();
  Serial.println("[ModbusTask] Hardware drivers and libraries initialized.");

  // Create Modbus polling task pinned to Core 0 (Priority 2)
  xTaskCreatePinnedToCore(
    modbusTask,
    "ModbusTask",
    4096,
    NULL,
    2,
    NULL,
    0
  );
}
