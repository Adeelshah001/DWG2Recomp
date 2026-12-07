#include <rex/graphics/graphics_system.h>
// Original scene (USA/EU scene3, JP scene2) is the title frontend. Press Start
// readiness and model busy flags guard the original Start/save transitions.
#include "title_quit_state.h"
static std::atomic<HWND> dwg2_title_window{nullptr};
static thread_local dwg2::title::QuitState dwg2_title_quit;
static thread_local bool dwg2_attract_pending;
static rex::graphics::GraphicsSystem* dwg2_title_graphics;
extern "C" void DWG2_IMP_TITLE_UPDATE(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_TITLE_EXIT(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_TITLE_CLEANUP(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_TITLE_DEV_CHECK(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_TITLE_DEV_FLUSH(PPCContext&,uint8_t*);
static bool Dwg2TitleReady(uint32_t owner,uint8_t* base) {
#if defined(DWG2_REGION_JP)
 constexpr uint32_t kOwnerBytes=2228,kExpectedScene=2,kPageOff=2064,kBusyOff0=1068,kBusyOff1=1072;
#else
 constexpr uint32_t kOwnerBytes=4356,kExpectedScene=3,kPageOff=4192,kBusyOff0=1836,kBusyOff1=1840;
#endif
 if(owner<4096||uint64_t(owner)+kOwnerBytes>0x100000000ULL)return false;
 const uint32_t model=owner+8;
 return REX_LOAD_U32(owner)==dwg2::addrs::kTitleOwnerVtable&&REX_LOAD_U32(dwg2::addrs::kSceneId)==kExpectedScene&&
  !(REX_LOAD_U32(dwg2::addrs::kTitleInputMask)&0x80000000u)&&REX_LOAD_U32(model+kPageOff)==0&&
  REX_LOAD_U32(model)==0&&int32_t(REX_LOAD_U32(model+4))<=0&&
  REX_LOAD_U32(model+kBusyOff0)==0&&REX_LOAD_U32(model+kBusyOff1)==0;
}
static bool Dwg2TitleFocused() {
 const HWND hwnd=dwg2_title_window.load();return hwnd&&GetForegroundWindow()==hwnd;
}
static bool Dwg2TitleRequestClose() {
 const HWND hwnd=dwg2_title_window.load();DWORD pid=0;
 if(!hwnd||!IsWindow(hwnd)||GetForegroundWindow()!=hwnd||!GetWindowThreadProcessId(hwnd,&pid)||pid!=GetCurrentProcessId())return false;
 return PostMessageW(hwnd,WM_CLOSE,0,0)!=0;
}
extern "C" void DWG2_SUB_TITLE_UPDATE(PPCContext& ctx,uint8_t* base) {
 Dwg2ResetAffinityTracker();
 const uint32_t owner=ctx.r3.u32;
 const auto action=dwg2_title_quit.Update(owner,Dwg2TitleReady(owner,base),Dwg2TitleFocused(),
  REX_LOAD_U32(dwg2::addrs::kTitlePad0),REX_LOAD_U32(dwg2::addrs::kTitlePad1),REX_LOAD_U32(dwg2::addrs::kTitlePad2),REX_LOAD_U32(dwg2::addrs::kTitlePad3));
 if(action==dwg2::title::Action::Forward){DWG2_IMP_TITLE_UPDATE(ctx,base);return;}
 if(action==dwg2::title::Action::Open)REXLOG_INFO("DWG2 title quit: confirmation opened (controller {})",dwg2_title_quit.controller);
 if(action==dwg2::title::Action::Decline)REXLOG_INFO("DWG2 title quit: declined; Press Start retained");
 if(action==dwg2::title::Action::Accept){
  if(Dwg2TitleRequestClose())REXLOG_INFO("DWG2 title quit: accepted; normal window close requested");
  else {dwg2_title_quit.CloseFailed();REXLOG_WARN("DWG2 title quit: window close not queued; confirmation retained");}
 }
 // Original title update returns1 while this frontend remains active.
 ctx.r3.u64=1;
}
// Original save-confirmation widget and atlas; scratch guest stack only.
extern "C" void DWG2_IMP_TITLE_DRAW(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_WIDGET_INIT(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_WIDGET_DRAW(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_HEADING_DRAW(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_RECT_DRAW(PPCContext&,uint8_t*);
extern "C" void DWG2_IMP_RECT_COLOR(PPCContext&,uint8_t*);
static void Dwg2WidgetRect(PPCContext& ctx,uint8_t* base,int x,int y,int width,int height,uint32_t rgba) {
 if(ctx.r1.u32<2048)return;
 const auto saved=ctx;std::fenv_t environment;std::fegetenv(&environment);
 ctx.r1.u32-=512;const auto rect=ctx.r1.u32+128,col=rect+16;
 REX_STORE_U32(rect,uint32_t(x));REX_STORE_U32(rect+4,uint32_t(y));REX_STORE_U32(rect+8,uint32_t(width));REX_STORE_U32(rect+12,uint32_t(height));REX_STORE_U32(col,rgba);
 ctx.r3.u32=1;DWG2_IMP_RECT_COLOR(ctx,base);ctx.r1.u32=saved.r1.u32-512;
#if defined(DWG2_REGION_JP)
 ctx.f1.f64=0.0;
#endif
 ctx.r3.u32=rect;ctx.r4.u32=col;DWG2_IMP_RECT_DRAW(ctx,base);
 ctx=saved;std::fesetenv(&environment);
}
static void Dwg2TitleQuitDraw(PPCContext& ctx,uint8_t* base) {
 const auto saved=ctx;std::fenv_t environment;std::fegetenv(&environment);
 constexpr uint32_t style=dwg2::addrs::kTitleFontStyleBase+0x1A800u;
 uint8_t fontStyle[96];std::memcpy(fontStyle,base+style,sizeof(fontStyle));
 struct Restore{PPCContext& ctx;const PPCContext& saved;std::fenv_t& fp;uint8_t* base;uint8_t* style;~Restore(){uint8_t queued[4]={base[dwg2::addrs::kTitleFontQueued0],base[dwg2::addrs::kTitleFontQueued1],base[dwg2::addrs::kTitleFontQueued2],base[dwg2::addrs::kTitleFontQueued3]};std::memcpy(base+dwg2::addrs::kTitleFontStyle,style,96);base[dwg2::addrs::kTitleFontQueued0]=queued[0];base[dwg2::addrs::kTitleFontQueued1]=queued[1];base[dwg2::addrs::kTitleFontQueued2]=queued[2];base[dwg2::addrs::kTitleFontQueued3]=queued[3];ctx=saved;std::fesetenv(&fp);}}restore{ctx,saved,environment,base,fontStyle};
 const uint32_t device=REX_LOAD_U32(dwg2::addrs::kTitleGraphicsDevice);if(!device||ctx.r1.u32<8192)return;
 ctx.r3.u32=device;DWG2_IMP_TITLE_DEV_CHECK(ctx,base);if(ctx.r3.s8==0)return;
 ctx=saved;ctx.r1.u32-=4096;
 const uint32_t widget=ctx.r1.u32+256,heading=ctx.r1.u32+1024;
#if defined(DWG2_REGION_JP)
 constexpr uint32_t kWidgetBytes=328,kWidgetSelOff=324;
 constexpr const char* kQuitPrompt="\x83\x51\x81\x5B\x83\x80\x82\xF0\x8F\x49\x97\xB9\x82\xB5\x82\xDC\x82\xB7\x82\xA9\x81\x48";
 constexpr const char* kQuitHeading="\x83\x51\x81\x5B\x83\x80\x8F\x49\x97\xB9";
#else
 constexpr uint32_t kWidgetBytes=584,kWidgetSelOff=580;
 constexpr const char* kQuitPrompt="Quit Game?";
 constexpr const char* kQuitHeading="Quit Game";
#endif
 std::memset(base+widget,0,kWidgetBytes);
 ctx.r3.u32=widget;ctx.r4.u32=0;DWG2_IMP_WIDGET_INIT(ctx,base);
 REX_STORE_U32(widget+4,2);REX_STORE_U32(widget+36,255);REX_STORE_U32(widget+48,2);
 auto half=[&](unsigned offset,uint16_t value){base[widget+offset]=uint8_t(value>>8);base[widget+offset+1]=uint8_t(value);};
 half(8,445);half(16,445);half(10,313);half(18,313);half(12,390);half(14,94);half(20,94);
 static thread_local unsigned pulse=0;base[widget+56]=uint8_t(pulse++%60);
 REX_STORE_U32(widget+kWidgetSelOff,dwg2_title_quit.selectedYes?0:1);
 std::memcpy(base+widget+60,kQuitPrompt,std::strlen(kQuitPrompt)+1);
 std::memcpy(base+heading,kQuitHeading,std::strlen(kQuitHeading)+1);
 ctx=saved;ctx.r1.u32-=4096;
 Dwg2WidgetRect(ctx,base,0,0,1280,720,0x000000C0u);
 ctx.r3.u32=heading;DWG2_IMP_HEADING_DRAW(ctx,base);
 ctx.r3.u32=widget;DWG2_IMP_WIDGET_DRAW(ctx,base);
 ctx.r3.u32=device;DWG2_IMP_TITLE_DEV_FLUSH(ctx,base);
 static thread_local bool recorded=false;if(!recorded){recorded=true;REXLOG_INFO("DWG2 title quit: original native Yes/No dialog submitted in title draw pass");}
}
extern "C" void DWG2_SUB_TITLE_DRAW(PPCContext& ctx,uint8_t* base) {
 const uint32_t owner=ctx.r3.u32;DWG2_IMP_TITLE_DRAW(ctx,base);
 if(dwg2_title_quit.visible&&dwg2_title_quit.owner==owner&&Dwg2TitleReady(owner,base))Dwg2TitleQuitDraw(ctx,base);
}
extern "C" void DWG2_SUB_TITLE_EXIT(PPCContext& ctx,uint8_t* base) {DWG2_IMP_TITLE_EXIT(ctx,base);}
extern "C" void DWG2_SUB_TITLE_CLEANUP(PPCContext& ctx,uint8_t* base) {
 if(dwg2_title_quit.owner==ctx.r3.u32)dwg2_title_quit={};
 DWG2_IMP_TITLE_CLEANUP(ctx,base);
}
// The title's attract sequence alternates movie and demo entries.
extern "C" void DWG2_IMP_TITLE_ATTRACT(PPCContext&,uint8_t*);
extern "C" void DWG2_SUB_TITLE_ATTRACT(PPCContext& ctx,uint8_t* base) {
  if (ctx.lr == dwg2::addrs::kTitleAttractCaller) {
    dwg2_attract_pending=true;
#if defined(DWG2_REGION_JP)
    REXLOG_INFO("DWG2 attract: starting {} entry",(REX_LOAD_U32(dwg2::addrs::kGameModeState)==2)?"movie":"demo");
#else
    REXLOG_INFO("DWG2 attract: starting {} entry {}",(ctx.r4.u32 & 1)?"movie":"demo",ctx.r4.u32);
#endif
  }
  DWG2_IMP_TITLE_ATTRACT(ctx,base);
}

// Rebuild GPU backing state before the original title setup starts its fade.
extern "C" void DWG2_IMP_TITLE_SETUP(PPCContext&,uint8_t*);
extern "C" void DWG2_SUB_TITLE_SETUP(PPCContext& ctx,uint8_t* base) {
  if (std::exchange(dwg2_attract_pending,false) && dwg2_title_graphics) {
    dwg2_title_graphics->InvalidateGpuMemory();
    dwg2_title_graphics->ClearCaches();
    REXLOG_INFO("DWG2 title trace: GPU page invalidation and cache refresh queued at title setup");
  }
  DWG2_IMP_TITLE_SETUP(ctx,base);
}
