#include "pcf8591.h"

PCF8591::PCF8591(int data, int clock, unsigned char addr){
  // Wire is set up in begin(): this constructor runs before setup(), possibly
  // before the Wire object itself has been constructed
  dataPin = data;
  clockPin = clock;
  address = addr;
}

void PCF8591::begin(){
#ifdef ARDUINO_ARCH_RP2040
  Wire.setSDA(dataPin);
  Wire.setSCL(clockPin);
  Wire.begin();
#else
  Wire.begin(dataPin, clockPin);
#endif
}

void PCF8591::readSensors(unsigned char * values){
  // Fetch the data from the ADC
  Wire.beginTransmission(address); // wake up PCF8591
  Wire.write(0x44); // control byte - read ADC0 and increment counter
  if(Wire.endTransmission() != 0){
    // No ADC answering (e.g. no joysticks connected): report every stick as
    // centred. Otherwise the failed reads come back as 255, full deflection,
    // and the arm drives itself to its limits.
    for(uint8_t i = 0; i < 4; i++) values[i] = 128;
    return;
  }
  Wire.requestFrom((uint8_t)address, (uint8_t)5);
  Wire.read(); // Padding bytes to allow conversion to complete
  values[0] = Wire.read();
  values[1] = Wire.read();
  values[2] = Wire.read();
  values[3] = Wire.read();
}