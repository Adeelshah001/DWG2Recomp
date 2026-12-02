#pragma once
#include "fov_visibility.h"
#include "region_addrs.h"
namespace dwg2::camera {
enum class FovCallKind { None, TrigHalfAngle, TanHalfAngle, FullAngle };
constexpr FovCallKind ClassifyFovCaller(uint32_t caller) {
 switch(caller) {
#if defined(DWG2_REGION_JP)
  case dwg2::addrs::kFovTrigCaller0: case dwg2::addrs::kFovTrigCaller1:
  case dwg2::addrs::kFovTrigCaller2: case dwg2::addrs::kFovTrigCaller3:
   return FovCallKind::TrigHalfAngle;
  case dwg2::addrs::kFovTanCaller0:
   return FovCallKind::TanHalfAngle;
  case dwg2::addrs::kFovFullCaller0: case dwg2::addrs::kFovFullCaller1:
  case dwg2::addrs::kFovFullCaller2: case dwg2::addrs::kFovFullCaller3:
  case dwg2::addrs::kFovFullCaller4:
   return FovCallKind::FullAngle;
#else
  case dwg2::addrs::kFovTrigCaller0: case dwg2::addrs::kFovTrigCaller1:
  case dwg2::addrs::kFovTrigCaller2: case dwg2::addrs::kFovTrigCaller3:
  case dwg2::addrs::kFovTrigCaller4: case dwg2::addrs::kFovTrigCaller5:
  case dwg2::addrs::kFovTrigCaller6: case dwg2::addrs::kFovTrigCaller7:
  case dwg2::addrs::kFovTrigCaller8: case dwg2::addrs::kFovTrigCaller9:
   return FovCallKind::TrigHalfAngle;
  case dwg2::addrs::kFovTanCaller0: case dwg2::addrs::kFovTanCaller1:
  case dwg2::addrs::kFovTanCaller2:
   return FovCallKind::TanHalfAngle;
  case dwg2::addrs::kFovFullCaller0:
   return FovCallKind::FullAngle;
#endif
  default: return FovCallKind::None;
 }
}
inline bool ScaleFovInput(const ProjectionSample& s,int boost,uint32_t caller,FovCallKind expected,float input,float& output) {
 if(expected==FovCallKind::None||ClassifyFovCaller(caller)!=expected||!boost||!MatchesProjection(s,boost))return false;
 const float scale=expected==FovCallKind::FullAngle?1.0f:0.5f;
 if(!std::isfinite(input)||std::abs(input-s.original_angle*scale)>0.000001f)return false;
 output=float(AdjustedAngle(s.original_angle,boost)*double(scale));
 return output!=input;
}
inline bool EffectsHalfAngle(const ProjectionSample& s,int boost,uint32_t caller,float input,float& output) {
 return ScaleFovInput(s,boost,caller,FovCallKind::TrigHalfAngle,input,output);
}
}
