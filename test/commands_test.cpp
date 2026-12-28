// Runs the real firmware with simulated servos, and sends it commands
#include "../src/MeArm-Marceau.h"

unsigned long mockMillis = 1000;
MockSerial Serial;
TwoWire Wire, Wire1;
#ifdef ESP8266
MockUpdate ESPhttpUpdate;
#endif
MockWiFi WiFi;
bool mockClients = true, mockBusy = false;
std::string mockSaved;
int mockSavedVersion = 0;
uint16_t mockReserved = 0;
std::map<std::string, MockCmd> &mockCmds(){ static std::map<std::string, MockCmd> cmds; return cmds; }
void beginWebCache(){}
void send_discovery_request(uint32_t, const char *, const char *){}

MeArm arm;
int failures = 0;
void check(bool ok, const char *what){ printf("%s %s\n", ok ? "ok  " : "FAIL", what); if(!ok) failures++; }
bool near(float a, float b){ return fabsf(a - b) < 0.06f; }
void run(int ms){ while(ms--){ mockMillis++; arm.loop(); } }

void send(const char *cmd, JsonObject &in){
  JsonObject out;
  MockCmd c = mockCmds().at(cmd);
  c.fn(in, out);
  if(!c.immediate) mockBusy = true;
}
void send(const char *cmd, const char *arg = NULL){ JsonObject in; if(arg) in["arg"] = arg; send(cmd, in); }
// Returns how long it took, or -1 if it never finished
int finish(){
  for(int i = 0; i < 20000; i++){ if(!mockBusy) return i; run(1); }
  return -1;
}

// The pulses that a servo is getting
int pulse(int pin){ return mockServos().at(pin)->pulse; }
bool on(int pin){ return mockServos().at(pin)->on; }
void calibrate(const char *joint, double zero, double perDegree, bool save = true){
  JsonObject in, &arg = in.createNestedObject("arg"), &j = arg.createNestedObject(joint);
  j["zero"] = zero; j["perDegree"] = perDegree;
  if(!save) arg["save"] = 0.0;
  send("setCalibration", in);
}
void limit(const char *joint, double min, double max){
  JsonObject in, &arg = in.createNestedObject("arg"), &j = arg.createNestedObject(joint);
  j["min"] = min; j["max"] = max;
  send("setLimits", in);
}

void calibrationTests(){
  const int basePin = MEARM_DEFAULT_BASE_PIN, rightPin = MEARM_DEFAULT_RIGHT_PIN, leftPin = MEARM_DEFAULT_LEFT_PIN;
  const float same = 2000 / 180.0f;
  send("resetLimits");
  check(near(arm.base.getZeroUs(), 1500) && near(arm.base.getUsPerDegree(), same), "uncalibrated base");
  check(near(arm.right.getZeroUs(), 2500) && near(arm.right.getUsPerDegree(), -same), "and right, which is reversed");
  float baseMax = arm.base.getTravelMax(), rightMin = arm.right.getTravelMin(), rightMax = arm.right.getTravelMax();

  // The horn is 6 degrees out, and the servo turns less than it should
  send("moveBaseTo", "0"); finish();
  calibrate("base", 1560, 10.5);
  check(pulse(basePin) == 1500 && near(arm.base.getCurrentAngle(), -60 / 10.5), "calibrating doesn't move it, but changes what its angle is");
  send("moveBaseTo", "45"); finish();
  check(abs(pulse(basePin) - 2033) <= 1, "then moves go to the calibrated place");
  check(near(arm.base.getZeroUs(), 1560) && near(arm.base.getUsPerDegree(), 10.5), "the calibration is reported");

  send("moveRightTo", "90"); finish();
  calibrate("right", 2450, -11);
  send("moveRightTo", "100"); finish();
  check(abs(pulse(rightPin) - 1350) <= 1, "a reversed joint");

  // Out of range or nonsense
  for(auto bad : {std::pair<double, double>{1500, 0}, {1500, -11}, {1500, 30}, {2400, 11}, {NAN, 11}, {1500, INFINITY}}) calibrate("base", bad.first, bad.second);
  check(near(arm.base.getZeroUs(), 1560) && near(arm.base.getUsPerDegree(), 10.5), "a calibration that can't be right is ignored");

  // The servo can't get to the end of the joint's range
  calibrate("base", 1700, same);
  check(near(arm.base.getTravelMax(), 72) && near(arm.base.getMaxAngle(), 72), "the travel stops where the servo does");
  send("moveBaseTo", "90"); finish();
  check(near(arm.base.getCurrentAngle(), 72) && pulse(basePin) == 2500, "so its angle is always true");

  // Restarting
  limit("left", 30, 100);
  arm.base.resetCalibration(); arm.right.resetCalibration(); arm.left.resetLimits();
  check(arm.loadSettings() && near(arm.base.getZeroUs(), 1700) && near(arm.right.getUsPerDegree(), -11), "it's saved");
  check(near(arm.left.getMinAngle(), 30) && near(arm.left.getMaxAngle(), 100), "along with the limits");
  calibrate("base", 1510, 11, false);
  arm.loadSettings();
  check(near(arm.base.getZeroUs(), 1700), "unless it's asked not to");
  send("resetCalibration");
  arm.loadSettings();
  check(near(arm.base.getZeroUs(), 1500) && near(arm.base.getMaxAngle(), baseMax) && near(arm.right.getMinAngle(), rightMin)
    && near(arm.right.getMaxAngle(), rightMax), "resetting it puts back the whole range");
  check(near(arm.left.getMinAngle(), 30), "and leaves the limits alone");

  // Limits that were saved by the firmware before this
  MeArmSavedLimits old = {{{-50, 50}, {rightMin, rightMax}, {20, 90}, {90, 160}}};
  mockSaved.assign((const char *)&old, sizeof(old)); mockSavedVersion = 1;
  check(arm.loadSettings() && near(arm.base.getMinAngle(), -50) && near(arm.left.getMaxAngle(), 90) && near(arm.grip.getMinAngle(), 90)
    && !arm.base.calibrated() && !arm.right.minLimited(), "limits from the older firmware are kept");
  std::string damaged(sizeof(MeArmSavedSettings), '\xff');
  mockSaved = damaged; mockSavedVersion = MEARM_SETTINGS_VERSION;
  check(arm.loadSettings() && !arm.base.calibrated() && near(arm.base.getMaxAngle(), baseMax), "damaged settings aren't used");
  send("resetLimits");

  // The page holds the arm still while it's being lined up
  send("moveLeftTo", "60"); finish();
  run(6000);
  check(!on(leftPin), "a servo that isn't being used is turned off");
  send("moveLeftTo", "60"); finish();
  check(on(leftPin), "telling it to stay where it is turns it on again");
}

