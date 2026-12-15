// Included inside rex::graphics::d3d12. Guest memory is never patched.
}  // namespace rex::graphics::d3d12
#include <chrono>
#include <filesystem>
#include <rex/ui/image_decode.h>
#include "prompt_packs.h"
namespace rex::graphics::d3d12 {
namespace {
int Dwg2GraphicsValue(int key) {
  using Query = int (*)(int);
  static auto query = reinterpret_cast<Query>(
      GetProcAddress(GetModuleHandleW(L"rexruntime.dll"), "Dwg2GraphicsValue"));
  return query ? query(key) : -1;
}
bool Dwg2HdTexturesEnabled() {
  return Dwg2GraphicsValue(18) == 1;
}
uint32_t Dwg2HdPackReloadGen() {
  const int value = Dwg2GraphicsValue(19);
  return value > 0 ? static_cast<uint32_t>(value) : 0u;
}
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
constexpr uint64_t kDwg2HdVramBudgetBytes = 512ULL * 1024 * 1024;
constexpr size_t kDwg2HdMaxDrainCount = 4;
constexpr size_t kDwg2HdMaxDrainBytes = 32ULL * 1024 * 1024;
}  // namespace

void D3D12TextureCache::Dwg2RecognizeAtlas(D3D12Texture& texture) {
  const uint32_t prev_hd_entry = texture.dwg2_hd_entry_;
  struct HdBindingGuard {
    D3D12Texture& tex;
    uint32_t prev;
    bool& enabled;
    uint32_t& gen;
    ~HdBindingGuard() {
      if (enabled && tex.dwg2_hd_entry_ != prev) ++gen;
    }
  } hd_binding_guard{texture, prev_hd_entry, dwg2_hd_enabled_, dwg2_hd_binding_generation_};

  texture.dwg2_atlas_kind = 0;
  texture.dwg2_ui_flags_ = 0;
  texture.dwg2_prompt_style = 1;
  texture.dwg2_original.clear();
  texture.dwg2_hd_entry_ = UINT32_MAX;

  const auto key = texture.key();
  const uint32_t width = key.GetWidth(), height = key.GetHeight();
  const bool fmt_rgba8 = key.format == xenos::TextureFormat::k_8_8_8_8;
  const bool fmt_dxt1 = key.format == xenos::TextureFormat::k_DXT1;
  const bool fmt_dxt5 = key.format == xenos::TextureFormat::k_DXT4_5;
  // A single-level UI replacement cannot represent a 3D material's mip chain.
  if ((!fmt_rgba8 && !fmt_dxt1 && !fmt_dxt5) || key.scaled_resolve || key.mip_max_level ||
      key.dimension != xenos::DataDimension::k2DOrStacked || key.GetDepthOrArraySize() != 1 ||
      !width || !height) {
    return;
  }

  bool prompt_possible = false;
  if (fmt_dxt5) {
    prompt_possible = (width == 512 && height == 256);
  } else if (fmt_rgba8) {
    for (const auto& id : dwg2::atlas::fingerprints) {
      if (id.width == int(width) && id.height == int(height)) {
        prompt_possible = true;
        break;
      }
    }
  }
  const bool pack_possible =
      dwg2_hd_pack_.HasCandidate(uint16_t(width), uint16_t(height), uint8_t(key.format));
  const bool ui2d_possible =
      dwg2::ui2d::HasCandidate(uint16_t(width), uint16_t(height), uint8_t(key.format));
  if (!prompt_possible && !pack_possible && !ui2d_possible) {
    return;
  }

  const auto& layout = texture.guest_layout().base;
  const uint32_t address = key.base_page << 12;
  const uint32_t guest_size = texture.GetGuestBaseSize();
  if (!address || !guest_size || uint64_t(address) + guest_size > 0x20000000ULL ||
      shared_memory().IsPageGpuWritten(address)) {
    return;
  }

  using Clock = std::chrono::steady_clock;
  auto record_hot = [&](Clock::time_point total_start, uint64_t lock_us, bool hit) {
    struct HotWindow {
      Clock::time_point start = Clock::now();
      unsigned calls = 0, hits = 0;
      uint64_t lock_us = 0, total_us = 0;
    };
    static thread_local HotWindow win;
    const auto now = Clock::now();
    ++win.calls;
    if (hit) ++win.hits;
    win.lock_us += lock_us;
    win.total_us +=
        uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(now - total_start).count());
    if (now - win.start >= std::chrono::seconds(5)) {
      const double lock_ms = double(win.lock_us) / 1000.0;
      const double total_ms = double(win.total_us) / 1000.0;
      if (lock_ms >= 20.0 || total_ms >= 250.0) {
        REXGPU_WARN(
            "DWG2 atlas recognition hot: calls={} hits={} last={}x{} fmt={} tiled={} lock_ms={:.2f} total_ms={:.2f}",
            win.calls, win.hits, width, height, uint32_t(key.format), key.tiled ? 1 : 0,
            lock_ms, total_ms);
      }
      win = {now, 0, 0, 0, 0};
    }
  };

