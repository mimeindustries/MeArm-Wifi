// Stands in for the Marceau library, so that tests can call the commands directly
#pragma once
#include "Arduino.h"

namespace ArduinoJson {
  struct JsonObject;
  struct JsonVariant {
    std::string text;
    bool missing = true;
    JsonObject *object = nullptr;
    const char *asString(){ return missing || object ? NULL : text.c_str(); }
    JsonObject &asObject(){ return *object; }
    template<class T> bool is(){ return object; }
    template<class T> T as(){ return (T)atof(text.c_str()); }
    void operator=(const char *v){ text = v; missing = false; }
    void operator=(double v){ text = std::to_string(v); missing = false; }
  };
  struct JsonObject {
    std::map<std::string, JsonVariant> values;
    JsonVariant &operator[](const char *key){ return values[key]; }
    bool containsKey(const char *key){ return values.count(key) && !(values[key].missing && !values[key].object); }
    JsonObject &createNestedObject(const char *key){ return *(values[key].object = new JsonObject); }
  };
  template<int N> struct StaticJsonBuffer {
    JsonObject object;
    JsonObject &createObject(){ return object; }
  };
}
using namespace ArduinoJson;

struct MockWiFi { unsigned int localIP(){ return 0; } void softAPmacAddress(uint8_t *mac){ memset(mac, 0, 6); } };
extern MockWiFi WiFi;
extern bool mockClients;
struct MarceauWebSocket { static bool hasClients(){ return mockClients; } };

typedef void (*Fn)(JsonObject &, JsonObject &);
struct MockCmd { Fn fn; bool immediate; };
extern std::map<std::string, MockCmd> &mockCmds();
extern bool mockBusy;
extern std::string mockSaved;
extern int mockSavedVersion;
extern uint16_t mockReserved;

template<int N> struct Marceau {
  struct { bool online = false; } wifi;
  struct { char ap_ssid[33] = ""; } settings;
  void addCmd(const char *name, Fn fn, bool immediate){
    if(!mockCmds().count(name) && mockCmds().size() >= N){ printf("Too many commands for Marceau<%d>\n", N); exit(1); }
    mockCmds()[name] = {fn, immediate};
  }
  void cmdComplete(){ mockBusy = false; }
  void reserveDeviceSettings(uint16_t bytes){ mockReserved = bytes; }
  bool saveDeviceSettings(const void *data, uint16_t bytes, uint8_t version){ if(bytes + 3 > mockReserved) return false; mockSaved.assign((const char *)data, bytes); mockSavedVersion = version; return true; }
  bool loadDeviceSettings(void *data, uint16_t bytes, uint8_t version){ if(mockSaved.size() != bytes || mockSavedVersion != version || bytes + 3 > mockReserved) return false; memcpy(data, mockSaved.data(), bytes); return true; }
  void begin(){}
  void loop(){}
  void enableSerial(MockSerial &){}
  void enableWifi(){}
  void setHostname(const char *){}
  void setDefaultAPName(const char *){}
  void notify(const char *, JsonObject &){}
};
