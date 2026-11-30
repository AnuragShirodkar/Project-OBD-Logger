#pragma once
#include <stddef.h>
#include <stdio.h>
#include <string.h>
// The numeric serial is hardware-derived; dev11 renames its public prefix.
#define SKIDRIVE_FIRMWARE_BASE_VERSION "1.2.0"
#define SKIDRIVE_FIRMWARE_VERSION SKIDRIVE_FIRMWARE_BASE_VERSION "-dev12"
#define SKIDRIVE_FIRMWARE_BADGE "V" SKIDRIVE_FIRMWARE_BASE_VERSION
#define SKIDRIVE_DEVICE_ID_CAPACITY 24
#define SKIDRIVE_PRODUCT "SkiDrive"
#define SKIDRIVE_PRODUCT_LABEL "SkiDrive OBD/CAN Logger"
#define SKIDRIVE_MANUFACTURER "Skillicon Technologies"
// User-assigned engineering revision for the existing Teensy prototype only.
// Future product PCBs must receive a different approved compatibility revision.
#define SKIDRIVE_HARDWARE_REVISION "SKIDRIVE_T41_PROTO_A"

static inline int skidriveFormatDeviceId(char *out,size_t capacity,unsigned number){
  const int length=snprintf(out,capacity,"SkiDrive_%u",number);
  return length>=0&&(size_t)length<capacity;
}

// Accept old IDs for filename continuity and migration, not as a second identity.
static inline const char *skidriveNumericId(const char *name){
  if(!name)return NULL;
  const char *id=!strncmp(name,"SkiDrive_",9)?name+9:
    !strncmp(name,"OBD_",4)?name+4:NULL;
  if(!id||!*id)return NULL;
  for(const char *p=id;*p;++p)if(*p<'0'||*p>'9')return NULL;
  return id;
}