  const auto total_start = Clock::now();
  static thread_local std::vector<uint8_t> raw, canonical;
  raw.resize(guest_size);
  uint64_t lock_us = 0;
  {
    const auto lock_start = Clock::now();
    rex::thread::global_critical_region region;
    auto lock = region.Acquire();
    const uint8_t* data = command_processor_.Dwg2Memory().TranslatePhysical(address);
    if (!data) {
      return;
    }
    std::memcpy(raw.data(), data, guest_size);
    lock_us = uint64_t(
        std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - lock_start).count());
  }

  const bool tiled = key.tiled;
  const auto endian = key.endianness;
  const uint32_t row_pitch = layout.row_pitch_bytes;
  if (fmt_rgba8) {
    canonical.resize(size_t(width) * height * 4);
    const uint32_t pitch_dwords = row_pitch / 4;
    if (!tiled) {
      if (uint64_t(height - 1) * row_pitch + uint64_t(width) * 4 > guest_size) return;
      for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* row_src = raw.data() + size_t(y) * row_pitch;
        uint8_t* row_dst = canonical.data() + size_t(y) * width * 4;
        for (uint32_t x = 0; x < width; ++x) {
          uint32_t value;
          std::memcpy(&value, row_src + size_t(x) * 4, 4);
          value = xenos::GpuSwap(value, endian);
          std::memcpy(row_dst + size_t(x) * 4, &value, 4);
        }
      }
    } else {
      for (uint32_t y = 0; y < height; ++y) {
        uint8_t* row_dst = canonical.data() + size_t(y) * width * 4;
        for (uint32_t x = 0; x < width; ++x) {
          const uint32_t at = uint32_t(texture_util::GetTiledOffset2D(x, y, pitch_dwords, 2));
          if (uint64_t(at) + 4 > guest_size) return;
          uint32_t value;
          std::memcpy(&value, raw.data() + at, 4);
          value = xenos::GpuSwap(value, endian);
          std::memcpy(row_dst + size_t(x) * 4, &value, 4);
        }
      }
    }
  } else {
    const uint32_t blocks_x = (width + 3) / 4;
    const uint32_t blocks_y = (height + 3) / 4;
    const uint32_t block_bytes = fmt_dxt1 ? 8u : 16u;
    const uint32_t block_log2 = fmt_dxt1 ? 3u : 4u;
    const uint32_t block_dwords = block_bytes / 4u;
    const uint32_t pitch_blocks = row_pitch / block_bytes;
    canonical.resize(size_t(blocks_x) * blocks_y * block_bytes);
    for (uint32_t y = 0; y < blocks_y; ++y) {
      for (uint32_t x = 0; x < blocks_x; ++x) {
        const uint32_t at = tiled
            ? uint32_t(texture_util::GetTiledOffset2D(x, y, pitch_blocks, block_log2))
            : y * row_pitch + x * block_bytes;
        if (uint64_t(at) + block_bytes > guest_size) return;
        for (uint32_t word = 0; word < block_dwords; ++word) {
          uint32_t value;
          std::memcpy(&value, raw.data() + at + word * 4, 4);
          value = xenos::GpuSwap(value, endian);
          std::memcpy(canonical.data() + (size_t(y) * blocks_x + x) * block_bytes + word * 4,
                      &value, 4);
        }
      }
    }
  }

  const auto hash = dwg2::atlas::Hash(canonical);
  if (ui2d_possible) {
    texture.dwg2_ui_flags_ = dwg2::ui2d::Lookup(uint16_t(width), uint16_t(height),
                                                uint8_t(key.format), hash.a, hash.b);
  }
  if (prompt_possible) {
    if (fmt_dxt5) {
      if ((hash.a == 0x44a946c9ce7324edULL && hash.b == 0xd764f0715b061c72ULL) ||
          (hash.a == 0xc566bb65c1c5f3f2ULL && hash.b == 0x8bf355447c8ce185ULL)) {
        texture.dwg2_atlas_kind = 5;
        texture.dwg2_original = canonical;
        REXGPU_INFO("DWG2 identified options controller diagram");
      }
    } else if (fmt_rgba8) {
      for (const auto& f : dwg2::atlas::fingerprints) {
        if (f.width == int(width) && f.height == int(height) && f.a == hash.a && f.b == hash.b) {
          texture.dwg2_atlas_kind = f.kind;
          if (texture.dwg2_atlas_kind >= 2) texture.dwg2_original = canonical;
          REXGPU_INFO("DWG2 identified HUD/prompt atlas: {}x{}, kind {}", width, height,
                      texture.dwg2_atlas_kind);
          break;
        }
      }
    }
  }

  if (pack_possible) {
    texture.dwg2_hd_entry_ = dwg2_hd_pack_.Find(uint16_t(width), uint16_t(height),
                                                 uint8_t(key.format), hash.a, hash.b);
    if (texture.dwg2_hd_entry_ != UINT32_MAX) {
      ++dwg2_hd_stat_matched_;
    }
  }
  record_hot(total_start, lock_us,
             texture.dwg2_atlas_kind != 0 || texture.dwg2_ui_flags_ != 0 ||
                 texture.dwg2_hd_entry_ != UINT32_MAX);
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

