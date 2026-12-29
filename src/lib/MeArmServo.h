#ifndef MeArmServo_h
#define MeArmServo_h

#include <Arduino.h>
#include <Servo.h>

// Pulse range for 0..180 degrees. ESP8266 core 3.x defaults attach(pin) to
// 1000-2000us (about 110 degrees of travel on SG90/MG90S-type servos), so
// set it explicitly. 500-2500us is the usual full range for these servos:
// roughly 11us per degree, centred on 1500us. If a joint still falls short,
// or buzzes against its end stop, adjust it per servo with setPulseRange().
#ifndef MEARM_SERVO_MIN_US
#define MEARM_SERVO_MIN_US 500
#endif
#ifndef MEARM_SERVO_MAX_US
#define MEARM_SERVO_MAX_US 2500
#endif

// Default speed for smooth moves when no duration is given. This is the
// average speed; an S-curve peaks at ~1.9x this in the middle of the move.
#define MEARM_SMOOTH_MS_PER_DEGREE 8
#define MEARM_SMOOTH_MIN_MS 150

// Stop sending pulses to a servo that hasn't moved for this long, so it
// stops buzzing and drawing current. It starts again on the next move.
// 0 disables the timeout.
#ifndef MEARM_SERVO_IDLE_TIMEOUT_MS
#define MEARM_SERVO_IDLE_TIMEOUT_MS 5000
#endif

// Calibrations further than this from the uncalibrated values are refused:
// the size of a degree, and how far out the middle of the range is in degrees.
#define MEARM_CALIBRATION_MIN_SCALE 0.7f
#define MEARM_CALIBRATION_MAX_SCALE 1.4f
#define MEARM_CALIBRATION_MAX_OFFSET 45

class MeArmServo{
  public:
    MeArmServo();
    void begin(int pin, int minAngle, int maxAngle, int offset,
               int minUs = MEARM_SERVO_MIN_US, int maxUs = MEARM_SERVO_MAX_US);
    void setPulseRange(int minUs, int maxUs);         // pulse widths for 0 and 180 degrees. Clears the calibration
    // Calibration: which pulse width really puts the joint at each angle, as
    // a straight line in commanded angles: pulse = zeroUs + usPerDegree * angle.
    // Returns false, and changes nothing, if it's too far from the uncalibrated
    // values to be right.
    bool setCalibration(float zeroUs, float usPerDegree);
    void resetCalibration();                         // back to the pulse range
    bool calibrated();
    float getZeroUs();                               // pulse width for a commanded angle of 0
    float getUsPerDegree();                          // negative if the joint is reversed
    void setReversed(bool reversed);                 // commanded angles run the other way:
                                                     // commanded = offset - servo angle
    void setLimits(float minAngle, float maxAngle);  // joint limits, in the same angles as moveToAngle(),
                                                     // kept within the hard limits from begin()
    void resetLimits();                              // back to the hard limits from begin()
    float getMinAngle();
    float getMaxAngle();
    float getTravelMin();   // the hard limits from begin(), in the same angles:
    float getTravelMax();   // setLimits() can narrow the joint within these, never beyond.
                            // Calibration narrows them if the servo can't reach them
    // Whether setLimits() has moved an end in from the end of the joint's travel
    bool minLimited();
    bool maxLimited();
    void moveToCentre();
    void moveToAngle(float);                         // jump straight to the angle
    void smoothMoveTo(float angle, unsigned long durationMs = 0); // S-curve move; 0 = auto duration
    unsigned long smoothDuration(float angle);       // auto duration for a move to this angle
    void moveByDegrees(float);
    void moveByPercent(float);
    void stop();                                     // stop a smooth move where it is
    void pause();                                    // hold a smooth move part way through
    void resume();
    void update();                                   // call every loop to run smooth moves
    void setSpeed(float msPerDegree);
    void setIdleTimeout(unsigned long ms);           // 0 = never time out
    bool attached();                                 // false while timed out
    bool ready();
    bool moving();
    float getCurrentAngle();
  private:
    Servo _servo;
    float currentAngle;
    float maxAngle;
    float minAngle;
    int offsetAngle;
    bool reversed;
    float toServo(float commanded);    // commanded angle -> servo angle (0..180)
    float toCommanded(float servo);    // servo angle -> commanded angle
    float hardMin, hardMax;  // servo angles 0..180 from begin(): the most the joint may ever move
    float limitMin, limitMax; // the limits given to setLimits(). Infinite means the end of the travel
    void applyLimits();
    float travelMin();       // hardMin and hardMax, less anything the servo can't reach
    float travelMax();
    void useCalibration(float zeroPulse, float pulsePerDegree);
    float _pulse0;           // calibrated pulse width for servo angle 0
    float _usPerDegree;      // and for each degree after that
    unsigned long readyTime;
    bool positionKnown;
    // smooth move state
    bool _moving;
    bool _paused;
    unsigned long pausedAt;
    float startAngle;
    float targetAngle;
    unsigned long moveStart;
    unsigned long moveDuration;
    float msPerDegree;
    int lastPulse;
    int _pin;
    int _minUs;
    int _maxUs;
    // idle timeout state
    bool _attached;
    unsigned long lastActive;
    unsigned long idleTimeout;
    void startPulses(int pulse);
    void stopPulses();
    float clampAngle(float);
    void writeAngle(float);
    void setCurrentAngle(float);
};
    
#endif
