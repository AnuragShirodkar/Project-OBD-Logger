#pragma once
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "ProductIdentity.h"

namespace automatic {
constexpr const char *CONFIG_DIRECTORY = "/CONFIG";
constexpr const char *CAN_LOG_DIRECTORY = "/CAN_LOG";
constexpr const char *OBD_LOG_DIRECTORY = "/OBD_LOG";
constexpr const char *OBD_CONFIG_PATH = "/CONFIG/config_obd.json";
constexpr const char *CAN_CONFIG_PATH = "/CONFIG/config_can.json";
constexpr const char *CONFIG_PATH = "/CONFIG/config.json";
constexpr const char *LEGACY_CONFIG_PATH = "/config.json";

inline bool formatLogPath(char *out,size_t capacity,unsigned index,const char *logger,bool passiveCan){
  const char *id=skidriveNumericId(logger);
  if(!id||index<1||index>=1000000)return false;
  const int length=snprintf(out,capacity,"/%s/%02u_%s_%s.%s",
    passiveCan?"CAN_LOG":"OBD_LOG",index,passiveCan?"CAN":"OBD",id,passiveCan?"ASC":"LOG");
  return length>=0&&size_t(length)<capacity;
}
template<class Storage>
bool logSequenceUsed(Storage &storage,const char *path,bool passiveCan){
  if(storage.exists(path))return true;
  if(passiveCan)return false;
  char legacy[48];const size_t n=strlen(path);
  if(n<4||n>=sizeof legacy)return true;
  memcpy(legacy,path,n+1);
  memcpy(legacy+n-3,"ASC",3);if(storage.exists(legacy))return true;
  memcpy(legacy+n-3,"TXT",3);return storage.exists(legacy);
}
inline const char *modeConfigPath(bool passiveCan){return passiveCan?CAN_CONFIG_PATH:OBD_CONFIG_PATH;}

// An existing canonical config wins even if invalid: do not silently use stale settings.
template<class Storage>
const char *configPath(Storage &storage) {
  return storage.exists(CONFIG_PATH) ? CONFIG_PATH : LEGACY_CONFIG_PATH;
}

// A regular file named CONFIG or LOGS is an error, never something to overwrite.
template<class Storage>
bool ensureDirectory(Storage &storage, const char *path) {
  if (!storage.exists(path) && !storage.mkdir(path)) return false;
  auto directory = storage.open(path);
  const bool valid = directory && directory.isDirectory();
  directory.close();
  return valid;
}
}