D3D12TextureCache::Dwg2HdCacheEntry* D3D12TextureCache::Dwg2FindHdCacheEntry(
    uint32_t entry_idx) {
  if (entry_idx == UINT32_MAX) return nullptr;
  auto it = dwg2_hd_cache_.find(entry_idx);
  return it != dwg2_hd_cache_.end() ? &it->second : nullptr;
}

const D3D12TextureCache::Dwg2HdCacheEntry* D3D12TextureCache::Dwg2FindHdCacheEntry(
    uint32_t entry_idx) const {
  if (entry_idx == UINT32_MAX) return nullptr;
  auto it = dwg2_hd_cache_.find(entry_idx);
  return it != dwg2_hd_cache_.end() ? &it->second : nullptr;
}

bool D3D12TextureCache::Dwg2ShouldUseHd(const D3D12Texture& texture) const {
  if (!dwg2_hd_enabled_ || texture.dwg2_hd_entry_ == UINT32_MAX) {
    return false;
  }
  if (texture.dwg2_atlas_kind == 5 && Dwg2ControllerStyle() != 1) {
    return false;
  }
  const Dwg2HdCacheEntry* cache = Dwg2FindHdCacheEntry(texture.dwg2_hd_entry_);
  return cache && cache->resource != nullptr;
}

void D3D12TextureCache::Dwg2RefreshHdBindings() {
  UpdateTextureBindingsImpl(UINT32_MAX);
}

uint32_t D3D12TextureCache::Dwg2AllocateTextureDescriptor() {
  if (bindless_resources_used_) {
    uint32_t descriptor_index = command_processor_.RequestPersistentViewBindlessDescriptor();
    if (descriptor_index == UINT32_MAX) {
      REXGPU_ERROR("Failed to create an HD texture descriptor - no free bindless view descriptors");
    }
    return descriptor_index;
  }
  if (!srv_descriptor_cache_free_.empty()) {
    uint32_t descriptor_index = srv_descriptor_cache_free_.back();
    srv_descriptor_cache_free_.pop_back();
    return descriptor_index;
  }
  uint32_t cache_pages_needed =
      (srv_descriptor_cache_allocated_ + kSRVDescriptorCachePageSize) / kSRVDescriptorCachePageSize;
  if (srv_descriptor_cache_.size() < cache_pages_needed) {
    ID3D12Device* device = command_processor_.GetD3D12Provider().GetDevice();
    D3D12_DESCRIPTOR_HEAP_DESC cache_heap_desc{};
    cache_heap_desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    cache_heap_desc.NumDescriptors = kSRVDescriptorCachePageSize;
    cache_heap_desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    while (srv_descriptor_cache_.size() < cache_pages_needed) {
      Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> cache_heap;
      if (FAILED(device->CreateDescriptorHeap(&cache_heap_desc, IID_PPV_ARGS(&cache_heap)))) {
        REXGPU_ERROR("D3D12TextureCache: Failed to create descriptor cache heap for HD texture");
        return UINT32_MAX;
      }
      srv_descriptor_cache_.emplace_back(cache_heap.Get());
    }
  }
  return srv_descriptor_cache_allocated_++;
}

