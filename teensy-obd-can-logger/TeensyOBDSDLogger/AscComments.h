#pragma once
#include <stddef.h>
namespace automatic {
// Every queued fragment is a complete ASC comment line. This also keeps
// maximum ISO-TP payloads valid if log rotation falls between their fragments.
class AscComments {
public:
  void write(const char *text,void (*output)(const char *)){
    char part[320]={'/','/',' '};size_t used=3;
    for(;*text;++text){
      part[used++]=*text;
      if(*text=='\n'||used==sizeof(part)-2){
        if(*text!='\n')part[used++]='\n';
        part[used]=0;output(part);used=3;
      }
    }
    if(used>3){part[used++]='\n';part[used]=0;output(part);}
  }
};
}
