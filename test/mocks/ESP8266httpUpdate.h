#pragma once
#define HTTP_UPDATE_OK 1
struct WiFiClient {};
struct MockUpdate {
  void rebootOnUpdate(bool){}
  int update(WiFiClient &, const char *, const char *){ return HTTP_UPDATE_OK; }
  int updateFS(WiFiClient &, const char *, const char *){ return HTTP_UPDATE_OK; }
  const char *getLastErrorString(){ return ""; }
};
extern MockUpdate ESPhttpUpdate;
