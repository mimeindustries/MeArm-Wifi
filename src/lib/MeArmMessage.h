#ifndef MeArmMessage_h
#define MeArmMessage_h

#include "Arduino.h"

// Reads the JSON messages that the web page sends, e.g.
//   {"cmd":"moveBaseTo","arg":45,"id":"abc"}
//   {"cmd":"moveJointsTo","arg":{"base":45,"grip":90,"duration":1000},"id":"abc"}
//   {"cmd":"setLimits","arg":{"base":{"min":-80,"max":80},"save":false},"id":"abc"}
// It only keeps what the MeArm commands use, because an Arduino Uno doesn't
// have enough memory for a general purpose JSON library. Anything else in the
// message is skipped.
class MeArmMessage {
  public:
    enum Field {ANGLE, MIN, MAX, ZERO, PER_DEGREE, FIELD_COUNT};

    // The text gets changed, and has to be kept for as long as cmd and id are
    // used. False if it isn't a JSON object.
    bool parse(char *text);

    const char *cmd;        // NULL if it's missing
    const char *id;         // "" if it's missing
    // NAN for any numbers that are missing
    float arg;
    float duration;
    float joints[4][FIELD_COUNT];   // base, right, left, grip
    bool save;              // true unless the message says not to

  private:
    enum Level {MESSAGE, ARG, JOINT, UNKNOWN};
    char *p;                // how far it's got
    void skipSpaces();
    char *readString();
    bool readObject(Level level, int8_t joint, uint8_t depth);
    bool readArray(uint8_t depth);
    bool readValue(Level level, int8_t joint, const char *key, uint8_t depth);
    void keep(Level level, int8_t joint, const char *key, const char *text, float number);
};

#endif
