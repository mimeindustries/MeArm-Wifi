#include "MeArmMessage.h"

#define MAX_DEPTH 6

static bool is(const char *text, PGM_P name){
  return strcmp_P(text, name) == 0;
}

static int8_t jointNumber(const char *name){
  if(is(name, PSTR("base"))) return 0;
  if(is(name, PSTR("right"))) return 1;
  if(is(name, PSTR("left"))) return 2;
  if(is(name, PSTR("grip"))) return 3;
  return -1;
}

// NAN if it doesn't start with a number
static float toNumber(const char *text, char **end){
  float number = strtod(text, end);
  return *end == text || !isfinite(number) ? NAN : number;
}

bool MeArmMessage::parse(char *text){
  cmd = NULL;
  id = "";
  arg = duration = NAN;
  save = true;
  for(uint8_t i = 0; i < 4; i++){
    for(uint8_t j = 0; j < FIELD_COUNT; j++) joints[i][j] = NAN;
  }
  p = text;
  skipSpaces();
  if(*p != '{' || !readObject(MESSAGE, -1, 0)) return false;
  skipSpaces();
  return *p == 0;
}

void MeArmMessage::skipSpaces(){
  while(*p == ' ' || *p == '\t') p++;
}

// Ends the string where its closing quote was. Escaped characters are left as
// they are, because none of the names or commands have any.
char *MeArmMessage::readString(){
  if(*p != '"') return NULL;
  char *start = ++p;
  while(*p && *p != '"'){
    if(*p == '\\' && p[1]) p++;
    p++;
  }
  if(!*p) return NULL;
  *p++ = 0;
  return start;
}

bool MeArmMessage::readObject(Level level, int8_t joint, uint8_t depth){
  if(depth > MAX_DEPTH) return false;
  p++;
  skipSpaces();
  if(*p == '}'){ p++; return true; }
  while(true){
    skipSpaces();
    const char *key = readString();
    if(!key) return false;
    skipSpaces();
    if(*p++ != ':') return false;
    if(!readValue(level, joint, key, depth)) return false;
    char next = *p++;
    if(next == '}') return true;
    if(next != ',') return false;
  }
}

bool MeArmMessage::readArray(uint8_t depth){
  if(depth > MAX_DEPTH) return false;
  p++;
  skipSpaces();
  if(*p == ']'){ p++; return true; }
  while(true){
    if(!readValue(UNKNOWN, -1, "", depth)) return false;
    char next = *p++;
    if(next == ']') return true;
    if(next != ',') return false;
  }
}

// Also skips any spaces after it
bool MeArmMessage::readValue(Level level, int8_t joint, const char *key, uint8_t depth){
  skipSpaces();
  if(*p == '{'){
    Level inside = UNKNOWN;
    if(level == MESSAGE && is(key, PSTR("arg"))){
      inside = ARG;
    }else if(level == ARG){
      joint = jointNumber(key);
      if(joint >= 0) inside = JOINT;
    }
    if(!readObject(inside, joint, depth + 1)) return false;
  }else if(*p == '['){
    if(!readArray(depth + 1)) return false;
  }else if(*p == '"'){
    char *text = readString(), *end;
    if(!text) return false;
    keep(level, joint, key, text, toNumber(text, &end));
  }else if(strncmp_P(p, PSTR("true"), 4) == 0){
    p += 4;
    keep(level, joint, key, NULL, 1);
  }else if(strncmp_P(p, PSTR("false"), 5) == 0){
    p += 5;
    keep(level, joint, key, NULL, 0);
  }else if(strncmp_P(p, PSTR("null"), 4) == 0){
    p += 4;
  }else if(*p == '-' || (*p >= '0' && *p <= '9')){
    char *end;
    float number = toNumber(p, &end);
    if(end == p) return false;
    p = end;
    keep(level, joint, key, NULL, number);
  }else{
    return false;
  }
  skipSpaces();
  return true;
}

// text is NULL unless it's a string. number is NAN if it isn't a number
void MeArmMessage::keep(Level level, int8_t joint, const char *key, const char *text, float number){
  if(level == MESSAGE){
    if(is(key, PSTR("cmd"))) cmd = text;
    // One with escaped characters could get cut in the middle of them. The page's don't have any
    else if(is(key, PSTR("id"))) id = text && !strchr(text, '\\') ? text : "";
    else if(is(key, PSTR("arg"))) arg = number;
  }else if(level == ARG){
    if(is(key, PSTR("duration"))) duration = number;
    else if(is(key, PSTR("save"))) save = number != 0;
    else{
      joint = jointNumber(key);
      if(joint >= 0) joints[joint][ANGLE] = number;
    }
  }else if(level == JOINT){
    if(is(key, PSTR("min"))) joints[joint][MIN] = number;
    else if(is(key, PSTR("max"))) joints[joint][MAX] = number;
    else if(is(key, PSTR("zero"))) joints[joint][ZERO] = number;
    else if(is(key, PSTR("perDegree"))) joints[joint][PER_DEGREE] = number;
  }
}
