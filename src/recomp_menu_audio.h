#pragma once

#include <array>
#include <filesystem>
#include <SDL3/SDL.h>

namespace dwg2::recomp_menu::audio {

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

inline void Preload(const std::filesystem::path& root) {
  if (device || root.empty() || !SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
  device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
  if (!device) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return;
  }

  constexpr std::array names{L"move.wav", L"confirm.wav", L"back.wav"};
  bool any = false;
  for (size_t i = 0; i < samples.size(); ++i) {
    const auto path = root / L"user-data" / L"menu-audio" / names[i];
    std::error_code ec;
    if (std::filesystem::file_size(path, ec) > 65536 || ec) continue;
    const auto filename = path.u8string();
    auto& sample = samples[i];
    SDL_AudioSpec spec{};
    if (!SDL_LoadWAV(reinterpret_cast<const char*>(filename.c_str()), &spec,
                     &sample.pcm, &sample.bytes)) continue;
    if (spec.format != SDL_AUDIO_S16LE || spec.channels != 1 || spec.freq != 22050 ||
        sample.bytes <= 256 || sample.bytes > 65536 || sample.bytes % 2) continue;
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

}  // namespace dwg2::recomp_menu::audio
