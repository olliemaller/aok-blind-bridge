#pragma once
struct FakeRadio {
  void setSpiPin(int, int, int, int) {} void Init() {} bool getCC1101() { return true; }
  void setCCMode(int) {} void setModulation(int) {} void setMHZ(float) {} void setPA(int) {} void setDRate(float) {}
  void setSyncMode(int) {} void setCrc(bool) {} void setPktFormat(int) {} void SpiWriteReg(int, int) {}
  void setRxBW(float) {} void SetRx(float) {} void SetTx(float) {} int getRssi() { return -60; }
};
inline FakeRadio ELECHOUSE_cc1101;