uint32_t D3D12TextureCache::Dwg2FindOrCreateHdDescriptor(D3D12Texture& texture,
                                                          xenos::DataDimension dimension,
                                                          uint32_t host_swizzle) {
  if ((dimension != xenos::DataDimension::k1D && dimension != xenos::DataDimension::k2DOrStacked) ||
      texture.dwg2_hd_entry_ >= dwg2_hd_pack_.EntryCount()) {
    return UINT32_MAX;
  }
  Dwg2HdCacheEntry* cache = Dwg2FindHdCacheEntry(texture.dwg2_hd_entry_);
  if (!cache || !cache->resource) {
    return UINT32_MAX;
  }
  D3D12Texture::SRVDescriptorKey descriptor_key;
  descriptor_key.key = 0;
  descriptor_key.is_signed = 0;
  descriptor_key.host_swizzle = host_swizzle;
  descriptor_key.dimension = uint32_t(dimension);

  if (auto it = cache->srv_descriptors.find(descriptor_key); it != cache->srv_descriptors.end()) {
    PROFILE_TEXTURE_CACHE_HIT();
    return it->second;
  }
  PROFILE_TEXTURE_CACHE_MISS();

  const uint32_t descriptor_index = Dwg2AllocateTextureDescriptor();
  if (descriptor_index == UINT32_MAX) return UINT32_MAX;

  const auto& entry = dwg2_hd_pack_.Entry(texture.dwg2_hd_entry_);
  D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
  desc.Format = static_cast<DXGI_FORMAT>(entry.dxgi_format);
  desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
  desc.Shader4ComponentMapping =
      host_swizzle | D3D12_SHADER_COMPONENT_MAPPING_ALWAYS_SET_BIT_AVOIDING_ZEROMEM_MISTAKES;
  desc.Texture2DArray.MostDetailedMip = 0;
  desc.Texture2DArray.MipLevels = 1;
  desc.Texture2DArray.FirstArraySlice = 0;
  desc.Texture2DArray.ArraySize = 1;
  desc.Texture2DArray.PlaneSlice = 0;
  desc.Texture2DArray.ResourceMinLODClamp = 0.0f;

  ID3D12Device* device = command_processor_.GetD3D12Provider().GetDevice();
  device->CreateShaderResourceView(cache->resource.Get(), &desc,
                                   GetTextureDescriptorCPUHandle(descriptor_index));
  cache->srv_descriptors.emplace(descriptor_key, descriptor_index);
  return descriptor_index;
}

void D3D12TextureCache::Dwg2StartHdWorkers() {
  if (!dwg2_hd_workers_.empty() || dwg2_hd_pack_.Empty()) return;
  {
    std::lock_guard lock(dwg2_hd_queue_mutex_);
    dwg2_hd_workers_stop_ = false;
  }
  for (int i = 0; i < 2; ++i) {
    dwg2_hd_workers_.emplace_back([this]() {
      for (;;) {
        Dwg2HdDecodeRequest req;
        {
          std::unique_lock lock(dwg2_hd_queue_mutex_);
          dwg2_hd_queue_cv_.wait(
              lock, [&]() { return dwg2_hd_workers_stop_ || !dwg2_hd_pending_.empty(); });
          if (dwg2_hd_workers_stop_) return;
          req = dwg2_hd_pending_.front();
          dwg2_hd_pending_.pop_front();
        }
        std::vector<uint8_t> decoded;
        const bool ok = dwg2_hd_pack_.ReadDecompressed(req.entry_idx, decoded, &dwg2_zstd::ZSTD_decompress);
        {
          std::lock_guard lock(dwg2_hd_queue_mutex_);
          if (dwg2_hd_workers_stop_) return;
          dwg2_hd_completed_.push_back(
              Dwg2HdDecodeResult{req.entry_idx, req.pack_epoch, ok, std::move(decoded)});
        }
      }
    });
  }
}

void D3D12TextureCache::Dwg2ShutdownHdWorkers() {
  {
    std::lock_guard lock(dwg2_hd_queue_mutex_);
    dwg2_hd_workers_stop_ = true;
  }
  dwg2_hd_queue_cv_.notify_all();
  for (auto& worker : dwg2_hd_workers_) {
    if (worker.joinable()) worker.join();
  }
  dwg2_hd_workers_.clear();
  std::lock_guard lock(dwg2_hd_queue_mutex_);
  dwg2_hd_pending_.clear();
  dwg2_hd_completed_.clear();
}

void D3D12TextureCache::Dwg2ReloadHdPack() {
  Dwg2ShutdownHdWorkers();
  ++dwg2_hd_pack_epoch_;
  dwg2_hd_stat_matched_ = 0;
  dwg2_hd_stat_uploaded_ = 0;
  dwg2_hd_stat_failed_ = 0;
  dwg2_hd_stat_binds_ = 0;
  dwg2_hd_stat_window_start_ = std::chrono::steady_clock::now();
  const bool loaded = dwg2_hd_pack_.LoadFromDirectory(Dwg2PromptRoot() / L"hd-textures");
  if (loaded) {
    REXGPU_INFO("DWG2 HD 2D pack loaded: {} entries", dwg2_hd_pack_.EntryCount());
    Dwg2StartHdWorkers();
  }
}

