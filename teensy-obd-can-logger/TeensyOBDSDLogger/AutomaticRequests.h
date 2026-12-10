#pragma once
#include "Config.h"
#include "Discovery.h"
namespace automatic {
enum class AutoRequestResult { Ready, NoEvidence, ScanActive, CapacityExceeded };
inline bool advertisedByAny(const Discovery &discovery,uint8_t mode,uint8_t identifier){
  if(mode==2&&identifier!=2&&discovery.allSnapshotsEmpty())return false;
  for(size_t i=0;i<discovery.count;++i)
    if(discovery.support(i,mode,identifier,0)==Discovery::Supported)return true;
  return false;
}
// Generate only positive bitmap evidence. Silence/incomplete maps cannot add
// jobs. The union is unique by mode/identifier, even with several responders.
// Preflight prevents returning a silently truncated or partially filled list.
inline AutoRequestResult buildAutomaticRequests(const Discovery &discovery,
                                                Job *jobs,size_t capacity,size_t &count){
  count=0;
  if(discovery.busy())return AutoRequestResult::ScanActive;
  const uint8_t modes[]={1,2,6,9};
  size_t needed=0;
  for(uint8_t mode:modes)for(unsigned pid=1;pid<=255;++pid)
    if((pid&31u)&&advertisedByAny(discovery,mode,uint8_t(pid)))++needed;
  if(!needed)return AutoRequestResult::NoEvidence;
  if(!jobs||needed>capacity)return AutoRequestResult::CapacityExceeded;
  for(uint8_t mode:modes)for(unsigned pid=1;pid<=255;++pid){
    if(!(pid&31u)||!advertisedByAny(discovery,mode,uint8_t(pid)))continue;
    Job &job=jobs[count++];job=Job();
    job.bytes[0]=mode;job.bytes[1]=uint8_t(pid);job.bytes[2]=0;
    job.length=mode==2?3:2;
  }
  return AutoRequestResult::Ready;
}
// Preserve the cursor and counters of jobs already scheduled.
inline void enableSnapshotJobs(const Discovery &d,Config &cfg){
  bool listed[256]={};
  for(size_t i=0;i<cfg.count;++i){
    auto &job=cfg.jobs[i];
    if(job.length!=3||job.bytes[0]!=2||job.bytes[2]!=0)continue;
    listed[job.bytes[1]]=true;
    job.enabled=d.requestSupport(job.bytes,3)!=Discovery::Unsupported;
  }
  if(!cfg.automaticRequests)return;
  for(unsigned pid=1;pid<=255;++pid){
    if(!(pid%32)||listed[pid]||!advertisedByAny(d,2,uint8_t(pid)))continue;
    // All automatic jobs are unique within the four-service, 992-entry capacity.
    auto &job=cfg.jobs[cfg.count++];job=Job();
    job.length=3;job.bytes[0]=2;job.bytes[1]=uint8_t(pid);
  }
}
}