int main(){
  arm.begin();
  run(3000);
  float min = arm.base.getMinAngle();
#ifdef ARDUINO_ARCH_RP2040
  check(min == -89 && arm.base.getMaxAngle() == 89 && arm.grip.getMinAngle() == 80 && arm.grip.getMaxAngle() == 170
    && arm.right.getMinAngle() == 50 && arm.right.getMaxAngle() == 150 && arm.left.getMinAngle() == 15 && arm.left.getMaxAngle() == 150, "the Pico board's limits");
#else
  check(min == -90 && arm.grip.getMaxAngle() == 180, "the WiFi board's limits");
#endif

  send("moveBaseTo", "0"); check(finish() >= 0, "it finishes when there's nothing to do");
  send("moveBaseTo", "45.7"); finish(); check(near(arm.base.getCurrentAngle(), 45.7), "angles can have decimals");
  send("moveRightTo", "60.5"); finish(); check(near(arm.right.getCurrentAngle(), 60.5), "and on a reversed joint");
  send("moveLeftTo", "70"); finish(); check(near(arm.left.getCurrentAngle(), 70), "left");
  send("moveGripTo", "100"); finish(); check(near(arm.grip.getCurrentAngle(), 100), "grip");
  for(const char *bad : {(const char *)NULL, "", "abc", "nan", "inf"}){
    send("moveBaseTo", bad);
    check(finish() >= 0 && near(arm.base.getCurrentAngle(), 45.7), "a bad angle doesn't move it or get stuck");
  }
  send("moveBaseTo", "-200"); finish(); check(near(arm.base.getCurrentAngle(), min), "limited");
  send("moveBaseTo", "0"); finish();

  // The same move, with and without a pause
  send("moveBaseTo", "80"); int time = finish();
  send("moveBaseTo", "0"); finish();
  send("moveBaseTo", "80");
  run(200);
  float held = arm.base.getCurrentAngle();
  send("pause"); send("pause");
  run(8000); // long enough for the servo to time out
  check(held > 1 && held < 79 && arm.base.getCurrentAngle() == held && mockBusy, "pausing holds it part way through a move");
  send("resume");
  run(1);
  check(fabsf(arm.base.getCurrentAngle() - held) < 1, "it doesn't jump when it carries on");
  int rest = finish();
  check(abs(rest + 201 - time) < 5 && near(arm.base.getCurrentAngle(), 80), "and it finishes the move at the same speed");

  // Between moves
  send("pause");
  send("moveBaseTo", "0");
  run(3000);
  check(near(arm.base.getCurrentAngle(), 80) && mockBusy, "a move that arrives while it's paused waits");
  send("resume");
  check(abs(finish() - time) < 5 && near(arm.base.getCurrentAngle(), 0), "and then runs");

  JsonObject in, &joints = in.createNestedObject("arg");
  joints["base"] = 40.5; joints["grip"] = 90.0; joints["duration"] = 1000.0;
  send("moveJointsTo", in);
  run(500); send("pause"); run(500); send("resume");
  check(abs(finish() - 520) < 5 && near(arm.base.getCurrentAngle(), 40.5) && near(arm.grip.getCurrentAngle(), 90), "several joints");

  send("moveBaseTo", "-40"); run(200); send("pause"); run(100);
  held = arm.base.getCurrentAngle();
  send("stop");
  check(finish() >= 0, "stopping while it's paused");
  run(2000);
  check(arm.base.getCurrentAngle() == held, "forgets the move");
  send("moveBaseTo", "10"); finish();
  check(near(arm.base.getCurrentAngle(), 10), "and it isn't still paused");

  send("moveBaseTo", "60"); run(200); send("pause"); run(100);
  held = arm.base.getCurrentAngle();
  mockClients = false; run(100); mockClients = true; run(1000);
  check(arm.base.getCurrentAngle() == held && !mockBusy, "closing the page while it's paused stops it");
  send("moveBaseTo", "10"); finish();
  check(near(arm.base.getCurrentAngle(), 10), "and the next page can move it");

  mockClients = false;
  send("moveBaseTo", "60"); run(200); send("pause"); held = arm.base.getCurrentAngle(); run(500);
  check(arm.base.getCurrentAngle() == held && mockBusy, "pausing over serial");
  send("resume"); finish();
  check(near(arm.base.getCurrentAngle(), 60), "and resuming");

  send("resume"); send("openGrip"); finish();
  check(near(arm.grip.getCurrentAngle(), arm.grip.getMinAngle()), "opening the grip");
  send("closeGrip"); finish();
  check(near(arm.grip.getCurrentAngle(), arm.grip.getMaxAngle()), "closing it");

  calibrationTests();

  puts(failures ? "\nSome failed" : "\nAll passed");
  return failures > 0;
}
