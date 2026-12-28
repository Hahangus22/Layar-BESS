#ifndef RS485_H
#define RS485_H

#include <Arduino.h>

// ============================================
// Default RS485 GPIO Pins (For BMS - RS1)
// ============================================
#define RS485_RE_DE_PIN 2
#define RS485_RX_PIN    35
#define RS485_TX_PIN    21

extern HardwareSerial _RS485Serial;
extern HardwareSerial _RS485Serial2;

class RS485 {
  private:
    HardwareSerial &_serial;
    int _rxPin;
    int _txPin;
    int _reDePin;
    uint32_t _baudRate;

    // Instance-specific buffer variables for non-blocking modbus reading
    uint8_t _rxBuf[128];
    uint8_t _rxIdx;
    unsigned long _lastByteTime;

  public:
    RS485(HardwareSerial &serialPort = _RS485Serial, int rx = RS485_RX_PIN, int tx = RS485_TX_PIN, int reDe = RS485_RE_DE_PIN, uint32_t baud = 9600);
    void init();
    void reset();
    void sendString(String &input);
    bool readLine(String &out, uint32_t timeoutMs = 50);
    void modbusSend(uint8_t *frame, uint8_t len);
    // Overloaded modbusSend for custom port and RE/DE pin calls
    void modbusSend(HardwareSerial &serialPort, int reDePin, uint8_t *frame, uint8_t len);
    uint16_t modbusCRC(const uint8_t *buf, uint16_t len);
    bool readModbus(uint8_t *outBuf, uint8_t &outLen, uint32_t frameTimeoutMs = 5);
};

// Global shared RS485 port instance
extern RS485 rs485;

#endif
