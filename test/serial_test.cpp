// Runs the firmware for boards without WiFi with simulated servos, and sends it messages over serial
#include "../src/MeArm-Serial.h"
#include <EEPROM.h>
#include <Wire.h>

unsigned long mockMillis = 1000;
MockSerial Serial;
MockEEPROM EEPROM;
TwoWire Wire, Wire1;

MeArmSerial arm;
int failures = 0;
void check(bool ok, const char *what){ printf("%s %s\n", ok ? "ok  " : "FAIL", what); if(!ok) failures++; }
bool near(float a, float b){ return fabsf(a - b) < 0.06f; }
void run(int ms){ while(ms--){ mockMillis++; arm.loop(); } }
// Everything that it says in reply within that time
std::string send(const std::string &text, int ms = 5){
  Serial.output = "";
  Serial.input += text + "\n";
  run(ms);
  return Serial.output;
}
bool has(const std::string &text, const char *part){ return text.find(part) != std::string::npos; }
int pulse(int pin){ return mockServos().at(pin)->pulse; }

int main(){
  const int basePin = MEARM_DEFAULT_BASE_PIN;
  arm.begin();
  run(1000);
  check(near(arm.base.getCurrentAngle(), 0) && pulse(basePin) == 1500, "starts in the middle");

  check(send("{\"cmd\":\"version\",\"id\":\"a1\"}") == "{\"status\":\"complete\",\"id\":\"a1\",\"msg\":\"" VERSION "\"}\r\n", "version");
  check(send("{\"cmd\":\"ping\"}") == "{\"status\":\"complete\"}\r\n", "a message without an ID");
  check(send(" { \"id\" : \"a\\\"b\" , \"cmd\" : \"ping\" , \"other\" : [1, {\"cmd\":\"stop\"}, \"]\", null] } \r") == "{\"status\":\"complete\"}\r\n", "spaces, and things it doesn't use");
  check(has(send("{\"cmd\":\"fly\",\"id\":\"a\"}"), "Command not recognised"), "a command that doesn't exist");
  check(has(send("{\"id\":\"a\"}"), "\"id\":\"a\",\"msg\":\"No cmd\""), "no command");
  for(const char *bad : {"{", "{\"cmd\"", "{\"cmd\":", "{\"cmd\":\"ping\"", "{\"cmd\":\"ping\"}}", "{\"cmd\":\"ping", "[]", "hello", "{\"a\":[[[[[[[[[[1]]]]]]]]]]}", "{\"cmd\":\"moveBaseTo\",\"arg\":}", "{,}"}){
    if(!has(send(bad), "JSON parse error")){ check(false, bad); }
  }
  check(near(arm.base.getCurrentAngle(), 0), "damaged messages don't do anything");
  check(has(send(std::string(5000, '{')), "Message too long") && has(send("{\"cmd\":\"ping\"}"), "complete"), "carries on after one that's too long");

  std::string reply = send("{\"cmd\":\"moveBaseTo\",\"arg\":45,\"id\":\"m1\"}");
  check(reply == "{\"status\":\"accepted\",\"id\":\"m1\"}\r\n", "a move is accepted");
  check(has(send("{\"cmd\":\"moveBaseTo\",\"arg\":0,\"id\":\"m2\"}"), "\"id\":\"m2\",\"msg\":\"Previous command not finished\""), "and another isn't until it's finished");
  check(send("", 1000) == "{\"status\":\"complete\",\"id\":\"m1\"}\r\n" && pulse(basePin) == 2000, "then it says when it's complete");
  send("{\"cmd\":\"moveBaseTo\",\"arg\":\"-30.5\"}", 1000);
  check(near(arm.base.getCurrentAngle(), -30.5), "an angle that's in a string");
  for(const char *bad : {"\"fast\"", "null", "{}", "1e999"}) send(std::string("{\"cmd\":\"moveBaseTo\",\"arg\":") + bad + "}", 1000);
  check(near(arm.base.getCurrentAngle(), -30.5), "one that isn't a number is ignored");
  send("{\"cmd\":\"moveJointsTo\",\"arg\":{\"base\":10,\"right\":80,\"grip\":100,\"duration\":2000}}", 1500);
  check(!has(Serial.output, "complete"), "a move takes the time it's told to");
  float left = arm.left.getCurrentAngle();
  run(1000);
  check(has(Serial.output, "complete") && near(arm.base.getCurrentAngle(), 10) && near(arm.right.getCurrentAngle(), 80) && near(arm.grip.getCurrentAngle(), 100)
    && near(arm.left.getCurrentAngle(), left), "and moves several joints");
  send("{\"cmd\":\"closeGrip\"}", 1500);
  check(near(arm.grip.getCurrentAngle(), arm.grip.getMaxAngle()), "closing the grip");
  check(has(send("{\"cmd\":\"getServoState\"}"), "\"msg\":{\"base\":10.00,\"right\":80.00,\"left\":"), "the angles are reported");

  // Stopping and pausing
  send("{\"cmd\":\"moveBaseTo\",\"arg\":80,\"id\":\"p\"}", 200);
  send("{\"cmd\":\"pause\"}");
  float held = arm.base.getCurrentAngle();
  run(3000);
  check(held < 80 && near(arm.base.getCurrentAngle(), held) && !has(Serial.output, "\"p\""), "pausing");
  check(has(send("{\"cmd\":\"resume\"}", 1000), "\"id\":\"p\"") && near(arm.base.getCurrentAngle(), 80), "resuming");
  send("{\"cmd\":\"moveBaseTo\",\"arg\":-80,\"id\":\"s\"}", 200);
  reply = send("{\"cmd\":\"stop\",\"id\":\"t\"}");
  check(has(reply, "\"t\"") && reply.find("\"s\"") > reply.find("\"t\"") && arm.base.getCurrentAngle() > 0, "stopping");
  send("{\"cmd\":\"pause\"}\n{\"cmd\":\"moveBaseTo\",\"arg\":0}", 50);
  Serial.open = false; run(10); Serial.open = true;
  check(has(send("{\"cmd\":\"moveBaseTo\",\"arg\":5,\"id\":\"n\"}", 1500), "complete") && near(arm.base.getCurrentAngle(), 5), "unplugging it while it's paused doesn't leave it stuck");

  // Settings
  reply = send("{\"cmd\":\"setLimits\",\"arg\":{\"base\":{\"min\":-50},\"grip\":{\"min\":90,\"max\":120}}}", 200);
  check(has(reply, "\"base\":{\"min\":-50.00,\"max\":89.00,\"travelMin\":-89.00,\"travelMax\":89.00}") && has(reply, "\"grip\":{\"min\":90.00,\"max\":120.00"), "setting limits");
  reply = send("{\"cmd\":\"setCalibration\",\"arg\":{\"base\":{\"zero\":1560,\"perDegree\":10.5},\"left\":{\"zero\":1500},\"right\":{\"zero\":1500,\"perDegree\":50}}}", 200);
  check(has(reply, "\"base\":{\"zero\":1560.00,\"perDegree\":10.5000}") && has(reply, "\"right\":{\"zero\":2500.00,\"perDegree\":-11.1111}"), "calibrating, except for what can't be right");
  send("{\"cmd\":\"setLimits\",\"arg\":{\"base\":{\"max\":20},\"save\":false}}", 200);
  { MeArmSerial restarted; restarted.begin();
    check(near(restarted.base.getMinAngle(), -50) && restarted.base.getMaxAngle() > 60 && near(restarted.base.getZeroUs(), 1560) && near(restarted.grip.getMaxAngle(), 120)
      && !restarted.right.calibrated(), "they're saved, unless it's asked not to"); }
  EEPROM.bytes[20] ^= 1;
  { MeArmSerial restarted; restarted.begin(); check(near(restarted.base.getMinAngle(), -89) && !restarted.base.calibrated(), "damaged settings aren't used"); }
  send("{\"cmd\":\"resetLimits\"}\n{\"cmd\":\"resetCalibration\"}", 400);
  { MeArmSerial restarted; restarted.begin(); check(near(restarted.base.getMinAngle(), -89) && !restarted.base.calibrated(), "resetting them"); }
  // The longest message that the page sends
  check(has(send("{\"cmd\":\"setCalibration\",\"arg\":{\"base\":{\"zero\":1560.25,\"perDegree\":10.5123},\"right\":{\"zero\":2440.12,\"perDegree\":-11.4123},\"left\":{\"zero\":730.55,\"perDegree\":11.2345},\"grip\":{\"zero\":510.25,\"perDegree\":11.0123},\"save\":false},\"id\":\"abcdefghij\"}"), "\"zero\":510.25"), "a long message");

  printf(failures ? "%d failed\n" : "All passed\n", failures);
  return failures ? 1 : 0;
}
