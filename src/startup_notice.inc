// This is a blocking Information popup, before the startup load controller.
// Acknowledge only its exact no-device informational text during startup.
#include "startup_notice_policy.h"
extern "C" void DWG2_IMP_STARTUP_NOTICE(PPCContext&,uint8_t*);
static bool Dwg2StartupStorageWindow();
extern "C" void DWG2_SUB_STARTUP_NOTICE(PPCContext&ctx,uint8_t*base){
 const uint32_t pointer=ctx.r3.u32;std::string text;
 if(pointer>=4096&&uint64_t(pointer)+512<=0x100000000ULL)for(unsigned i=0;i<512;++i){char c=char(base[pointer+i]);if(!c)break;text+=c;}
 if(Dwg2StartupStorageWindow()&&text.starts_with(dwg2::startup::kStartupStorageNoticePrefix)){
  REXLOG_INFO("DWG2 startup: auto-acknowledged storage Information popup, caller={:08X}",uint32_t(ctx.lr));return;
 }
 DWG2_IMP_STARTUP_NOTICE(ctx,base);
}
