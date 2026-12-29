#include "MeArmBoard.h"
#ifdef MEARM_WIFI
#include "Arduino.h"
// This can't be included in the same file as Marceau. See MarceauWeb.h
#include <ESPAsyncWebServer.h>
#include "WebCache.h"

// This belongs to Marceau
extern AsyncWebServer server;

void beginWebCache(){
  server.addMiddleware([](AsyncWebServerRequest *request, ArMiddlewareNext next){
    next();
    AsyncWebServerResponse *response = request->getResponse();
    if(!response || response->code() != 200 || request->method() != HTTP_GET) return;
    const String &url = request->url();
    // The ones in the filesystem have this
    if(response->getHeader("Last-Modified")) return;
    if(request->hasParam("v")){
      response->addHeader("Cache-Control", "public, max-age=31536000, immutable");
    }else if(url.endsWith(".png") || url.endsWith(".ico") || url.endsWith(".svg") || url.endsWith(".mp3") || url.endsWith(".cur")){
      response->addHeader("Cache-Control", "public, max-age=86400");
    }else{
      response->addHeader("Cache-Control", "no-cache");
    }
  });
}

#endif //MEARM_WIFI
