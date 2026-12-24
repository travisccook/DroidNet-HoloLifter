// Stands in for SparkFun's SCMD library (1.0.4): the same transfers in the same order, and the same
// two weaknesses. A failed write goes unnoticed, and a read that brings no byte returns a variable
// that was never set (here world.garbage, so a test can choose the worst).
#ifndef FAKE_SCMD_H
#define FAKE_SCMD_H
#include <stdint.h>
#include "SCMD_config.h"
#include "Wire.h"

#define I2C_MODE 0

struct SCMDSettings { uint8_t commInterface = I2C_MODE, I2CAddress = 0x58, chipSelectPin = 10; };
struct SCMDDiagnostics {
  uint8_t U_I2C_RD_ERR = 0, U_I2C_WR_ERR = 0, U_BUF_DUMPED = 0, E_I2C_RD_ERR = 0, E_I2C_WR_ERR = 0, FSAFE_FAULTS = 0;
};

class SCMD {
 public:
  SCMDSettings settings;
  uint8_t begin() { Wire.begin(); readRegister(SCMD_ID); return readRegister(SCMD_ID); }
  bool ready() { uint8_t s = readRegister(SCMD_STATUS_1); return (s & SCMD_ENUMERATION_BIT) && s != 0xFF; }
  void enable() { writeRegister(SCMD_DRIVER_ENABLE, 0x01); }
  void disable() { writeRegister(SCMD_DRIVER_ENABLE, 0x00); }
  void setDrive(uint8_t motor, uint8_t direction, uint8_t level) {
    level >>= 1;
    writeRegister((uint8_t)(SCMD_MA_DRIVE + motor), (uint8_t)(128 + (direction ? level : -level)));
  }
  void getDiagnostics(SCMDDiagnostics& d) { d.FSAFE_FAULTS = readRegister(SCMD_FSAFE_FAULTS); }
  uint8_t readRegister(uint8_t reg) {
    uint8_t result = world.garbage;
    Wire.beginTransmission(settings.I2CAddress);
    Wire.write(reg);
    Wire.endTransmission();
    Wire.requestFrom(settings.I2CAddress, 1);
    while (Wire.available()) result = (uint8_t)Wire.read();
    return result;
  }
  void writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(settings.I2CAddress);
    Wire.write(reg);
    Wire.write(value);
    Wire.endTransmission();
  }
};

#endif