void D3D12TextureCache::Dwg2TouchHdResident(uint32_t entry_idx) {
  Dwg2HdCacheEntry* cache = Dwg2FindHdCacheEntry(entry_idx);
  if (!cache || !cache->resource) return;
  cache->last_use_sub = command_processor_.GetCurrentSubmission();
  if (cache->in_lru) {
    dwg2_hd_lru_.splice(dwg2_hd_lru_.end(), dwg2_hd_lru_, cache->lru_it);
  } else {
    cache->lru_it = dwg2_hd_lru_.insert(dwg2_hd_lru_.end(), entry_idx);
    cache->in_lru = true;
  }
}

void D3D12TextureCache::Dwg2ReleaseCacheEntry(uint32_t entry_idx) {
  auto it = dwg2_hd_cache_.find(entry_idx);
  if (it == dwg2_hd_cache_.end()) return;
  Dwg2HdCacheEntry& cache = it->second;
  const bool had_resource = cache.resource != nullptr;
  for (const auto& pair : cache.srv_descriptors) {
    ReleaseTextureDescriptor(pair.second);
  }
  cache.srv_descriptors.clear();
  if (cache.resource) {
    if (!dwg2_hd_shutting_down_ && cache.last_use_sub > dwg2_hd_completed_sub_) {
      dwg2_hd_deferred_releases_.emplace_back(cache.last_use_sub, std::move(cache.resource));
    } else {
      cache.resource.Reset();
    }
  }
  if (cache.vram_bytes <= dwg2_hd_total_vram_bytes_) {
    dwg2_hd_total_vram_bytes_ -= cache.vram_bytes;
  } else {
    dwg2_hd_total_vram_bytes_ = 0;
  }
  if (cache.in_lru) {
    dwg2_hd_lru_.erase(cache.lru_it);
  }
  dwg2_hd_cache_.erase(it);
  if (had_resource && !dwg2_hd_shutting_down_) {
    ++dwg2_hd_binding_generation_;
  }
}

void D3D12TextureCache::Dwg2ClearHdCache() {
  for (auto& [entry_idx, cache] : dwg2_hd_cache_) {
    (void)entry_idx;
    for (const auto& pair : cache.srv_descriptors) {
      ReleaseTextureDescriptor(pair.second);
    }
    cache.srv_descriptors.clear();
    if (cache.resource) {
      if (!dwg2_hd_shutting_down_ && cache.last_use_sub > dwg2_hd_completed_sub_) {
        dwg2_hd_deferred_releases_.emplace_back(cache.last_use_sub, std::move(cache.resource));
      } else {
        cache.resource.Reset();
      }
    }
  }
  dwg2_hd_cache_.clear();
  dwg2_hd_lru_.clear();
  dwg2_hd_total_vram_bytes_ = 0;
  ++dwg2_hd_pack_epoch_;
}

bool D3D12TextureCache::Dwg2EvictHdIfNeeded(uint64_t needed_bytes) {
  for (auto it = dwg2_hd_lru_.begin();
       it != dwg2_hd_lru_.end() &&
       dwg2_hd_total_vram_bytes_ + needed_bytes > kDwg2HdVramBudgetBytes;) {
    const uint32_t victim_idx = *it++;
    auto cache_it = dwg2_hd_cache_.find(victim_idx);
    if (cache_it == dwg2_hd_cache_.end()) continue;
    if (cache_it->second.last_use_sub > dwg2_hd_completed_sub_) continue;
    Dwg2ReleaseCacheEntry(victim_idx);
  }
  return dwg2_hd_total_vram_bytes_ + needed_bytes <= kDwg2HdVramBudgetBytes ||
         dwg2_hd_lru_.empty();
}

void D3D12TextureCache::Dwg2LogHdStats() {
  REXGPU_INFO(
      "DWG2 HD 2D stats: enabled={} matched={} uploaded={} failed={} resident={} vram_mb={:.1f} binds={}",
      dwg2_hd_enabled_ ? 1 : 0, dwg2_hd_stat_matched_, dwg2_hd_stat_uploaded_,
      dwg2_hd_stat_failed_, dwg2_hd_lru_.size(),
      double(dwg2_hd_total_vram_bytes_) / (1024.0 * 1024.0), dwg2_hd_stat_binds_);
  dwg2_hd_stat_binds_ = 0;
  dwg2_hd_stat_window_start_ = std::chrono::steady_clock::now();
}

