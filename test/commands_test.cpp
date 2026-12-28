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

  puts(failures ? "\nSome failed" : "\nAll passed");
  return failures > 0;
}
