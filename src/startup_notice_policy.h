#pragma once
#include <cstdint>
#include <cstring>
#include "region_addrs.h"
namespace dwg2::startup {
#if defined(DWG2_REGION_JP)
inline constexpr char kStartupStorageNoticePrefix[]="\x83\x58\x83\x67\x83\x8C\x81\x5B\x83\x57\x8B\x40\x8A\xED\x82\xAA\x91\x49\x91\xF0\x82\xB3\x82\xEA\x82\xC4\x82\xA2\x82\xDC\x82\xB9\x82\xF1";
#else
inline constexpr char kStartupStorageNoticePrefix[]="No storage device has been selected.";
#endif
inline bool AdvanceStorageNotice(uint32_t caller,uint32_t mode,uint32_t state,const char*text){
 return caller==dwg2::addrs::kStartupLoadCaller&&mode==2&&state==1&&std::strncmp(text,kStartupStorageNoticePrefix,sizeof(kStartupStorageNoticePrefix)-1)==0;
}
}