bool D3D12TextureCache::Dwg2UploadHdPixels(uint32_t entry_idx, Dwg2HdCacheEntry& cache,
                                           uint16_t width, uint16_t height, DXGI_FORMAT format,
                                           uint32_t src_row_pitch, const uint8_t* data,
                                           size_t data_size, bool create_resource,
                                           bool* budget_blocked) {
  if (budget_blocked) *budget_blocked = false;
  const bool is_bc = (format == DXGI_FORMAT_BC1_UNORM || format == DXGI_FORMAT_BC7_UNORM);
  const uint32_t row_count = is_bc ? ((uint32_t(height) + 3u) / 4u) : uint32_t(height);
  if (!data || !width || !height || !src_row_pitch ||
      uint64_t(src_row_pitch) * row_count > data_size) {
    REXGPU_WARN("DWG2 HD 2D upload invalid payload: entry={} {}x{} fmt={} pitch={} size={}",
                entry_idx, width, height, uint32_t(format), src_row_pitch, data_size);
    return false;
  }

  const auto& provider = command_processor_.GetD3D12Provider();
  ID3D12Device* device = provider.GetDevice();

  Microsoft::WRL::ComPtr<ID3D12Resource> new_resource;
  uint64_t alloc_bytes = 0;
  if (create_resource) {
    D3D12_RESOURCE_DESC tex_desc{};
    tex_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    tex_desc.Width = width;
    tex_desc.Height = height;
    tex_desc.DepthOrArraySize = 1;
    tex_desc.MipLevels = 1;
    tex_desc.Format = format;
    tex_desc.SampleDesc = {1, 0};
    tex_desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    alloc_bytes = device->GetResourceAllocationInfo(0, 1, &tex_desc).SizeInBytes;
    if (!Dwg2EvictHdIfNeeded(alloc_bytes)) {
      if (budget_blocked) *budget_blocked = true;
      return false;
    }
    const HRESULT hr = device->CreateCommittedResource(
        &ui::d3d12::util::kHeapPropertiesDefault, provider.GetHeapFlagCreateNotZeroed(),
        &tex_desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&new_resource));
    if (FAILED(hr)) {
      REXGPU_WARN("DWG2 HD 2D CreateCommittedResource (texture) failed: entry={} {}x{} fmt={} hr=0x{:08X}",
                  entry_idx, width, height, uint32_t(format), uint32_t(hr));
      return false;
    }
  } else if (!cache.resource) {
    REXGPU_WARN("DWG2 HD 2D upload missing resource: entry={}", entry_idx);
    return false;
  }

  const uint32_t aligned_pitch =
      (src_row_pitch + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u) &
      ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
  const uint64_t upload_size = uint64_t(aligned_pitch) * row_count;
  D3D12_RESOURCE_DESC upload_desc{};
  ui::d3d12::util::FillBufferResourceDesc(upload_desc, upload_size, D3D12_RESOURCE_FLAG_NONE);
  Microsoft::WRL::ComPtr<ID3D12Resource> upload_buf;
  HRESULT hr = device->CreateCommittedResource(
      &ui::d3d12::util::kHeapPropertiesUpload, provider.GetHeapFlagCreateNotZeroed(),
      &upload_desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&upload_buf));
  if (FAILED(hr)) {
    REXGPU_WARN("DWG2 HD 2D CreateCommittedResource (upload) failed: entry={} bytes={} hr=0x{:08X}",
                entry_idx, upload_size, uint32_t(hr));
    return false;
  }

  D3D12_RANGE read_range{0, 0};
  void* mapped = nullptr;
  hr = upload_buf->Map(0, &read_range, &mapped);
  if (FAILED(hr) || !mapped) {
    REXGPU_WARN("DWG2 HD 2D upload Map failed: entry={} hr=0x{:08X}", entry_idx, uint32_t(hr));
    return false;
  }
  if (aligned_pitch == src_row_pitch) {
    std::memcpy(mapped, data, upload_size);
  } else {
    auto* dst = static_cast<uint8_t*>(mapped);
    for (uint32_t r = 0; r < row_count; ++r) {
      std::memcpy(dst + size_t(r) * aligned_pitch, data + size_t(r) * src_row_pitch, src_row_pitch);
    }
  }
  upload_buf->Unmap(0, nullptr);

  ID3D12Resource* target = create_resource ? new_resource.Get() : cache.resource.Get();
  if (!create_resource) {
    command_processor_.PushTransitionBarrier(target, cache.state, D3D12_RESOURCE_STATE_COPY_DEST);
    command_processor_.SubmitBarriers();
  }

  D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
  src.pResource = upload_buf.Get();
  src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  src.PlacedFootprint.Footprint = {format, width, height, 1, aligned_pitch};
  dst.pResource = target;
  dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  command_processor_.GetDeferredCommandList().D3DCopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);

  constexpr D3D12_RESOURCE_STATES kSrvState =
      D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
  command_processor_.PushTransitionBarrier(target, D3D12_RESOURCE_STATE_COPY_DEST, kSrvState);
  command_processor_.SubmitBarriers();

  if (create_resource) {
    cache.resource = std::move(new_resource);
    cache.vram_bytes = alloc_bytes;
    dwg2_hd_total_vram_bytes_ += alloc_bytes;
  }
  cache.state = kSrvState;
  dwg2_hd_deferred_releases_.emplace_back(command_processor_.GetCurrentSubmission(),
                                          std::move(upload_buf));
  return true;
}

