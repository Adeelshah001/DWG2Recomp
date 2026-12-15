#pragma once
#include "input_config.h"
#include "fullscreen_edge.h"
#include "update_input_gate.h"
#include "player_control_settings.h"
#include "prompt_control.h"
#include "recomp_menu_state.h"
#include <windows.h>
#include <SDL3/SDL.h>
#include <filesystem>
#include <fstream>
#include <map>
extern "C" int Dwg2NotifyInputActivity(int style,int controller);
extern "C" int Dwg2SeedConnectedController(int style);

namespace dwg2::input {
inline const std::filesystem::path& Root() {
 static const std::filesystem::path cached=[]{
  wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);
  return std::filesystem::path(exe).parent_path().parent_path();
 }();
 return cached;
}
inline int Family(SDL_Gamepad* pad) {
 auto type=SDL_GetRealGamepadType(pad);
 if(static_cast<int>(type)<=1)type=SDL_GetGamepadType(pad);
 return (type==SDL_GAMEPAD_TYPE_PS3 || type==SDL_GAMEPAD_TYPE_PS4 || type==SDL_GAMEPAD_TYPE_PS5)?1:2;
}
inline int PromptStyle(SDL_Gamepad* pad) {
 return dwg2::prompts::ClassifyGamepadStyle(
     int(SDL_GetRealGamepadType(pad)),
     int(SDL_GetGamepadType(pad)),
     SDL_GetGamepadVendor(pad),
     SDL_GetGamepadProduct(pad),
     SDL_GamepadHasButton(pad,SDL_GAMEPAD_BUTTON_MISC1),
     SDL_GetGamepadName(pad));
}
inline Raw ReadPad(SDL_Gamepad* pad) {
 Raw raw;
 for(int b=0;b<SDL_GAMEPAD_BUTTON_COUNT && b<26;++b)raw.buttons[b]=SDL_GetGamepadButton(pad,static_cast<SDL_GamepadButton>(b));
 for(int a=0;a<6;++a) {
  const int value=SDL_GetGamepadAxis(pad,static_cast<SDL_GamepadAxis>(a));
  raw.axes[a]=value/(value<0?32768.f:32767.f);
 }
 return raw;
}
inline std::mutex edges_mutex;
inline std::map<unsigned long long,bool> fullscreen_edges;
struct GateState { unsigned generation=0; bool wait=false; };
inline std::map<unsigned long long,GateState> release_gates;
inline std::map<unsigned long long,Raw> prompt_activity;
inline void ObservePromptDevice(unsigned long long id,int style,const Raw& raw) {
 std::lock_guard lock(edges_mutex);auto& previous=prompt_activity[id];bool changed=false;
 for(size_t i=0;i<raw.buttons.size();++i)changed|=raw.buttons[i]&&!previous.buttons[i];
 for(size_t i=0;i<raw.keys.size();++i)changed|=raw.keys[i]&&!previous.keys[i];
 for(size_t i=0;i<raw.axes.size();++i)
  changed|=std::abs(raw.axes[i])>.35f&&std::abs(raw.axes[i]-previous.axes[i])>.12f;
 previous=raw;if(changed&&!editing.load()) {
  Dwg2NotifyInputActivity(style,id!=0x100000000ull?1:0);
 }
}
inline bool Gate(unsigned long long device,bool held) {
 std::lock_guard lock(edges_mutex);auto& gate=release_gates[device];const auto current=generation.load();
 if(gate.generation && gate.generation!=current)gate.wait=true;
 gate.generation=current;
 return dwg2::update_modal::GateUntilReleased(editing.load()||dwg2::update_modal::Active()||dwg2::recomp_menu::IsOpen(),held,gate.wait);
}
inline void Shortcut(unsigned long long device,float level,HWND game) {
 std::lock_guard lock(edges_mutex);bool& previous=fullscreen_edges[device];
 if(FullscreenEdge(level,previous) && !editing.load() && !dwg2::recomp_menu::IsOpen() && game && GetForegroundWindow()==game)
  PostMessageW(game,WM_APP+0x212,0,0);

}
template<class Gamepad> inline void Pad(SDL_Gamepad* device,Gamepad& out,HWND window,bool active) {
 Output result;
 const auto id=static_cast<unsigned long long>(SDL_GetGamepadID(device));
 if(SDL_GamepadConnected(device)) {
  const int style=PromptStyle(device);
  Dwg2SeedConnectedController(style);
  auto raw=ReadPad(device);bool held=false;for(bool button:raw.buttons)held|=button;
  for(float axis:raw.axes)held|=std::abs(axis)>.25f;
  if(active)ObservePromptDevice(id,style,raw);
  if(!Gate(id,held) && active) {
   result=Map(Get(Family(device)),raw);
  }
 }
 Write(result,out);Shortcut(id,result.fullscreen_level,window);
}
template<class Gamepad> inline void Keyboard(const bool (&keys)[256],Gamepad& out,HWND window) {
 Raw raw;std::copy(std::begin(keys),std::end(keys),raw.keys.begin());
 raw.mods=(keys[16]?1:0)|(keys[17]?2:0)|(keys[18]?4:0);
 bool held=false;for(bool key:raw.keys)held|=key;
 ObservePromptDevice(0x100000000ull,3,raw);
 const bool blocked=Gate(0x100000000ull,held);
 Output result;if(!blocked)result=Map(Get(0),raw);
 if(pause_pressed.load() && !blocked)result.buttons|=0x10;
 Write(result,out);Shortcut(0x100000000ull,(raw.keys[13]&&(raw.mods&4))?0.f:result.fullscreen_level,window);
}
inline bool Load() {
 dwg2::settings::Document doc;if(!dwg2::settings::Read(dwg2::settings::Path(),doc))return false;
 auto result=profiles;bool inv_y=false,inv_x=true;
 if(!LoadPlayerControls(doc,result,&inv_y,&inv_x))return false;
 std::lock_guard lock(mutex);profiles=result;
 invert_camera_y.store(inv_y,std::memory_order_relaxed);
 invert_camera_x.store(inv_x,std::memory_order_relaxed);
 generation.fetch_add(1);return true;
}
inline bool Save(const std::array<Profile,3>& data,
                 bool inv_y=invert_camera_y.load(std::memory_order_relaxed),
                 bool inv_x=invert_camera_x.load(std::memory_order_relaxed)) {
 return SavePlayerControls(data,inv_y,inv_x);
}

}
