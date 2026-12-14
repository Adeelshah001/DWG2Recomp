#include <rex/ppc/context.h>
#include <rex/image_info.h>
#include "camera_control.h"
#include "region_addrs.h"
#include <bit>
#include <cmath>
extern "C" __declspec(dllimport) int Dwg2FovPercent();
extern "C" void DWG2_IMP_CAMERA_PROJ(PPCContext&,uint8_t*);
// Guest implementations and mappings are generated from the user's ISO locally.
#ifdef _WIN32
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif
extern const rex::PPCImageInfo PPCImageConfig;
extern "C" void DWG2_SUB_BOOT_INIT(PPCContext&, uint8_t*);
extern "C" void DWG2_SUB_BOOT_UPDATE(PPCContext&, uint8_t*);
// Same volatile big-endian accesses and physical-window offset as the pinned SDK.
#ifndef REX_LOAD_U32
#if REX_PLATFORM_WIN32 || (REX_PLATFORM_MAC && REX_ARCH_ARM64)
#define DWG2_PHYS_OFFSET(x) ((uint32_t(x) >= 0xE0000000u) ? 0x1000u : 0u)
#else
#define DWG2_PHYS_OFFSET(x) 0u
#endif
#define REX_LOAD_U32(x) __builtin_bswap32(*(volatile uint32_t*)(base + uint32_t(x) + DWG2_PHYS_OFFSET(x)))
#define REX_STORE_U32(x,y) (*(volatile uint32_t*)(base + uint32_t(x) + DWG2_PHYS_OFFSET(x)) = __builtin_bswap32(y))
#endif
// Original host hook over the generated weak alias. Direct and indirect calls
// both reach this entry; the always-original generated implementation is kept.
extern "C" void DWG2_SUB_CAMERA_PROJ(PPCContext& ctx,uint8_t* base) {
#if defined(DWG2_REGION_JP)
  // D3D9LTCG inlined the angle wrapper into sub_822C0F58(camera); temporarily
  // scale camera+328 when perspective mode==0 and restore the base angle after.
  const uint32_t camera=ctx.r3.u32;
  uint32_t saved_bits=0;
  bool restored=false;
  if(camera&&REX_LOAD_U32(camera+344)==0) {
    saved_bits=REX_LOAD_U32(camera+328);
    const float orig_angle=std::bit_cast<float>(saved_bits);
    if(std::isfinite(orig_angle)&&orig_angle>0.0f&&orig_angle<3.1415927f) {
      const float adj=static_cast<float>(dwg2::camera::AdjustedAngle(double(orig_angle),Dwg2FovPercent()));
      if(adj!=orig_angle) { REX_STORE_U32(camera+328,std::bit_cast<uint32_t>(adj)); restored=true; }
    }
  }
  DWG2_IMP_CAMERA_PROJ(ctx,base);
  if(restored)REX_STORE_U32(camera+328,saved_bits);
#else
  ctx.f1.f64=dwg2::camera::AdjustedAngle(ctx.f1.f64,Dwg2FovPercent());
  DWG2_IMP_CAMERA_PROJ(ctx,base);
#endif
}
#include <rex/rex_app.h>
#include <rex/system/function_dispatcher.h>
#include <rex/system/flags.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include "camera_refresh.h"
extern "C" void DWG2_IMP_CAMERA_REFRESH_A(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_CAMERA_REFRESH_B(PPCContext&,uint8_t*);
static thread_local dwg2::camera::RefreshTracker dwg2_camera_refresh;
static void Dwg2RefreshCamera(PPCContext& ctx,uint8_t* base) {
  const uint32_t object=ctx.r3.u32;
  const int percent=Dwg2FovPercent();
  if(dwg2_camera_refresh.NeedsRefresh(object,percent)) {
    const uint32_t dirty=object+353;
    *(volatile uint8_t*)(base+dirty+DWG2_PHYS_OFFSET(dirty))=1;
    if(percent)
      REXLOG_INFO("DWG2 FOV: refreshing camera 0x{:08X}, projection mode {}, original angle {}, boost {}%",
        object,REX_LOAD_U32(object+344),std::bit_cast<float>(REX_LOAD_U32(object+328)),percent);
  }
}
extern "C" void DWG2_SUB_CAMERA_REFRESH_A(PPCContext& ctx,uint8_t* base) {
  Dwg2RefreshCamera(ctx,base);DWG2_IMP_CAMERA_REFRESH_A(ctx,base);
}
extern "C" void DWG2_SUB_CAMERA_REFRESH_B(PPCContext& ctx,uint8_t* base) {
  Dwg2RefreshCamera(ctx,base);DWG2_IMP_CAMERA_REFRESH_B(ctx,base);
}

#include "fov_visibility.h"
#include <cfenv>
#include <array>
#include <windows.h>
REXCVAR_DEFINE_BOOL(dwg2_diag_trace, false, "DWG2", "Enable verbose per-frame FOV visibility diagnostics");
// Observational only: no visibility return, matrix, range, scene pointer, or
// guest register is changed. Logs remain private and are bounded per thread.
static void Dwg2VisibilityTrace(const char* stage,unsigned phase,uint32_t data,uint32_t output,uint8_t* base) {
 if(!data||uint64_t(data)+336>0x100000000ULL)return;
 const int boost=Dwg2FovPercent();
 struct Entry {uint32_t data=0;unsigned phase=0;int boost=-1;ULONGLONG tick=0;};
 static thread_local std::array<Entry,32> entries{};
 static thread_local unsigned next=0,budget=0;
 static thread_local ULONGLONG window=0;
 const auto now=GetTickCount64();if(now-window>=5000){window=now;budget=24;}
 if(!budget)return;
 Entry* selected=nullptr;for(auto& e:entries)if(e.data==data&&e.phase==phase){selected=&e;break;}
 if(selected&&selected->boost==boost&&now-selected->tick<5000)return;
 if(!selected)selected=&entries[next++%entries.size()];
 *selected={data,phase,boost,now};--budget;
 struct FloatingEnvironment {std::fenv_t saved;FloatingEnvironment(){std::fegetenv(&saved);}~FloatingEnvironment(){std::fesetenv(&saved);}} preserve;
 auto read=[&](uint32_t offset){return std::bit_cast<float>(REX_LOAD_U32(data+offset));};
 dwg2::camera::ProjectionSample sample{read(312),read(316),read(176),read(196),REX_LOAD_U32(data+328)};
 REXLOG_INFO("DWG2 FOV visibility: stage={} camera_data=0x{:08X} boost={} mode={} original_angle={} aspect={} projection_x={} projection_y={} projection_kind={}",
   stage,data,boost,sample.mode,sample.original_angle,sample.aspect,sample.x,sample.y,dwg2::camera::ProjectionKind(sample,boost));
 if(phase==1&&output&&uint64_t(output)+176<=0x100000000ULL)
  REXLOG_INFO("DWG2 FOV bounds: object=0x{:08X} left={} bottom={} right={} top={}",output,
   std::bit_cast<float>(REX_LOAD_U32(output+144)),std::bit_cast<float>(REX_LOAD_U32(output+148)),
   std::bit_cast<float>(REX_LOAD_U32(output+160)),std::bit_cast<float>(REX_LOAD_U32(output+164)));
}
extern "C" void DWG2_IMP_SCENE_CAM_INPUT(PPCContext&,uint8_t*);
extern "C" void DWG2_SUB_SCENE_CAM_INPUT(PPCContext& ctx,uint8_t* base) {
 if (REXCVAR_GET(dwg2_diag_trace)) Dwg2VisibilityTrace("scene_camera_input",0,ctx.r5.u32,0,base);
 DWG2_IMP_SCENE_CAM_INPUT(ctx,base);
}
extern "C" void DWG2_IMP_SCENE_BOUNDS(PPCContext&,uint8_t*);
extern "C" void DWG2_SUB_SCENE_BOUNDS(PPCContext& ctx,uint8_t* base) {
 const uint32_t data=ctx.r4.u32,object=ctx.r3.u32;
 DWG2_IMP_SCENE_BOUNDS(ctx,base);
 if (REXCVAR_GET(dwg2_diag_trace)) Dwg2VisibilityTrace("scene_bounds",1,data,object,base);
}
extern "C" void DWG2_IMP_VIS_MATRIX_INPUT(PPCContext&,uint8_t*);
extern "C" void DWG2_SUB_VIS_MATRIX_INPUT(PPCContext& ctx,uint8_t* base) {
 if (REXCVAR_GET(dwg2_diag_trace)) Dwg2VisibilityTrace("visibility_matrix_input",2,ctx.r5.u32,0,base);
 DWG2_IMP_VIS_MATRIX_INPUT(ctx,base);
}

#include "fov_effects.h"
static bool Dwg2TryScaleFov(uint32_t data,uint32_t caller,dwg2::camera::FovCallKind kind,float input,float& output,const char* stage,unsigned phase,uint8_t* base) {
 if(!data||uint64_t(data)+336>0x100000000ULL)return false;
 const int boost=Dwg2FovPercent();bool apply=false;
 {std::fenv_t saved;std::fegetenv(&saved);
  auto read=[&](uint32_t o){return std::bit_cast<float>(REX_LOAD_U32(data+o));};
  dwg2::camera::ProjectionSample sample{read(312),read(316),read(176),read(196),REX_LOAD_U32(data+328)};
  apply=dwg2::camera::ScaleFovInput(sample,boost,caller,kind,input,output);
  std::fesetenv(&saved);
 }
 if(apply&&REXCVAR_GET(dwg2_diag_trace))Dwg2VisibilityTrace(stage,phase,data,0,base);
 return apply;
}
extern "C" void DWG2_IMP_FOV_TRIG_HALF(PPCContext&,uint8_t*);
extern "C" void DWG2_SUB_FOV_TRIG_HALF(PPCContext& ctx,uint8_t* base) {
 // Scale verified camera-frustum callers reading payload+312 / camera+328.
 const uint32_t caller=uint32_t(ctx.lr);
 uint32_t data=0;
 switch(caller) {
#if defined(DWG2_REGION_JP)
  case dwg2::addrs::kFovTrigCaller0: data=ctx.r30.u32?ctx.r30.u32+16u:0u; break;
  case dwg2::addrs::kFovTrigCaller1: case dwg2::addrs::kFovTrigCaller3: data=ctx.r30.u32; break;
  case dwg2::addrs::kFovTrigCaller2: data=ctx.r29.u32; break;
#else
  case dwg2::addrs::kFovTrigCaller0: data=ctx.r30.u32; break;
  case dwg2::addrs::kFovTrigCaller1: data=ctx.r1.u32?ctx.r1.u32+352u:0u; break;
  case dwg2::addrs::kFovTrigCaller2: case dwg2::addrs::kFovTrigCaller3: case dwg2::addrs::kFovTrigCaller4: data=ctx.r29.u32; break;
  case dwg2::addrs::kFovTrigCaller5: case dwg2::addrs::kFovTrigCaller6: data=ctx.r1.u32?ctx.r1.u32+112u:0u; break;
  case dwg2::addrs::kFovTrigCaller7: case dwg2::addrs::kFovTrigCaller8: data=ctx.r1.u32?ctx.r1.u32+176u:0u; break;
  case dwg2::addrs::kFovTrigCaller9: data=ctx.r30.u32?ctx.r30.u32+16u:0u; break;
#endif
 }
#if defined(DWG2_REGION_JP)
 const char* stage=(caller==dwg2::addrs::kFovTrigCaller0)?"culling_frustum_corrected":"effects_frustum_corrected";
#else
 const char* stage=(caller==dwg2::addrs::kFovTrigCaller9)?"culling_frustum_corrected":"effects_frustum_corrected";
#endif
 float adjusted=0;
 if(data&&Dwg2TryScaleFov(data,caller,dwg2::camera::FovCallKind::TrigHalfAngle,ctx.v1.f32[3],adjusted,stage,3,base))
  ctx.v1.f32[3]=adjusted;
 DWG2_IMP_FOV_TRIG_HALF(ctx,base);
}
extern "C" void DWG2_IMP_FOV_TAN_HALF(PPCContext&,uint8_t*);
extern "C" void DWG2_SUB_FOV_TAN_HALF(PPCContext& ctx,uint8_t* base) {
 const uint32_t caller=uint32_t(ctx.lr);
 uint32_t data=0;
 switch(caller) {
#if defined(DWG2_REGION_JP)
  case dwg2::addrs::kFovTanCaller0: data=ctx.r30.u32; break;
#else
  case dwg2::addrs::kFovTanCaller0: data=ctx.r31.u32?ctx.r31.u32+16u:0u; break;
  case dwg2::addrs::kFovTanCaller1: data=ctx.r31.u32; break;
  case dwg2::addrs::kFovTanCaller2: data=ctx.r30.u32; break;
#endif
 }
 float adjusted=0;
 if(data&&Dwg2TryScaleFov(data,caller,dwg2::camera::FovCallKind::TanHalfAngle,float(ctx.f1.f64),adjusted,"vfx_frustum_corrected",4,base))
  ctx.f1.f64=double(adjusted);
 DWG2_IMP_FOV_TAN_HALF(ctx,base);
}
extern "C" void DWG2_IMP_FOV_FULL_ANGLE(PPCContext&,uint8_t*);
extern "C" void DWG2_SUB_FOV_FULL_ANGLE(PPCContext& ctx,uint8_t* base) {
 const uint32_t caller=uint32_t(ctx.lr);
#if defined(DWG2_REGION_JP)
 uint32_t data=0;
 switch(caller) {
  case dwg2::addrs::kFovFullCaller0: case dwg2::addrs::kFovFullCaller1: data=ctx.r31.u32; break;
  case dwg2::addrs::kFovFullCaller2: data=ctx.r8.u32; break;
  case dwg2::addrs::kFovFullCaller3: case dwg2::addrs::kFovFullCaller4: data=ctx.r11.u32; break;
 }
#else
 const uint32_t data=(caller==dwg2::addrs::kFovFullCaller0)?ctx.r31.u32:0u;
#endif
 float adjusted=0;
 if(data&&Dwg2TryScaleFov(data,caller,dwg2::camera::FovCallKind::FullAngle,float(ctx.f1.f64),adjusted,"culling_tan_corrected",5,base))
  ctx.f1.f64=double(adjusted);
 DWG2_IMP_FOV_FULL_ANGLE(ctx,base);
}

#ifndef REX_LOAD_U8
#define REX_LOAD_U8(x) (*(volatile uint8_t*)(base+uint32_t(x)+DWG2_PHYS_OFFSET(x)))
#define REX_STORE_U8(x,y) (*(volatile uint8_t*)(base+uint32_t(x)+DWG2_PHYS_OFFSET(x))=uint8_t(y))
#endif
extern "C" void DWG2_SUB_CTRL_NINE_WAY(PPCContext&,uint8_t*);
#include "save_write_guard.inc"
#include "pc_storage_text.inc"
#include "startup_notice.inc"
static void Dwg2ResetAffinityTracker();
#include "title_quit.inc"
#include "startup_load.h"
#include "achievement_recovery.h"
#include "startup_notice_policy.h"
#include "automatic_save.h"
extern "C" void DWG2_IMP_SAVE_LOAD_CTRL(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_SAVE_LOAD_ACTION(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_RESULTS_SAVE_PROMPT(PPCContext&,uint8_t*);
namespace {
#if defined(DWG2_REGION_JP)
inline constexpr uint32_t kSaveCtrlResultOff=976u,kSaveCtrlStateOff=980u,kSaveCtrlModeOff=984u;
inline constexpr uint32_t kSaveCtrlSlotOff=988u,kSaveCtrlBufferOff=992u,kSaveCtrlWaitTimerOff=1004u;
inline constexpr uint32_t kSaveCtrlReadyOff=1040u,kSaveCtrlHoldOff=1056u,kResultsSaveSelOff=340u;
#else
inline constexpr uint32_t kSaveCtrlResultOff=1744u,kSaveCtrlStateOff=1748u,kSaveCtrlModeOff=1752u;
inline constexpr uint32_t kSaveCtrlSlotOff=1756u,kSaveCtrlBufferOff=1760u,kSaveCtrlWaitTimerOff=1772u;
inline constexpr uint32_t kSaveCtrlReadyOff=1808u,kSaveCtrlHoldOff=1824u,kResultsSaveSelOff=588u;
#endif
}
static std::atomic<bool> dwg2_startup_load_attempted{false};
static std::atomic<bool> dwg2_startup_storage_window{true};
static bool Dwg2StartupStorageWindow(){return dwg2_startup_storage_window.load()&&!dwg2_startup_load_attempted.load();}
static bool Dwg2AutosaveEnabled() {
  using QueryFn = int (*)(int);
  static QueryFn fn = []() -> QueryFn {
    HMODULE mod = GetModuleHandleW(L"rexruntime.dll");
    return mod ? reinterpret_cast<QueryFn>(GetProcAddress(mod, "Dwg2GraphicsValue")) : nullptr;
  }();
  return fn ? (fn(17) != 0) : true;
}
extern "C" void DWG2_SUB_RESULTS_SAVE_PROMPT(PPCContext& ctx,uint8_t* base) {
  const uint32_t object=ctx.r3.u32;
  if(object&&dwg2::saving::CanStartResultsSave(REX_LOAD_U32(object),REX_LOAD_U32(object+8),
                                              REX_LOAD_U32(object+64),Dwg2AutosaveEnabled())) {
    // Use the Results dialog's original Yes destination. Retry prompts stay native.
    REX_STORE_U32(object+kResultsSaveSelOff,0);
    REX_STORE_U32(object+8,4);
    REXLOG_INFO("DWG2 automatic save: accepted post-mission Results save prompt");
  }
  DWG2_IMP_RESULTS_SAVE_PROMPT(ctx,base);
}
extern "C" void DWG2_SUB_CHECK_ACHIEVEMENTS(PPCContext&,uint8_t*);
extern "C" __declspec(dllimport) int Dwg2RecoverAchievements(uint32_t title,uint32_t mask);

static void RecoverLoadedAchievements(const PPCContext& ctx,uint8_t* base,uint32_t object) {
  const auto slot=REX_LOAD_U32(object+kSaveCtrlSlotOff);
  dwg2::startup::LoadSnapshot s;
  s.buffer=REX_LOAD_U32(object+kSaveCtrlBufferOff);
  if(slot>=5||!s.buffer||uint64_t(s.buffer)+0x334000>0x100000000ULL)return;
  s.magic=REX_LOAD_U32(s.buffer);s.count=REX_LOAD_U32(s.buffer+4);
  s.stride=REX_LOAD_U32(s.buffer+8);s.occupied=REX_LOAD_U32(s.buffer+12);
  const uint32_t entry=s.buffer+16+slot*0xA4000;
  s.slot_type=REX_LOAD_U32(entry);s.data_offset=REX_LOAD_U32(entry+20);
  s.interim_offset=REX_LOAD_U32(entry+24);
  if(!dwg2::startup::ValidSlot(s,slot))return;
  const auto allowed=dwg2::recovery::EligibleMask(
      [&](uint32_t p){return REX_LOAD_U32(p);},
      [&](uint32_t p){return __builtin_bswap16(*reinterpret_cast<volatile uint16_t*>(base+p));});
  if(!allowed||ctx.r1.u32<4096){
    REXLOG_WARN("DWG2 recovery: skipped uninitialized career tables for slot {}",slot+1);
    return;
  }
  // Use the game's read-only checker in a separate guest frame. Keep its
  // 30 words clear of the caller's register saves and the ABI argument area.
  PPCContext check=ctx;
  check.r1.u64=ctx.r1.u32-384;
  const uint32_t flags=check.r1.u32+128;
  check.r3.u64=flags;
  DWG2_SUB_CHECK_ACHIEVEMENTS(check,base);
  uint32_t mask=0;
  for(unsigned i=0;i<dwg2::addrs::kLocalAwardCount;++i)
    if(REX_LOAD_U32(flags+4*i))mask|=1u<<i;
  mask&=allowed;
  const int restored=mask?Dwg2RecoverAchievements(dwg2::addrs::kCareerTitle,mask):0;
  REXLOG_INFO("DWG2 recovery: slot={}, eligible={}, restored={}",slot+1,std::popcount(mask),restored);
}

extern "C" void DWG2_SUB_SAVE_LOAD_CTRL(PPCContext& ctx,uint8_t* base) {
  const uint32_t object=ctx.r3.u32,caller=uint32_t(ctx.lr);
  static thread_local uint32_t mission_save_object=0;
  auto begin_load=[&] {
    if(caller!=dwg2::addrs::kStartupLoadCaller||dwg2_startup_load_attempted.load())return;
    dwg2::startup::LoadSnapshot s;
    s.caller=caller;s.mode=REX_LOAD_U32(object+kSaveCtrlModeOff);s.state=REX_LOAD_U32(object+kSaveCtrlStateOff);
    if(s.mode!=2||s.state!=5)return;
    s.buffer=REX_LOAD_U32(object+kSaveCtrlBufferOff);
    if(!s.buffer||uint64_t(s.buffer)+0x00334000>0x100000000ULL)return;
    s.magic=REX_LOAD_U32(s.buffer);s.count=REX_LOAD_U32(s.buffer+4);
    s.stride=REX_LOAD_U32(s.buffer+8);s.occupied=REX_LOAD_U32(s.buffer+12);
    s.slot_type=REX_LOAD_U32(s.buffer+16);s.data_offset=REX_LOAD_U32(s.buffer+36);
    s.interim_offset=REX_LOAD_U32(s.buffer+40);
    if(!dwg2::startup::CanLoadFirstSlot(s))return;
    bool expected=false;if(!dwg2_startup_load_attempted.compare_exchange_strong(expected,true))return;
    // Enter the same load operation as confirming occupied slot 01 in startup
    // mode. Keep the original ready checks, data application and error paths.
    REX_STORE_U32(object+kSaveCtrlSlotOff,0);REX_STORE_U32(object+kSaveCtrlStateOff,7);
    PPCContext action=ctx;action.r3.u32=object;action.r4.u32=4;
    DWG2_IMP_SAVE_LOAD_ACTION(action,base);
    // Only the cosmetic startup hold is shortened. No I/O completion/result is
    // manufactured, and manual load/save dialogs retain their original timing.
    REX_STORE_U32(object+kSaveCtrlWaitTimerOff,25);REX_STORE_U32(object+kSaveCtrlHoldOff,0);
    REXLOG_INFO("DWG2 startup: loading slot 01 through original load operation");
  };
  auto begin_save=[&] {
    if(!Dwg2AutosaveEnabled())return;
    dwg2::saving::Snapshot s;s.caller=caller;
    if(!dwg2::saving::IsAutomaticSaveCaller(caller))return;
    s.mode=REX_LOAD_U32(object+kSaveCtrlModeOff);s.state=REX_LOAD_U32(object+kSaveCtrlStateOff);s.ready=REX_LOAD_U32(object+kSaveCtrlReadyOff);
    if(s.mode!=0||s.state!=5||s.ready!=2)return;
    s.buffer=REX_LOAD_U32(object+kSaveCtrlBufferOff);
    if(!s.buffer||uint64_t(s.buffer)+0x00334000>0x100000000ULL)return;
    s.magic=REX_LOAD_U32(s.buffer);s.count=REX_LOAD_U32(s.buffer+4);s.stride=REX_LOAD_U32(s.buffer+8);
    s.occupied=REX_LOAD_U32(s.buffer+12);s.data_offset=REX_LOAD_U32(s.buffer+36);
    if(!dwg2::saving::CanSaveFirstSlot(s,true))return;
    // Same state/message as accepting an overwrite of slot01. The original
    // state7 save operation, completion polling and error presentation run.
    // No write, serializer result, success flag or I/O wait is fabricated.
    REX_STORE_U32(object+kSaveCtrlSlotOff,0);REX_STORE_U32(object+kSaveCtrlStateOff,7);
    PPCContext action=ctx;action.r3.u32=object;action.r4.u32=10;
    DWG2_IMP_SAVE_LOAD_ACTION(action,base);
    if(dwg2::saving::IsMissionSaveCaller(caller))mission_save_object=object;
    REXLOG_INFO("DWG2 automatic save: selected slot01 through original save operation, caller={:08X}",caller);
  };
  begin_load();begin_save();
  const bool mission_caller=dwg2::saving::IsMissionSaveCaller(caller);
  const bool saving_mission_slot=mission_caller&&object&&mission_save_object==object&&
      REX_LOAD_U32(object+kSaveCtrlModeOff)==0&&REX_LOAD_U32(object+kSaveCtrlStateOff)==7&&REX_LOAD_U32(object+kSaveCtrlSlotOff)==0;
  if(!saving_mission_slot&&(mission_caller||mission_save_object==object))mission_save_object=0;
  if(object&&REX_LOAD_U32(object+kSaveCtrlModeOff)==2)Dwg2ResetAffinityTracker();
  const bool loading=object&&dwg2::recovery::Loading(REX_LOAD_U32(object+kSaveCtrlModeOff),
      REX_LOAD_U32(object+kSaveCtrlStateOff),REX_LOAD_U32(object+kSaveCtrlBufferOff+8),
      REX_LOAD_U32(object+kSaveCtrlResultOff));
  DWG2_IMP_SAVE_LOAD_CTRL(ctx,base);
  if(loading&&dwg2::recovery::Applied(REX_LOAD_U32(object+kSaveCtrlStateOff),
                                     REX_LOAD_U32(object+kSaveCtrlResultOff)))
    RecoverLoadedAchievements(ctx,base,object);
  if(saving_mission_slot) {
    const uint32_t state=REX_LOAD_U32(object+kSaveCtrlStateOff);
    if(state!=7) {
      mission_save_object=0;
      if(dwg2::saving::CanShortenMissionSaveMessage(state,REX_LOAD_U32(object+kSaveCtrlResultOff),
                                                   static_cast<int32_t>(REX_LOAD_U32(object+kSaveCtrlWaitTimerOff)))) {
        // The native update still dismisses its widget and closes the save screen.
        REX_STORE_U32(object+kSaveCtrlHoldOff,0);
        REXLOG_INFO("DWG2 automatic save: post-mission slot01 write confirmed; continuing");
      }
    }
  }
  begin_load();begin_save();
  if(caller==dwg2::addrs::kStartupLoadCaller&&ctx.r3.u32==0)dwg2_startup_storage_window.store(false);
}
REXCVAR_DEFINE_BOOL(dwg2_skip_startup_logos, true, "DWG2", "Skip startup branding using original pre-title storage transition");
static void Dwg2BootInit(PPCContext& ctx, uint8_t* base) {
  const uint32_t object = ctx.r3.u32;
  DWG2_SUB_BOOT_INIT(ctx, base);
  if (REXCVAR_GET(dwg2_skip_startup_logos) &&
      REX_LOAD_U32(object) == dwg2::addrs::kBootVtable && REX_LOAD_U32(object+12) == 1) {
    // Original initialization/resources are complete. State 7 retains the original
    // storage readiness checks, title transition, and subsequent resource cleanup.
    REX_STORE_U32(object+8, 31);
    REX_STORE_U32(object+12, 7);
    REXLOG_INFO("DWG2 startup: branding skipped; original storage/title transition retained");
  }
}
static void Dwg2BootUpdate(PPCContext& ctx, uint8_t* base) {
  const uint32_t object = ctx.r3.u32;
  DWG2_SUB_BOOT_UPDATE(ctx, base);
#if defined(DWG2_REGION_JP)
  constexpr uint32_t kExpectedSplashState = 78u;
#else
  constexpr uint32_t kExpectedSplashState = 83u;
#endif
  if (REXCVAR_GET(dwg2_skip_startup_logos) &&
      REX_LOAD_U32(object) == dwg2::addrs::kBootVtable &&
      REX_LOAD_U32(object+12) == 7 &&
      REX_LOAD_U32(dwg2::addrs::kGameModeState) == 2 &&
      REX_LOAD_U32(dwg2::addrs::kBootSplashState) == kExpectedSplashState &&
      REX_LOAD_U32(dwg2::addrs::kBootSplashSubstate) == 3) {
    // Match the original opening movie completion branch: loading state 18,
    // substate 0. Storage readiness and boot resource cleanup remain original.
    REX_STORE_U32(dwg2::addrs::kLoadingSubstate, 0);
    REX_STORE_U32(dwg2::addrs::kGameModeState, 18);
    REXLOG_INFO("DWG2 startup: opening movie bypassed through original completion transition");
  }
}
#if !defined(DWG2_REGION_JP)
extern "C" void DWG2_IMP_BOOT_LANG(PPCContext&, uint8_t*);
static uint32_t Dwg2MapUserLanguageToGameIndex(uint32_t user_lang) {
  switch (user_lang) {
    case 4: return 2;
    case 3: return 3;
    case 6: return 4;
    case 5: return 5;
    default: return 1;
  }
}
extern "C" void DWG2_SUB_BOOT_LANG(PPCContext& ctx, uint8_t* base) {
  const uint32_t user_lang = REXCVAR_GET(user_language);
  const uint32_t game_lang = Dwg2MapUserLanguageToGameIndex(user_lang);
  REX_STORE_U32(dwg2::addrs::kBootGameLang, game_lang);
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true, std::memory_order_relaxed)) {
    REXLOG_INFO("DWG2 language: user_language={} -> game_lang={}", user_lang, game_lang);
  }
  DWG2_IMP_BOOT_LANG(ctx, base);
}
#endif
namespace dwg2::hooks {
void RegisterTimingFpsHooks(rex::runtime::FunctionDispatcher*);
}
#include "affinity_hooks.inc"
static void Dwg2ResetAffinityTracker() { dwg2::affinity_hooks::ResetTracker(); }

class Dwg2App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;
  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<Dwg2App>(new Dwg2App(ctx, "dwg2", PPCImageConfig));
  }
 protected:
  void OnPostLaunchModule(rex::system::XThread*) override {
    auto* dispatcher = runtime()->function_dispatcher();
    if(!dispatcher->GetFunction(dwg2::addrs::kAddrRequiredPchFn))throw std::runtime_error("Local generator omitted required guest routine");
    dwg2_title_graphics=static_cast<rex::graphics::GraphicsSystem*>(runtime()->graphics_system());
    dwg2_title_window.store(window()?static_cast<HWND>(window()->GetNativeWindowHandle()):nullptr);
    if(dispatcher->GetFunction(dwg2::addrs::kAddrPcStorageText)!=&DWG2_SUB_PC_STORAGE_TEXT)throw std::runtime_error("PC storage text hook is not active");
    if(dispatcher->GetFunction(dwg2::addrs::kAddrTitleDraw)!=&DWG2_SUB_TITLE_DRAW||dispatcher->GetFunction(dwg2::addrs::kAddrTitleUpdate)!=&DWG2_SUB_TITLE_UPDATE||dispatcher->GetFunction(dwg2::addrs::kAddrTitleExit)!=&DWG2_SUB_TITLE_EXIT||dispatcher->GetFunction(dwg2::addrs::kAddrTitleCleanup)!=&DWG2_SUB_TITLE_CLEANUP)
      throw std::runtime_error("Title quit hooks do not match the supplied game build");
    if(dispatcher->GetFunction(dwg2::addrs::kAddrCameraProj)!=&DWG2_SUB_CAMERA_PROJ)
      throw std::runtime_error("DWG2 perspective hook does not match this game build");
    if(dispatcher->GetFunction(dwg2::addrs::kAddrCameraRefreshA)!=&DWG2_SUB_CAMERA_REFRESH_A||
       dispatcher->GetFunction(dwg2::addrs::kAddrCameraRefreshB)!=&DWG2_SUB_CAMERA_REFRESH_B)
      throw std::runtime_error("DWG2 camera refresh hooks do not match this game build");
    if(dispatcher->GetFunction(dwg2::addrs::kAddrFovTrigHalf)!=&DWG2_SUB_FOV_TRIG_HALF||
       dispatcher->GetFunction(dwg2::addrs::kAddrFovTanHalf)!=&DWG2_SUB_FOV_TAN_HALF||
       dispatcher->GetFunction(dwg2::addrs::kAddrFovFullAngle)!=&DWG2_SUB_FOV_FULL_ANGLE)
      throw std::runtime_error("DWG2 effects frustum hook does not match this build");
    if(dispatcher->GetFunction(dwg2::addrs::kAddrSceneCamInput)!=&DWG2_SUB_SCENE_CAM_INPUT||dispatcher->GetFunction(dwg2::addrs::kAddrSceneBounds)!=&DWG2_SUB_SCENE_BOUNDS||dispatcher->GetFunction(dwg2::addrs::kAddrVisMatrixInput)!=&DWG2_SUB_VIS_MATRIX_INPUT)
      throw std::runtime_error("DWG2 FOV visibility diagnostics do not match this build");
    if(dispatcher->GetFunction(dwg2::addrs::kAddrCtrlNineWay)!=&DWG2_SUB_CTRL_NINE_WAY)throw std::runtime_error("DWG2 Controls nine-way navigation repair is not active");
    if(dispatcher->GetFunction(dwg2::addrs::kAddrSaveLoadCtrl)!=&DWG2_SUB_SAVE_LOAD_CTRL||dispatcher->GetFunction(dwg2::addrs::kAddrResultsSavePrompt)!=&DWG2_SUB_RESULTS_SAVE_PROMPT)
      throw std::runtime_error("DWG2 save and load hooks do not match this game build");
    if (dispatcher->GetFunction(dwg2::addrs::kAddrBootInit) != &DWG2_SUB_BOOT_INIT ||
        !dispatcher->SetFunction(dwg2::addrs::kAddrBootInit, &Dwg2BootInit) ||
        dispatcher->GetFunction(dwg2::addrs::kAddrBootUpdate) != &DWG2_SUB_BOOT_UPDATE ||
        !dispatcher->SetFunction(dwg2::addrs::kAddrBootUpdate, &Dwg2BootUpdate))
      throw std::runtime_error("DWG2 startup hook does not match this game build");
#if !defined(DWG2_REGION_JP)
    if (dispatcher->GetFunction(dwg2::addrs::kAddrBootLang) != &DWG2_SUB_BOOT_LANG)
      throw std::runtime_error("DWG2 language boot hook does not match this game build");
#endif
    dwg2::hooks::RegisterTimingFpsHooks(dispatcher);
    if (dispatcher->GetFunction(dwg2::addrs::kAddrAffPosA) != &DWG2_SUB_AFF_POS_A ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffPosB) != &DWG2_SUB_AFF_POS_B ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffNeg) != &DWG2_SUB_AFF_NEG ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffEom) != &DWG2_SUB_AFF_EOM ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffDrift) != &DWG2_SUB_AFF_DRIFT ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffBatch) != &DWG2_SUB_AFF_BATCH ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffScriptOne) != &DWG2_SUB_AFF_SCRIPT_ONE ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffScriptAll) != &DWG2_SUB_AFF_SCRIPT_ALL ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffScriptPlayable) != &DWG2_SUB_AFF_SCRIPT_PLAYABLE ||
        dispatcher->GetFunction(dwg2::addrs::kAddrAffActive) != &DWG2_SUB_AFF_ACTIVE) {
      throw std::runtime_error("DWG2 affinity trace hooks do not match this game build");
    }
  }
};
REX_DEFINE_APP(dwg2, Dwg2App::Create)