void D3D12TextureCache::Dwg2BeginSubmissionHd() {
  const uint32_t reload_gen = Dwg2HdPackReloadGen();
  if (reload_gen != dwg2_hd_reload_gen_) {
    dwg2_hd_reload_gen_ = reload_gen;
    dwg2_hd_clear_pending_ = true;
    dwg2_hd_enabled_ = false;
    ++dwg2_hd_binding_generation_;
    if (Dwg2HdTexturesEnabled()) {
      dwg2_hd_pack_attempted_ = true;
      Dwg2ReloadHdPack();
    } else {
      dwg2_hd_pack_attempted_ = false;
      Dwg2ShutdownHdWorkers();
      dwg2_hd_pack_.Clear();
    }
    command_processor_.ClearCaches();
    return;
  }
  if (dwg2_hd_clear_pending_) {
    return;
  }

  const bool hd_requested = Dwg2HdTexturesEnabled();
  if (hd_requested && !dwg2_hd_pack_attempted_) {
    dwg2_hd_pack_attempted_ = true;
    Dwg2ReloadHdPack();
    if (!dwg2_hd_pack_.Empty()) {
      dwg2_hd_clear_pending_ = true;
      dwg2_hd_enabled_ = false;
      ++dwg2_hd_binding_generation_;
      command_processor_.ClearCaches();
      return;
    }
  }

  const bool enabled = hd_requested && !dwg2_hd_pack_.Empty();
  if (enabled != dwg2_hd_enabled_) {
    dwg2_hd_enabled_ = enabled;
    ++dwg2_hd_binding_generation_;
    REXGPU_INFO("DWG2 HD 2D textures toggled: {}", enabled ? "on" : "off");
    Dwg2LogHdStats();
  }

  const int ctrl_style = Dwg2ControllerStyle();
  if (ctrl_style != dwg2_hd_last_ctrl_style_) {
    dwg2_hd_last_ctrl_style_ = ctrl_style;
    if (dwg2_hd_enabled_) {
      ++dwg2_hd_binding_generation_;
    }
  }

  size_t drained_count = 0;
  size_t drained_bytes = 0;
  for (;;) {
    if (drained_count >= kDwg2HdMaxDrainCount) break;
    Dwg2HdDecodeResult res;
    {
      std::lock_guard lock(dwg2_hd_queue_mutex_);
      if (dwg2_hd_completed_.empty()) break;
      const size_t next_bytes = dwg2_hd_completed_.front().data.size();
      if (drained_count > 0 && drained_bytes + next_bytes > kDwg2HdMaxDrainBytes) break;
      res = std::move(dwg2_hd_completed_.front());
      dwg2_hd_completed_.pop_front();
    }

    if (res.pack_epoch != dwg2_hd_pack_epoch_) {
      continue;
    }
    Dwg2HdCacheEntry* cache = Dwg2FindHdCacheEntry(res.entry_idx);
    if (!cache) {
      continue;
    }
    if (cache->resource) {
      cache->queued = false;
      continue;
    }
    if (!res.ok || res.entry_idx >= dwg2_hd_pack_.EntryCount()) {
      cache->queued = false;
      cache->failed = true;
      ++dwg2_hd_stat_failed_;
      REXGPU_WARN("DWG2 HD 2D decode failed: entry={} ok={} entries={}", res.entry_idx,
                  res.ok ? 1 : 0, dwg2_hd_pack_.EntryCount());
      continue;
    }

    const auto& entry = dwg2_hd_pack_.Entry(res.entry_idx);
    const size_t data_bytes = res.data.size();
    bool budget_blocked = false;
    const bool uploaded = Dwg2UploadHdPixels(
        res.entry_idx, *cache, entry.hd_width, entry.hd_height,
        static_cast<DXGI_FORMAT>(entry.dxgi_format), entry.row_pitch, res.data.data(),
        res.data.size(), true, &budget_blocked);
    if (!uploaded) {
      // If VRAM budget prevented upload because all resident entries are in-flight,
      // keep the decoded payload queued for the next submission.
      if (budget_blocked) {
        std::lock_guard lock(dwg2_hd_queue_mutex_);
        dwg2_hd_completed_.push_front(std::move(res));
        break;
      }
      cache->queued = false;
      cache->failed = true;
      ++dwg2_hd_stat_failed_;
      continue;
    }

    cache->queued = false;
    cache->prompt_style = 1;
    cache->input_generation = 0;
    if ((entry.flags & dwg2::hd_pack::kFlagPromptAtlas) && cache->prompt_kind >= 2 &&
        cache->prompt_kind <= 4) {
      cache->prompt_base = std::move(res.data);
    }
    ++dwg2_hd_stat_uploaded_;
    Dwg2TouchHdResident(res.entry_idx);
    ++dwg2_hd_binding_generation_;
    ++drained_count;
    drained_bytes += data_bytes;
  }

  if (dwg2_hd_enabled_ && dwg2_hd_stat_binds_ > 0) {
    const auto now = std::chrono::steady_clock::now();
    if (now - dwg2_hd_stat_window_start_ >= std::chrono::seconds(10)) {
      Dwg2LogHdStats();
    }
  }
}

