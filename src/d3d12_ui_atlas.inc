// Included inside rex::graphics::d3d12. Guest memory is never patched.
}  // namespace rex::graphics::d3d12
#include <chrono>
#include <filesystem>
#include <rex/ui/image_decode.h>
#include "prompt_packs.h"
namespace rex::graphics::d3d12 {
namespace {
int Dwg2PromptStyle() {
  using Query=int(*)();
  static auto query=reinterpret_cast<Query>(GetProcAddress(GetModuleHandleW(L"rexruntime.dll"),"Dwg2PromptStyle"));
  return query?query():1;
}
int Dwg2ControllerStyle() {
  using Query=int(*)();
  static auto query=reinterpret_cast<Query>(GetProcAddress(GetModuleHandleW(L"rexruntime.dll"),"Dwg2ControllerStyle"));
  return query?query():1;
}
bool Dwg2HudCorrection() {
  using Query=int(*)();
  static auto query=reinterpret_cast<Query>(GetProcAddress(GetModuleHandleW(L"rexruntime.dll"),"Dwg2HudCorrection"));
  return query&&query()!=0;
}
uint32_t Dwg2InputGeneration() {
 using Query=unsigned(*)();static auto query=(Query)GetProcAddress(GetModuleHandleW(L"rexruntime.dll"),"Dwg2InputGeneration");return query?query():0;
}
dwg2::keyboard::Bindings Dwg2KeyboardBindings(uint32_t& generation,dwg2::keyboard::Bindings& alternate) {
 using Query=int(*)(unsigned*,int,unsigned*);static auto query=(Query)GetProcAddress(GetModuleHandleW(L"rexruntime.dll"),"Dwg2KeyboardSnapshot");dwg2::keyboard::Bindings result{};std::array<unsigned,50> snapshot{};if(query&&query(snapshot.data(),int(snapshot.size()),&generation)){std::copy_n(snapshot.begin(),25,result.begin());std::copy_n(snapshot.begin()+25,25,alternate.begin());}return result;
}
dwg2::prompt_packs::GamepadBindings Dwg2GamepadBindings(int profile_type,uint32_t& generation) {
 using Query=int(*)(int,int*,int*,int*,int,unsigned*);static auto query=(Query)GetProcAddress(GetModuleHandleW(L"rexruntime.dll"),"Dwg2GamepadSnapshot");dwg2::prompt_packs::GamepadBindings result{};if(query)query(profile_type,result.kind.data(),result.code.data(),result.sign.data(),25,&generation);return result;
}
const std::filesystem::path& Dwg2PromptRoot() {
 static const std::filesystem::path cached=[]{wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);return std::filesystem::path(exe).parent_path().parent_path();}();return cached;
}
}
void D3D12TextureCache::Dwg2RecognizeAtlas(D3D12Texture& texture) {
  texture.dwg2_atlas_kind=0;texture.dwg2_prompt_style=1;texture.dwg2_original.clear();
  const auto key=texture.key();
  const uint32_t width=key.GetWidth(),height=key.GetHeight();
  using Clock=std::chrono::steady_clock;
  auto record_hot=[&](Clock::time_point total_start,uint64_t lock_us,bool hit) {
    struct HotWindow {
      Clock::time_point start=Clock::now();
      unsigned calls=0,hits=0;
      uint64_t lock_us=0,total_us=0;
    };
    static thread_local HotWindow win;
    const auto now=Clock::now();
    ++win.calls;
    if(hit)++win.hits;
    win.lock_us+=lock_us;
    win.total_us+=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(now-total_start).count());
    if(now-win.start>=std::chrono::seconds(5)) {
      if(win.calls>=30) {
        REXGPU_WARN("DWG2 atlas recognition hot: calls={} hits={} last={}x{} fmt={} tiled={} lock_ms={:.2f} total_ms={:.2f}",
                    win.calls,win.hits,width,height,uint32_t(key.format),key.tiled?1:0,
                    double(win.lock_us)/1000.0,double(win.total_us)/1000.0);
      }
      win={now,0,0,0,0};
    }
  };
  // The options controller image is BC3, not one of the raw HUD atlases.
  // Hash canonical GPU blocks, handling linear and tiled guest images and all
  // Xenos byte orders. Retain the original blocks for exact Xbox restoration.
  if(width==512&&height==256&&!key.scaled_resolve&&
     key.format==xenos::TextureFormat::k_DXT4_5&&
     key.dimension==xenos::DataDimension::k2DOrStacked&&key.GetDepthOrArraySize()==1&&!key.mip_max_level) {
    const auto& layout=texture.guest_layout().base;const uint32_t address=key.base_page<<12;
    const uint32_t guest_size=texture.GetGuestBaseSize();
    if(!address||!guest_size||uint64_t(address)+guest_size>0x20000000ULL)return;
    if(shared_memory().IsPageGpuWritten(address))return;
    const auto total_start=Clock::now();
    static thread_local std::vector<uint8_t> raw,blocks;
    raw.resize(guest_size);
    blocks.resize(131072);
    uint64_t lock_us=0;
    {
      const auto lock_start=Clock::now();
      rex::thread::global_critical_region region;auto lock=region.Acquire();
      const uint8_t* data=command_processor_.Dwg2Memory().TranslatePhysical(address);
      std::memcpy(raw.data(),data,guest_size);
      lock_us=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-lock_start).count());
    }
    const bool tiled=key.tiled;
    const auto endian=key.endianness;
    const uint32_t row_pitch=layout.row_pitch_bytes;
    const uint32_t pitch_blocks=row_pitch/16;
    for(uint32_t y=0;y<64;++y)for(uint32_t x=0;x<128;++x) {
      uint32_t at=tiled?uint32_t(texture_util::GetTiledOffset2D(x,y,pitch_blocks,4)):y*row_pitch+x*16;
      if(uint64_t(at)+16>guest_size)return;
      for(uint32_t word=0;word<4;++word) {
        uint32_t value;std::memcpy(&value,raw.data()+at+word*4,4);value=xenos::GpuSwap(value,endian);
        std::memcpy(blocks.data()+(y*128+x)*16+word*4,&value,4);
      }
    }
    const auto hash=dwg2::atlas::Hash(blocks);
    const bool hit=(hash.a==0x44a946c9ce7324edULL&&hash.b==0xd764f0715b061c72ULL) ||
                   (hash.a==0xc566bb65c1c5f3f2ULL&&hash.b==0x8bf355447c8ce185ULL);
    if(hit) {
      texture.dwg2_atlas_kind=5;texture.dwg2_original=blocks;
      REXGPU_INFO("DWG2 identified options controller diagram");
    }
    record_hot(total_start,lock_us,hit);
    return;
  }
  bool possible=false;
  for(const auto& id:dwg2::atlas::fingerprints)possible|=id.width==int(width)&&id.height==int(height);
  if(!possible||key.scaled_resolve||key.format!=xenos::TextureFormat::k_8_8_8_8||
     key.dimension!=xenos::DataDimension::k2DOrStacked||key.GetDepthOrArraySize()!=1||key.mip_max_level)return;
  const auto& layout=texture.guest_layout().base;
  const uint32_t address=key.base_page<<12;
  const uint32_t guest_size=texture.GetGuestBaseSize();
  if(!address||!guest_size||!width||!height||uint64_t(address)+guest_size>0x20000000ULL)return;
  if(shared_memory().IsPageGpuWritten(address))return;
  const auto total_start=Clock::now();
  static thread_local std::vector<uint8_t> raw,pixels;
  raw.resize(guest_size);
  pixels.resize(size_t(width)*height*4);
  uint64_t lock_us=0;
  {
    const auto lock_start=Clock::now();
    rex::thread::global_critical_region region;auto lock=region.Acquire();
    const uint8_t* data=command_processor_.Dwg2Memory().TranslatePhysical(address);
    std::memcpy(raw.data(),data,guest_size);
    lock_us=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-lock_start).count());
  }
  const bool tiled=key.tiled;
  const auto endian=key.endianness;
  const uint32_t pitch_bytes=layout.row_pitch_bytes;
  const uint32_t pitch_dwords=pitch_bytes/4;
  if(!tiled) {
    if(uint64_t(height-1)*pitch_bytes+uint64_t(width)*4>guest_size)return;
    for(uint32_t y=0;y<height;++y) {
      const uint8_t* row_src=raw.data()+size_t(y)*pitch_bytes;
      uint8_t* row_dst=pixels.data()+size_t(y)*width*4;
      for(uint32_t x=0;x<width;++x) {
        uint32_t value;std::memcpy(&value,row_src+size_t(x)*4,4);
        value=xenos::GpuSwap(value,endian);
        std::memcpy(row_dst+size_t(x)*4,&value,4);
      }
    }
  } else {
    for(uint32_t y=0;y<height;++y) {
      uint8_t* row_dst=pixels.data()+size_t(y)*width*4;
      for(uint32_t x=0;x<width;++x) {
        const uint32_t at=uint32_t(texture_util::GetTiledOffset2D(x,y,pitch_dwords,2));
        if(uint64_t(at)+4>guest_size)return;
        uint32_t value;std::memcpy(&value,raw.data()+at,4);
        value=xenos::GpuSwap(value,endian);
        std::memcpy(row_dst+size_t(x)*4,&value,4);
      }
    }
  }
  texture.dwg2_atlas_kind=dwg2::atlas::Identify(pixels,width,height);
  if(texture.dwg2_atlas_kind>=2)texture.dwg2_original=pixels;
  if(texture.dwg2_atlas_kind)REXGPU_INFO("DWG2 identified HUD/prompt atlas: {}x{}, kind {}",width,height,texture.dwg2_atlas_kind);
  record_hot(total_start,lock_us,texture.dwg2_atlas_kind!=0);
}
void D3D12TextureCache::Dwg2ApplyAtlas(D3D12Texture& texture) {
  if(texture.dwg2_original.empty())return;
  const bool controller=texture.dwg2_atlas_kind==5;
  const int style=controller?Dwg2ControllerStyle():Dwg2PromptStyle();
  uint32_t generation=Dwg2InputGeneration();
  if(style==texture.dwg2_prompt_style&&generation==texture.dwg2_input_generation)return;
  const auto key=texture.key();const uint32_t width=key.GetWidth(),height=key.GetHeight();
  auto pixels=texture.dwg2_original;
  dwg2::keyboard::Bindings kb_bindings{},kb_alt{};
  dwg2::prompt_packs::GamepadBindings gp_bindings{};
  if(style==3) {
    kb_bindings=Dwg2KeyboardBindings(generation,kb_alt);
  } else if(!controller) {
    const int profile_type=(style==2||style==6||style==7)?1:2;
    gp_bindings=Dwg2GamepadBindings(profile_type,generation);
  }
  if(controller) {
    if(!dwg2::prompt_packs::ApplyControllerDiagram(
           style,&rex::ui::DecodeImageRGBA,Dwg2PromptRoot(),kb_bindings,kb_alt,pixels))return;
  } else if(texture.dwg2_atlas_kind==6) {
    if(!dwg2::atlas::ApplyJpMenuIcons(pixels,width,height,[&](std::vector<uint8_t>& staged) {
         return dwg2::prompt_packs::ApplyPromptAtlas(
             staged,width,height,3,style,&rex::ui::DecodeImageRGBA,
             Dwg2PromptRoot(),kb_bindings,kb_alt,gp_bindings);
       }))return;
  } else {
    if(!dwg2::prompt_packs::ApplyPromptAtlas(
           pixels,width,height,texture.dwg2_atlas_kind,style,&rex::ui::DecodeImageRGBA,
           Dwg2PromptRoot(),kb_bindings,kb_alt,gp_bindings))return;
  }
  if(pixels.size()!=texture.dwg2_original.size())return;
  // These qualified atlases have power-of-two widths >= 512, so each row is
  // already aligned to D3D12's 256-byte texture-copy pitch requirement.
  ID3D12Resource* buffer=nullptr;size_t offset=0;
  auto* upload=command_processor_.GetConstantBufferPool().Request(
      command_processor_.GetCurrentFrame(),pixels.size(),D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT,
      &buffer,&offset,nullptr);
  if(!upload)return;
  std::memcpy(upload,pixels.data(),pixels.size());
  command_processor_.PushTransitionBarrier(texture.resource(),texture.SetResourceState(D3D12_RESOURCE_STATE_COPY_DEST),D3D12_RESOURCE_STATE_COPY_DEST);
  command_processor_.SubmitBarriers();
  D3D12_TEXTURE_COPY_LOCATION source{},dest{};
  source.pResource=buffer;source.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  source.PlacedFootprint.Offset=offset;
  source.PlacedFootprint.Footprint={controller?DXGI_FORMAT_BC3_UNORM:DXGI_FORMAT_R8G8B8A8_UNORM,width,height,1,width*4};
  dest.pResource=texture.resource();dest.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  command_processor_.GetDeferredCommandList().D3DCopyTextureRegion(&dest,0,0,0,&source,nullptr);
  texture.MarkAsUsed();texture.dwg2_prompt_style=style;
  texture.dwg2_input_generation=generation;
}
