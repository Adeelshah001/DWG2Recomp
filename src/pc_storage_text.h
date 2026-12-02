#pragma once
#include <string>
namespace dwg2::storage {
inline std::string DisplayText(std::string text){
#if defined(DWG2_REGION_JP)
 constexpr const char* kSystemStorage="\x83\x56\x83\x58\x83\x65\x83\x80\x83\x58\x83\x67\x83\x8C\x81\x5B\x83\x57";
 constexpr const char* kCombinedDevices="Xbox360\x83\x81\x83\x82\x83\x8A\x81\x5B\x83\x86\x83\x6A\x83\x62\x83\x67\x81\x45\nXbox360\x83\x6E\x81\x5B\x83\x68\x83\x66\x83\x42\x83\x58\x83\x4E";
 constexpr const char* kHardDrive="Xbox360\x83\x6E\x81\x5B\x83\x68\x83\x66\x83\x42\x83\x58\x83\x4E";
 constexpr const char* kMemoryUnit="Xbox360\x83\x81\x83\x82\x83\x8A\x81\x5B\x83\x86\x83\x6A\x83\x62\x83\x67";
 if(text=="DEVICE\n\x82\xF0\x83\x60\x83\x46\x83\x62\x83\x4E\x92\x86\x82\xC5\x82\xB7")return std::string(kSystemStorage)+"\n\x82\xF0\x83\x60\x83\x46\x83\x62\x83\x4E\x92\x86\x82\xC5\x82\xB7";
 for(const char* token:{kCombinedDevices,kHardDrive,kMemoryUnit}){size_t len=std::char_traits<char>::length(token),at=0;while((at=text.find(token,at))!=std::string::npos){text.replace(at,len,kSystemStorage);at+=18;}}
 return text;
#else
 if(text=="Xbox 360 Hard Drive"||text=="Xbox 360 Memory Unit")return "System Storage";if(text=="Checking the DEVICE...")return "Checking system storage...";for(const char* token:{"Xbox 360 Hard Drive","Xbox 360 Memory Unit"}){size_t at=0;while((at=text.find(token,at))!=std::string::npos){text.replace(at,std::char_traits<char>::length(token),"system storage");at+=14;}}const std::string prefix="Checking the system storage";if(text.starts_with(prefix))text.replace(0,prefix.size(),"Checking system storage");return text;
#endif
}
}
