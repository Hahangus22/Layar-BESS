#include "rs485.h"

HardwareSerial _RS485Serial(2);  // BMS on UART2
HardwareSerial _RS485Serial2(1); // Inverter on UART1 (retained for backward compatibility)

// Global shared RS485 instance linked to UART2 (pins: RX=35, TX=21, RE_DE=2)
RS485 rs485(_RS485Serial, 35, 21, 2, 9600);

RS485::RS485(HardwareSerial &serialPort, int rx, int tx, int reDe, uint32_t baud)
  : _serial(serialPort), _rxPin(rx), _txPin(tx), _reDePin(reDe), _baudRate(baud), _rxIdx(0), _lastByteTime(0) {
  memset(_rxBuf, 0, sizeof(_rxBuf));
}

void RS485::init() {
  if (_reDePin != -1) {
    pinMode(_reDePin, OUTPUT);
    digitalWrite(_reDePin, LOW);
  }
  _serial.begin(_baudRate, SERIAL_8N1, _rxPin, _txPin);
}

void RS485::reset() {
  Serial.println("[RS485] Resetting UART communication...");
  _serial.end();
  delay(100);
  _serial.begin(_baudRate, SERIAL_8N1, _rxPin, _txPin);
  if (_reDePin != -1) {
    pinMode(_reDePin, OUTPUT);
    digitalWrite(_reDePin, LOW);
  }
  _rxIdx = 0;
  _lastByteTime = 0;
}

void RS485::sendString(String &input) {
  if (_reDePin != -1) {
    digitalWrite(_reDePin, HIGH);
  }
  delayMicroseconds(10);

  _serial.println(input);
  _serial.flush();  // wait until sent

  delayMicroseconds(10);
  if (_reDePin != -1) {
    digitalWrite(_reDePin, LOW);
  }
}

bool RS485::readLine(String &out, uint32_t timeoutMs) {
  static String buffer;
  unsigned long start = millis();

  if (_reDePin != -1) {
    digitalWrite(_reDePin, LOW);
  }

  while (millis() - start < timeoutMs) {
    while (_serial.available()) {
      char c = _serial.read();

      if (c == '\n') {
        out = buffer;
        buffer = "";
        return true;
      }

      if (c != '\r') {
        buffer += c;
      }

      // safety limit
      if (buffer.length() > 128) {
        buffer = "";
        return false;
      }
    }
  }
  return false;
}

void RS485::modbusSend(uint8_t *frame, uint8_t len) {
  while (_serial.available()) _serial.read(); 
  _rxIdx = 0; // Clear the read buffer index for a clean slate!

  if (_reDePin != -1) {
    digitalWrite(_reDePin, HIGH);
    delayMicroseconds(20);
  }

  _serial.write(frame, len);
  _serial.flush();

  if (_reDePin != -1) {
    delayMicroseconds(20);
    digitalWrite(_reDePin, LOW);
  }
}

// Overloaded modbusSend to send to an arbitrary serial port and control direction pin
void RS485::modbusSend(HardwareSerial &serialPort, int reDePin, uint8_t *frame, uint8_t len) {
  while (serialPort.available()) serialPort.read(); 
  _rxIdx = 0; // Clear the read buffer index for a clean slate!

  if (reDePin != -1) {
    pinMode(reDePin, OUTPUT);
    digitalWrite(reDePin, HIGH);
    delayMicroseconds(20);
  }

  serialPort.write(frame, len);
  serialPort.flush();

  if (reDePin != -1) {
    delayMicroseconds(20);
    digitalWrite(reDePin, LOW);
  }
}

bool RS485::readModbus(uint8_t *outBuf, uint8_t &outLen, uint32_t frameTimeoutMs) {
  if (_reDePin != -1) {
    digitalWrite(_reDePin, LOW); // RX mode
  }

  // Read incoming bytes (non-blocking)
  while (_serial.available()) {
    uint8_t b = _serial.read();
    
    if (_rxIdx < sizeof(_rxBuf)) {
      _rxBuf[_rxIdx++] = b;
      _lastByteTime = millis();
    } else {
      // overflow protection
      _rxIdx = 0;
      return false;
    }
  }

  // No data yet
  if (_rxIdx == 0) return false;

  // End of frame detected (silent gap)
  if (millis() - _lastByteTime > frameTimeoutMs) {
    if (_rxIdx >= 5) { // minimum Modbus RTU frame
      memcpy(outBuf, _rxBuf, _rxIdx);
      outLen = _rxIdx;
      _rxIdx = 0;
      return true;
    }

    // invalid frame
    _rxIdx = 0;
  }

  return false;
}

uint16_t RS485::modbusCRC(const uint8_t *buf, uint16_t len) {
  uint16_t crc = 0xFFFF;

  for (uint16_t pos = 0; pos < len; pos++) {
    crc ^= (uint16_t)buf[pos];

    for (int i = 8; i != 0; i--) {
      if ((crc & 0x0001) != 0) {
        crc >>= 1;
        crc ^= 0xA001;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}
