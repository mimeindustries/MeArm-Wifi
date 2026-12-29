#include "MeArmBoard.h"
#if defined(MEARM_WIFI) || defined(ARDUINO_ARCH_RP2040)
#include "pcf8591.h"

PCF8591::PCF8591(int data, int clock, unsigned char addr){
  // The I2C bus is set up in begin(): this constructor runs before setup(), possibly
  // before the Wire object itself has been constructed
  dataPin = data;
  clockPin = clock;
  address = addr;
  bus = &Wire;
}

void PCF8591::begin(){
#ifdef ARDUINO_ARCH_RP2040
  // Each Pico pin belongs to one of the two I2C blocks: SDA on a pin that is
  // 2 more than a multiple of 4 (2, 6, 10, ...) means I2C1, which is Wire1.
  // So GP10 / GP11 use Wire1, and GP4 / GP5 use Wire.
  bus = (dataPin % 4 == 2) ? &Wire1 : &Wire;
  if(!bus->setSDA(dataPin) || !bus->setSCL(clockPin)){
    Serial.println("PCF8591: SDA and SCL pins aren't an I2C pair on this board");
  }
  bus->begin();
#else
  bus->begin(dataPin, clockPin);
#endif
}

bool PCF8591::connected(){
  bus->beginTransmission(address);
  return bus->endTransmission() == 0;
}

void PCF8591::readSensors(unsigned char * values){
  // Fetch the data from the ADC
  bus->beginTransmission(address); // wake up PCF8591
  bus->write(0x44); // control byte - read ADC0 and increment counter
  if(bus->endTransmission() != 0){
    // No ADC answering (e.g. no joysticks connected): report every stick as
    // centred. Otherwise the failed reads come back as 255, full deflection,
    // and the arm drives itself to its limits.
    for(uint8_t i = 0; i < 4; i++) values[i] = 128;
    return;
  }
  bus->requestFrom((uint8_t)address, (uint8_t)5);
  bus->read(); // Padding bytes to allow conversion to complete
  values[0] = bus->read();
  values[1] = bus->read();
  values[2] = bus->read();
  values[3] = bus->read();
}

#endif
