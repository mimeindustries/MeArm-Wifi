#include "Wire.h"

class PCF8591{
  public:
    PCF8591(int, int, unsigned char);
    void begin();
    void readSensors(unsigned char * values);
  private:
    int dataPin;
    int clockPin;
    TwoWire *bus;   // Wire, or Wire1 for pins on the Pico's second I2C block
    unsigned char address;
};