void D3D12TextureCache::Dwg2HdEnsureQueued(D3D12Texture& texture) {
  if (!dwg2_hd_enabled_ || texture.dwg2_hd_entry_ == UINT32_MAX) {
    return;
  }
  Dwg2HdCacheEntry& cache = dwg2_hd_cache_[texture.dwg2_hd_entry_];
  if (cache.prompt_kind == 0 && texture.dwg2_atlas_kind >= 2 && texture.dwg2_atlas_kind <= 4) {
    cache.prompt_kind = texture.dwg2_atlas_kind;
  }
  if (cache.resource || cache.queued || cache.failed) {
    return;
  }
  cache.queued = true;
  {
    std::lock_guard lock(dwg2_hd_queue_mutex_);
    dwg2_hd_pending_.push_back(Dwg2HdDecodeRequest{texture.dwg2_hd_entry_, dwg2_hd_pack_epoch_});
  }
  dwg2_hd_queue_cv_.notify_one();
}

void D3D12TextureCache::Dwg2HdApplyPromptAtlas(D3D12Texture& texture) {
  if (texture.dwg2_hd_entry_ >= dwg2_hd_pack_.EntryCount() || texture.dwg2_atlas_kind < 2 ||
      texture.dwg2_atlas_kind > 4) {
    return;
  }
  Dwg2HdCacheEntry* cache = Dwg2FindHdCacheEntry(texture.dwg2_hd_entry_);
  if (!cache || !cache->resource || cache->prompt_base.empty()) {
    return;
  }
  const int style = Dwg2PromptStyle();
  uint32_t generation = Dwg2InputGeneration();
  if (uint32_t(style) == cache->prompt_style && generation == cache->input_generation) {
    return;
  }
  const auto& entry = dwg2_hd_pack_.Entry(texture.dwg2_hd_entry_);
  if (entry.dxgi_format != dwg2::hd_pack::kDxgiFormatRGBA8 || entry.native_width == 0) return;
  const int scale = int(entry.hd_width / entry.native_width);
  if (scale <= 0) return;

  auto pixels = cache->prompt_base;
  dwg2::keyboard::Bindings kb_bindings{}, kb_alt{};
  dwg2::prompt_packs::GamepadBindings gp_bindings{};
  if (style == 3) {
    kb_bindings = Dwg2KeyboardBindings(generation, kb_alt);
  } else {
    const int profile_type = (style == 2 || style == 6 || style == 7) ? 1 : 2;
    gp_bindings = Dwg2GamepadBindings(profile_type, generation);
  }
  if (!dwg2::prompt_packs::ApplyPromptAtlas(
          pixels, entry.hd_width, entry.hd_height, texture.dwg2_atlas_kind, style,
          &rex::ui::DecodeImageRGBA, Dwg2PromptRoot(), kb_bindings, kb_alt, gp_bindings, scale)) {
    return;
  }
  if (Dwg2UploadHdPixels(texture.dwg2_hd_entry_, *cache, entry.hd_width, entry.hd_height,
                          DXGI_FORMAT_R8G8B8A8_UNORM, entry.row_pitch, pixels.data(), pixels.size(),
                          false)) {
    cache->prompt_style = uint32_t(style);
    cache->input_generation = generation;
  }
}
