#pragma once
#include <cstdint>
#include "region_addrs.h"
namespace dwg2::startup {
struct LoadSnapshot {
 uint32_t caller=0,mode=0,state=0,buffer=0;
 uint32_t magic=0,count=0,stride=0,occupied=0,slot_type=0,data_offset=0,interim_offset=0;
};
inline bool ValidSlot(const LoadSnapshot& s, uint32_t slot) {
 if(!s.buffer||s.magic!=0x00790001||s.count!=5||s.stride!=0x000A4000||
    slot>=s.count||!(s.occupied&(1u<<slot)))return false;
 if(uint64_t(s.buffer)+0x00334000>0x100000000ULL)return false;
 if(s.data_offset<28||s.data_offset>=s.stride-16)return false;
 if(s.slot_type==addrs::kInterimSlotType&&(s.interim_offset<28||s.interim_offset>=s.stride-16))return false;
 return true;
}
inline bool CanLoadFirstSlot(const LoadSnapshot& s) {
 return s.caller==addrs::kStartupLoadCaller&&s.mode==2&&s.state==5&&ValidSlot(s,0);
}
}
