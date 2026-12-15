#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

#if !defined(DWG2_RECOMP_MENU_AUDIO_NO_SDL) && __has_include(<SDL3/SDL.h>)
#include <SDL3/SDL.h>
#define DWG2_HAS_RECOMP_MENU_AUDIO_SDL 1
#else
#define DWG2_HAS_RECOMP_MENU_AUDIO_SDL 0
#endif

namespace dwg2::recomp_menu::audio {

struct RawCue {
  uint32_t rate = 0;
  uint32_t samples = 0;
  std::vector<uint8_t> packets;
};

using XmaDecodeFn = bool (*)(int sample_rate, const uint8_t* packets,
                             size_t packet_bytes, size_t target_samples,
                             int16_t* out_pcm);

inline constexpr std::array<const wchar_t*, 3> kCueFileNames{
    L"move.wav", L"confirm.wav", L"back.wav"};

namespace detail {

inline uint32_t ReadBE32(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
         (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

inline uint32_t ReadLE32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
         (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

inline void WriteLE32(uint8_t* p, uint32_t v) {
  p[0] = uint8_t(v & 0xFF);
  p[1] = uint8_t((v >> 8) & 0xFF);
  p[2] = uint8_t((v >> 16) & 0xFF);
  p[3] = uint8_t((v >> 24) & 0xFF);
}

inline void WriteLE16(uint8_t* p, uint16_t v) {
  p[0] = uint8_t(v & 0xFF);
  p[1] = uint8_t((v >> 8) & 0xFF);
}

}  // namespace detail

inline bool ExtractMenuCuesFromAns(const std::filesystem::path& ans_path,
                                   std::array<RawCue, 3>& out) {
  std::ifstream in(ans_path, std::ios::binary | std::ios::ate);
  if (!in) return false;
  const uint64_t file_size = static_cast<uint64_t>(in.tellg());
  if (file_size < 16 + 64 * 8) return false;
  in.seekg(0);
  uint8_t hdr[16]{};
  if (!in.read(reinterpret_cast<char*>(hdr), 16)) return false;
  const uint32_t sig = detail::ReadBE32(hdr + 0);
  const uint32_t count = detail::ReadBE32(hdr + 4);
  const uint32_t align = detail::ReadBE32(hdr + 8);
  const uint32_t res = detail::ReadBE32(hdr + 12);
  if (sig != 0x1EDE || count != 776 || align != 2048 || res != 0) return false;

  uint8_t tbl[16]{};
  in.seekg(16 + 62 * 8);
  if (!in.read(reinterpret_cast<char*>(tbl), 16)) return false;
  auto read_bank = [&](int idx, std::vector<uint8_t>& buf) -> bool {
    const uint64_t start = uint64_t(detail::ReadBE32(tbl + idx * 8)) * align;
    const uint32_t len = detail::ReadBE32(tbl + idx * 8 + 4);
    if (start < 16 + count * 8 || len < 12 || len > 1048576 || start + len > file_size)
      return false;
    buf.resize(len);
    in.seekg(static_cast<std::streamoff>(start));
    return bool(in.read(reinterpret_cast<char*>(buf.data()), len));
  };
  std::vector<uint8_t> body, header;
  if (!read_bank(0, body) || !read_bank(1, header)) return false;
  if (body.size() < 12 || header.size() < 0x38) return false;
  if (std::memcmp(body.data(), "WBD_0000", 8) != 0 ||
      std::memcmp(header.data(), "WBH_0000", 8) != 0) return false;
  if (detail::ReadBE32(body.data() + 8) != body.size() ||
      detail::ReadBE32(header.data() + 8) != header.size()) return false;
  if (std::memcmp(header.data() + 12, "SDsdVers", 8) != 0 ||
      std::memcmp(header.data() + 28, "SDsdHead", 8) != 0) return false;

  const uint32_t program = 12 + detail::ReadLE32(header.data() + 12 + 0x24);
  const uint32_t samples = 12 + detail::ReadLE32(header.data() + 12 + 0x28);
  if (program + 16 > header.size() || samples + 16 > header.size()) return false;
  if (std::memcmp(header.data() + program, "SDsdProg", 8) != 0 ||
      std::memcmp(header.data() + samples, "SDsdSmpl", 8) != 0) return false;
  const uint32_t programs = detail::ReadLE32(header.data() + program + 12);
  uint32_t start = program + 16 + programs * 4;
  if (programs < 3 || programs > 128 || start + 3 * 64 > samples) return false;
  const uint32_t sample_count = detail::ReadLE32(header.data() + samples + 12);

  std::array<RawCue, 3> parsed{};
  for (uint32_t cue = 0; cue < 3; ++cue) {
    const uint32_t end = program + detail::ReadLE32(header.data() + program + 16 + cue * 4);
    if (end - start != 64 || detail::ReadLE32(header.data() + start) != 1) return false;
    const uint32_t sample_id = detail::ReadLE32(header.data() + start + 0x38);
    if (sample_id != cue || sample_id >= sample_count) return false;
    const uint32_t smp = samples + 16 + sample_id * 0x84;
    if (smp + 0x48 > header.size()) return false;
    start = end;
    const uint32_t rate = detail::ReadLE32(header.data() + smp + 0x0C);
    const uint32_t length = detail::ReadLE32(header.data() + smp + 0x10);
    const uint32_t data_size = detail::ReadLE32(header.data() + smp + 0x44);
    const uint32_t data_off = 12 + detail::ReadLE32(header.data() + smp);
    if (rate != 22050 || length == 0 || length > rate * 2 || (length % 2) != 0) return false;
    if (data_size == 0 || data_size > 8 * 2048 || (data_size % 2048) != 0 ||
        data_off + data_size > body.size()) return false;
    parsed[cue].rate = rate;
    parsed[cue].samples = length / 2;
    parsed[cue].packets.assign(body.begin() + data_off, body.begin() + data_off + data_size);
  }
  out = std::move(parsed);
  return true;
}

inline bool ExtractMenuCuesFromRoot(const std::filesystem::path& root,
                                    std::array<RawCue, 3>& out) {
  if (root.empty()) return false;
  const std::array<std::filesystem::path, 2> candidates{
      root / L"game-data" / L"data" / L"LINKDATA.ANS",
      root / L"game-data-jp" / L"data" / L"LINKDATA.ANS",
  };
  for (const auto& candidate : candidates) {
    std::error_code ec;
    if (std::filesystem::is_regular_file(candidate, ec) &&
        ExtractMenuCuesFromAns(candidate, out)) {
      return true;
    }
  }
  return false;
}

inline bool WriteWavMono16(const std::filesystem::path& path, uint32_t rate,
                           const int16_t* pcm, size_t samples) {
  if (path.empty() || !pcm || samples == 0 || samples > 44100) return false;
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  const uint32_t data_bytes = static_cast<uint32_t>(samples * sizeof(int16_t));
  uint8_t hdr[44]{};
  std::memcpy(hdr + 0, "RIFF", 4);
  detail::WriteLE32(hdr + 4, 36 + data_bytes);
  std::memcpy(hdr + 8, "WAVEfmt ", 8);
  detail::WriteLE32(hdr + 16, 16);
  detail::WriteLE16(hdr + 20, 1);
  detail::WriteLE16(hdr + 22, 1);
  detail::WriteLE32(hdr + 24, rate);
  detail::WriteLE32(hdr + 28, rate * 2);
  detail::WriteLE16(hdr + 32, 2);
  detail::WriteLE16(hdr + 34, 16);
  std::memcpy(hdr + 36, "data", 4);
  detail::WriteLE32(hdr + 40, data_bytes);

  auto tmp = path;
  tmp += L".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(hdr), sizeof(hdr));
    out.write(reinterpret_cast<const char*>(pcm), data_bytes);
    out.flush();
    if (!out) {
      std::filesystem::remove(tmp, ec);
      return false;
    }
  }
  std::filesystem::rename(tmp, path, ec);
  if (ec) {
    std::filesystem::remove(path, ec);
    ec.clear();
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
      std::filesystem::remove(tmp, ec);
      return false;
    }
  }
  return true;
}

inline bool EnsureMenuAudioWavs(const std::filesystem::path& root,
                                XmaDecodeFn decode_xma) {
  if (root.empty() || !decode_xma) return false;
  std::array<RawCue, 3> cues;
  if (!ExtractMenuCuesFromRoot(root, cues)) return false;
  bool all_ok = true;
  for (size_t i = 0; i < 3; ++i) {
    const auto path = root / L"user-data" / L"menu-audio" / kCueFileNames[i];
    std::error_code ec;
    const auto sz = std::filesystem::file_size(path, ec);
    if (!ec && sz > 44 && sz <= 65536) continue;
    std::vector<int16_t> pcm(cues[i].samples);
    if (!decode_xma(int(cues[i].rate), cues[i].packets.data(), cues[i].packets.size(),
                    cues[i].samples, pcm.data())) {
      all_ok = false;
      continue;
    }
    if (!WriteWavMono16(path, cues[i].rate, pcm.data(), pcm.size())) all_ok = false;
  }
  return all_ok;
}

#if DWG2_HAS_RECOMP_MENU_AUDIO_SDL

// Owned by the window thread. SDL mixes these separately from paused guest audio.
struct Sample {
  SDL_AudioStream* stream = nullptr;
  Uint8* pcm = nullptr;
  Uint32 bytes = 0;
};
inline std::array<Sample, 3> samples{};
inline SDL_AudioDeviceID device = 0;
inline constexpr float kMenuGain = 0.70f;

inline void Stop() {
  if (!device) return;
  for (auto& sample : samples) {
    if (sample.stream) SDL_DestroyAudioStream(sample.stream);
    SDL_free(sample.pcm);
    sample = {};
  }
  SDL_CloseAudioDevice(device);
  device = 0;
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

inline void Preload(const std::filesystem::path& root, XmaDecodeFn decode_xma = nullptr) {
  if (device || root.empty() || !SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
  device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
  if (!device) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return;
  }

  std::array<RawCue, 3> extracted_cues{};
  bool extracted_tried = false;
  bool extracted_ok = false;
  bool any = false;

  for (size_t i = 0; i < samples.size(); ++i) {
    const auto path = root / L"user-data" / L"menu-audio" / kCueFileNames[i];
    std::error_code ec;
    auto& sample = samples[i];
    SDL_AudioSpec spec{};
    bool loaded = false;
    if (std::filesystem::file_size(path, ec) <= 65536 && !ec) {
      const auto filename = path.u8string();
      loaded = SDL_LoadWAV(reinterpret_cast<const char*>(filename.c_str()), &spec,
                           &sample.pcm, &sample.bytes) &&
               spec.format == SDL_AUDIO_S16LE && spec.channels == 1 &&
               spec.freq == 22050 && sample.bytes > 256 &&
               sample.bytes <= 65536 && (sample.bytes % 2) == 0;
      if (!loaded) {
        SDL_free(sample.pcm);
        sample.pcm = nullptr;
        sample.bytes = 0;
      }
    }
    if (!loaded && decode_xma) {
      if (!extracted_tried) {
        extracted_tried = true;
        extracted_ok = ExtractMenuCuesFromRoot(root, extracted_cues);
      }
      if (extracted_ok) {
        const auto& cue = extracted_cues[i];
        const Uint32 bytes = static_cast<Uint32>(cue.samples * sizeof(int16_t));
        if (bytes > 256 && bytes <= 65536) {
          Uint8* buf = static_cast<Uint8*>(SDL_malloc(bytes));
          if (buf && decode_xma(int(cue.rate), cue.packets.data(), cue.packets.size(),
                                cue.samples, reinterpret_cast<int16_t*>(buf))) {
            WriteWavMono16(path, cue.rate, reinterpret_cast<const int16_t*>(buf), cue.samples);
            spec = SDL_AudioSpec{SDL_AUDIO_S16LE, 1, int(cue.rate)};
            sample.pcm = buf;
            sample.bytes = bytes;
            loaded = true;
          } else {
            SDL_free(buf);
          }
        }
      }
    }
    if (!loaded) continue;
    sample.stream = SDL_CreateAudioStream(&spec, &spec);
    if (!sample.stream) continue;
    if (!SDL_BindAudioStream(device, sample.stream)) {
      SDL_DestroyAudioStream(sample.stream);
      sample.stream = nullptr;
      continue;
    }
    any = true;
  }
  if (!any) Stop();
}

inline void Play(int cue, float output_gain) {
  if (cue < 0 || size_t(cue) >= samples.size() || !(output_gain > 0)) return;
  const auto& sample = samples[cue];
  if (!sample.stream) return;
  // Retrigger without accumulating stale moves. Keep the other cues' tails.
  SDL_ClearAudioStream(sample.stream);
  SDL_SetAudioStreamGain(sample.stream, kMenuGain * output_gain);
  // The original cursor sample has a quiet 5.8 ms lead-in.
  const int skip = cue == 0 ? 128 * sizeof(Sint16) : 0;
  if (SDL_PutAudioStreamDataNoCopy(sample.stream, sample.pcm + skip,
                                   int(sample.bytes) - skip, nullptr, nullptr)) {
    SDL_FlushAudioStream(sample.stream);
  }
}

#endif  // DWG2_HAS_RECOMP_MENU_AUDIO_SDL

}  // namespace dwg2::recomp_menu::audio
