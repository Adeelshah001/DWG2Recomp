#pragma once
#include <cstdint>
#include "region_addrs.h"
namespace dwg2::saving {
inline constexpr uint32_t kResultsSaveCaller = dwg2::addrs::kResultsSaveCaller;
inline constexpr uint32_t kResultsSaveVtable = dwg2::addrs::kResultsSaveVtable;

inline bool IsMissionSaveCaller(uint32_t caller) {
 return caller == kResultsSaveCaller || caller == dwg2::addrs::kMissionSaveCaller;
}

inline bool IsAutomaticSaveCaller(uint32_t caller) {
 return caller == dwg2::addrs::kAutoSaveOptionsCaller || IsMissionSaveCaller(caller);
}

struct Snapshot {
 uint32_t caller=0,mode=0,state=0,ready=0,buffer=0;
 uint32_t magic=0,count=0,stride=0,occupied=0,data_offset=0;
};
inline bool CanSaveFirstSlot(const Snapshot& s, bool enabled = true) {
 if(!enabled)return false;
 // Dedicated save-screen update entry points; the Options save/load controller
 // (USA/EU 82168934/82168984, JP 8212670C/8212673C) and load callers remain untouched.
 if(!IsAutomaticSaveCaller(s.caller))return false;
 if(s.mode!=0||s.state!=5||s.ready!=2||!s.buffer)return false;
 if(uint64_t(s.buffer)+0x00334000>0x100000000ULL)return false;
 if(s.magic!=0x00790001||s.count!=5||s.stride!=0x000A4000)return false;
 // A valid existing container is required. First-time/damaged-save recovery
 // remains in the game's original UI rather than guessing how to initialize it.
 if(s.data_offset<28||s.data_offset>=s.stride-16)return false;
 return true;
}

inline bool CanShortenMissionSaveMessage(uint32_t state, uint32_t result, int32_t timer) {
 return state == 8 && (result & 1) != 0 && timer > 0;
}

inline bool CanStartResultsSave(uint32_t vtable, uint32_t state, uint32_t dialog_phase, bool enabled = true) {
 return enabled && vtable == kResultsSaveVtable && state == 0 && (dialog_phase == 4 || dialog_phase == 5);
}
}
