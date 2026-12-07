#pragma once
#include "DiagnosticCore.h"
#include "Discovery.h"
#include "Schedule.h"
namespace automatic {
inline obd::Address functionalAddress(bool extended){
  obd::Address result;result.extended=extended;result.tx=extended?0x18DB33F1:0x7DF;return result;
}
inline bool acceptsBothObd(const obd::Frame &frame){
  return functionalAddress(frame.extended).accepts(frame);
}
inline uint8_t requestAddressMask(const Discovery &inventory,const Job &job,bool automatic){
  uint8_t mask=0;
  for(unsigned format=0;format<2;++format){
    const auto support=inventory.requestSupportForFormat(job.bytes,job.length,format!=0);
    if(automatic){
      // Overflow prevents negative conclusions, not existing positive evidence.
      for(size_t i=0;i<inventory.count;++i)
        if((inventory.ecus[i].id>0x7FF)==(format!=0)&&
           inventory.support(i,job.bytes[0],job.bytes[1],job.length>2?job.bytes[2]:0)==Discovery::Supported)
          mask|=uint8_t(1u<<format);
    }
    else if((inventory.hasFormat(format!=0)||!inventory.count||inventory.overflow)&&support!=Discovery::Unsupported)
      mask|=uint8_t(1u<<format);
  }
  return mask;
}
// One engine, one active transaction: never overlap 11-bit and 29-bit requests.
class DualSchedule {
  Schedule base;int pending=-1;
public:
  struct Selection {int index;bool extended,last;};
  void begin(){base.begin();pending=-1;}
  Selection select(Job *jobs,size_t count){
    if(pending>=0){
      int index=pending;pending=-1;
      if(size_t(index)<count&&jobs[index].enabled&&(jobs[index].addressMask&2))
        return {index,true,base.lastInRound(jobs,count,size_t(index))};
    }
    const int index=base.select(jobs,count);
    if(index<0)return {-1,false,false};
    const uint8_t mask=jobs[index].addressMask;
    if(mask==3)pending=index;
    return {index,(mask&1)==0,pending<0&&base.lastInRound(jobs,count,size_t(index))};
  }
};
}
