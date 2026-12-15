#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <assert.h>
#include <intrin.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace dwg2_zstd {
#include "zstddeclib.inc"
}  // namespace dwg2_zstd
#include "automatic_save.h"
#include "camera_control.h"
#include "camera_refresh.h"
#include "fov_effects.h"
#include "hd_texture_pack.h"
#include "region_addrs.h"
#include "game_ui_assets.h"
#include "input_config.h"
#include "keyboard_art.h"
#include "pc_storage_text.h"
#include "player_control_settings.h"
#include "prompt_control.h"
#include "reciprocal_friendship.h"
#include "startup_notice_policy.h"
#include "ui_atlas.h"
#include "ui_2d_fingerprints.h"
#if __has_include(<stb_image.h>)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#include <stb_image.h>
#include "prompt_packs.h"
#define DWG2_HAS_PROMPT_PACK_PNG_TESTS 1
#endif
#include "recomp_menu_layout.h"
#include "runtime_pause.h"
#include "startup_load.h"
#include "achievement_recovery.h"
#include "video_control.h"
#include "voice_control.h"
#define DWG2_RECOMP_MENU_AUDIO_NO_SDL 1
#include "recomp_menu_audio.h"
#define DWG2_WINDOW_CONTROLS_LANGUAGE_ONLY 1
#include "window_controls.h"
#include "xma_synchronization.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <thread>

extern "C" std::atomic<uint32_t> Dwg2PauseRequested{0};

#define CHECK(cond)                                                               \
  do {                                                                            \
    if (!(cond)) {                                                                \
      std::fprintf(stderr, "CHECK failed (%s:%d): %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                                   \
    }                                                                             \
  } while (0)

int main() {
  CHECK(dwg2::video::present_fps.load() == 60);
  CHECK(!dwg2::video::ValidFps(30) && dwg2::video::NormalizeFps(30) == 60);
  CHECK(dwg2::video::NormalizeFps(144) == 60);
  CHECK(dwg2::video::NormalizeFps(0) == 0 && dwg2::video::NormalizeFps(120) == 120);
  CHECK(dwg2::video::HostPacingFps(60, true) == 0);
  CHECK(dwg2::video::HostPacingFps(120, true) == 0);
  CHECK(dwg2::video::HostPacingFps(120, false) == 120);

  // Lock-free pause tick tracking checks.
  CHECK(!dwg2::pause::Requested());
  CHECK(dwg2::pause::ExcludedTicks(1000) == 0);
  CHECK(dwg2::pause::ActiveTicks(1000) == 1000);
  CHECK(dwg2::pause::Set(true, 1500));
  CHECK(dwg2::pause::Requested());
  CHECK(dwg2::pause::ActiveTicks(2000) == 1500);
  CHECK(dwg2::pause::ExcludedTicks(2000) == 500);
  CHECK(dwg2::pause::Set(false, 2500));
  CHECK(!dwg2::pause::Requested());
  CHECK(dwg2::pause::ExcludedTicks(3000) == 1000);
  CHECK(dwg2::pause::ActiveTicks(3000) == 2000);
  // Monotonic clamp when a concurrent reader samples a stale raw clock.
  CHECK(dwg2::pause::ActiveTicks(1900) == 2000);

  // A guest safe point must wait for Resume while the host clock keeps excluding the pause.
  {
    using namespace std::chrono_literals;
    CHECK(dwg2::pause::Set(true, 4000));
    std::promise<void> entered, returned;
    auto guest_entered = entered.get_future();
    auto guest_returned = returned.get_future();
    std::thread guest([&] {
      entered.set_value();
      dwg2::pause::Point();
      returned.set_value();
    });
    const bool reached = guest_entered.wait_for(1s) == std::future_status::ready;
    const bool parked = guest_returned.wait_for(30ms) == std::future_status::timeout;
    const auto held_ticks = dwg2::pause::ActiveTicks(1004000);
    const bool resumed = dwg2::pause::Set(false, 1004000);
    guest.join();
    CHECK(reached && parked && resumed);
    CHECK(guest_returned.wait_for(0ms) == std::future_status::ready);
    CHECK(held_ticks == 3000 && dwg2::pause::ActiveTicks(1004010) == held_ticks + 10);
  }

  // Camera refresh L1 cache & FOV bounds checks.
  dwg2::camera::RefreshTracker tracker;
  CHECK(tracker.NeedsRefresh(0x82001000u, 0));
  CHECK(!tracker.NeedsRefresh(0x82001000u, 0));
  CHECK(tracker.NeedsRefresh(0x82001000u, 25));
  CHECK(!tracker.NeedsRefresh(0x82001000u, 25));
  CHECK(dwg2::camera::ValidPercent(50));
  CHECK(dwg2::camera::ValidPercent(100));
  CHECK(!dwg2::camera::ValidPercent(105));
  CHECK(!dwg2::camera::ValidPercent(52));

  // FOV caller classification & scaling checks across Default/50%/100% (including projX < 1.0).
  {
    auto make_sample = [](float orig, int boost) {
      const double adj = dwg2::camera::AdjustedAngle(orig, boost);
      const float y = float(1.0 / std::tan(adj * 0.5));
      const float x = y / (16.0f / 9.0f);
      return dwg2::camera::ProjectionSample{orig, 16.0f / 9.0f, x, y, 0u};
    };
#if defined(DWG2_REGION_JP)
    const std::array<uint32_t, 4> trig_callers = {
      dwg2::addrs::kFovTrigCaller0, dwg2::addrs::kFovTrigCaller1,
      dwg2::addrs::kFovTrigCaller2, dwg2::addrs::kFovTrigCaller3,
    };
    const std::array<uint32_t, 1> tan_callers = {
      dwg2::addrs::kFovTanCaller0,
    };
    const std::array<uint32_t, 5> full_callers = {
      dwg2::addrs::kFovFullCaller0, dwg2::addrs::kFovFullCaller1, dwg2::addrs::kFovFullCaller2,
      dwg2::addrs::kFovFullCaller3, dwg2::addrs::kFovFullCaller4,
    };
#else
    const std::array<uint32_t, 10> trig_callers = {
      dwg2::addrs::kFovTrigCaller0, dwg2::addrs::kFovTrigCaller1, dwg2::addrs::kFovTrigCaller2,
      dwg2::addrs::kFovTrigCaller3, dwg2::addrs::kFovTrigCaller4, dwg2::addrs::kFovTrigCaller5,
      dwg2::addrs::kFovTrigCaller6, dwg2::addrs::kFovTrigCaller7, dwg2::addrs::kFovTrigCaller8,
      dwg2::addrs::kFovTrigCaller9,
    };
    const std::array<uint32_t, 3> tan_callers = {
      dwg2::addrs::kFovTanCaller0, dwg2::addrs::kFovTanCaller1, dwg2::addrs::kFovTanCaller2,
    };
    const std::array<uint32_t, 1> full_callers = {
      dwg2::addrs::kFovFullCaller0,
    };
#endif
    constexpr float kOrig30 = 0.5235988f;
    CHECK(make_sample(kOrig30, 100).x < 1.0f);
    for (uint32_t c : trig_callers) CHECK(dwg2::camera::ClassifyFovCaller(c) == dwg2::camera::FovCallKind::TrigHalfAngle);
    for (uint32_t c : tan_callers) CHECK(dwg2::camera::ClassifyFovCaller(c) == dwg2::camera::FovCallKind::TanHalfAngle);
    for (uint32_t c : full_callers) CHECK(dwg2::camera::ClassifyFovCaller(c) == dwg2::camera::FovCallKind::FullAngle);
    CHECK(dwg2::camera::ClassifyFovCaller(0x82000000u) == dwg2::camera::FovCallKind::None);

    for (int boost : {50, 100}) {
      const auto s = make_sample(kOrig30, boost);
      const float exp_half = float(dwg2::camera::AdjustedAngle(kOrig30, boost) * 0.5);
      const float exp_full = float(dwg2::camera::AdjustedAngle(kOrig30, boost));
      float out = 0.0f;
      for (uint32_t c : trig_callers) {
        out = 0.0f;
        CHECK(dwg2::camera::ScaleFovInput(s, boost, c, dwg2::camera::FovCallKind::TrigHalfAngle, kOrig30 * 0.5f, out));
        CHECK(out == exp_half);
        out = 0.0f;
        CHECK(dwg2::camera::EffectsHalfAngle(s, boost, c, kOrig30 * 0.5f, out) && out == exp_half);
      }
      for (uint32_t c : tan_callers) {
        out = 0.0f;
        CHECK(dwg2::camera::ScaleFovInput(s, boost, c, dwg2::camera::FovCallKind::TanHalfAngle, kOrig30 * 0.5f, out));
        CHECK(out == exp_half);
        CHECK(!dwg2::camera::EffectsHalfAngle(s, boost, c, kOrig30 * 0.5f, out));
      }
      for (uint32_t c : full_callers) {
        out = 0.0f;
        CHECK(dwg2::camera::ScaleFovInput(s, boost, c, dwg2::camera::FovCallKind::FullAngle, kOrig30, out));
        CHECK(out == exp_full);
        CHECK(!dwg2::camera::EffectsHalfAngle(s, boost, c, kOrig30, out));
      }
    }

    const auto s0 = make_sample(kOrig30, 0);
    const auto s100 = make_sample(kOrig30, 100);
    auto s_ortho = s100; s_ortho.mode = 1u;
    float out = 0.0f;
    CHECK(!dwg2::camera::ScaleFovInput(s0, 0, dwg2::addrs::kFovTrigCaller0, dwg2::camera::FovCallKind::TrigHalfAngle, kOrig30 * 0.5f, out));
    CHECK(!dwg2::camera::ScaleFovInput(s100, 100, 0x82111111u, dwg2::camera::FovCallKind::TrigHalfAngle, kOrig30 * 0.5f, out));
    CHECK(!dwg2::camera::ScaleFovInput(s100, 100, dwg2::addrs::kFovTrigCaller0, dwg2::camera::FovCallKind::TanHalfAngle, kOrig30 * 0.5f, out));
    CHECK(!dwg2::camera::ScaleFovInput(s100, 100, dwg2::addrs::kFovTanCaller0, dwg2::camera::FovCallKind::TrigHalfAngle, kOrig30 * 0.5f, out));
    CHECK(!dwg2::camera::ScaleFovInput(s100, 100, dwg2::addrs::kFovFullCaller0, dwg2::camera::FovCallKind::TanHalfAngle, kOrig30, out));
    CHECK(!dwg2::camera::ScaleFovInput(s_ortho, 100, dwg2::addrs::kFovTanCaller0, dwg2::camera::FovCallKind::TanHalfAngle, kOrig30 * 0.5f, out));
    CHECK(!dwg2::camera::ScaleFovInput(s0, 100, dwg2::addrs::kFovTanCaller0, dwg2::camera::FovCallKind::TanHalfAngle, kOrig30 * 0.5f, out));
    CHECK(!dwg2::camera::ScaleFovInput(s100, 100, dwg2::addrs::kFovTanCaller0, dwg2::camera::FovCallKind::TanHalfAngle, kOrig30 * 0.5f + 0.01f, out));
    CHECK(!dwg2::camera::ScaleFovInput(s100, 100, dwg2::addrs::kFovTanCaller0, dwg2::camera::FovCallKind::TanHalfAngle, std::numeric_limits<float>::quiet_NaN(), out));
    CHECK(!dwg2::camera::ScaleFovInput(s100, 100, dwg2::addrs::kFovTanCaller0, dwg2::camera::FovCallKind::TanHalfAngle, std::numeric_limits<float>::infinity(), out));
  }

  // Startup load / automatic save snapshot gate checks (all 3 regions via region_addrs.h).
  {
    dwg2::startup::LoadSnapshot ls{};
    ls.caller = dwg2::addrs::kStartupLoadCaller;
    ls.mode = 2;
    ls.state = 5;
    ls.buffer = 0x10000000;
    ls.magic = 0x00790001;
    ls.count = 5;
    ls.stride = 0x000A4000;
    ls.occupied = 1;
    ls.data_offset = 64;
    CHECK(dwg2::startup::CanLoadFirstSlot(ls));
    ls.slot_type = dwg2::addrs::kInterimSlotType;
    CHECK(!dwg2::startup::CanLoadFirstSlot(ls));
    ls.interim_offset = 250880;
    CHECK(dwg2::startup::CanLoadFirstSlot(ls));
    ls.occupied = 16;
    CHECK(!dwg2::startup::ValidSlot(ls, 0) && dwg2::startup::ValidSlot(ls, 4));
    CHECK(!dwg2::startup::ValidSlot(ls, 5));
    using namespace dwg2::recovery;
    CHECK(Loading(1,7,0,0) && Loading(2,7,0,0));
    CHECK(!Loading(0,7,0,0) && !Loading(1,7,1,0) && !Loading(1,7,0,2));
    CHECK(!Loading(2,5,0,0) && !Loading(2,8,0,2));
    CHECK(Applied(8,2) && !Applied(8,1) && !Applied(7,2) && !Applied(0,0));
    const auto& tables = dwg2::addrs::kCareerTables;
    unsigned metadata = 80, index = 78, story = 382, size = 1;
    auto eligible = [&] {
      return EligibleMask([&](uint32_t p) -> unsigned {
        if (p == tables.counts+4) return metadata;
        if (p == tables.counts+8) return 66;
        if (p == tables.counts+24) return 560;
        if (p >= tables.story_indices && p < tables.story_indices+160) return story;
        return 72;
      }, [&](uint32_t p) {return p >= tables.gallery && p < tables.gallery+8 ? size : index;});
    };
    const auto full = dwg2::addrs::kCareerTitle == 0x4E4D07FB ? 0x3fffffffu : 0x7ffffffu;
    CHECK(eligible() == full);
    size = 0;
    CHECK(eligible() == (full & ~0x3c000u));
    metadata = 0;
    CHECK(eligible() == (full & ~0x83c000u));
    index = 0xffff;
    CHECK(!eligible());
    index = 0; story = 560;
    CHECK(!eligible());

    dwg2::saving::Snapshot ss{};
    ss.caller = dwg2::addrs::kMissionSaveCaller;
    ss.mode = 0;
    ss.state = 5;
    ss.ready = 2;
    ss.buffer = 0x10000000;
    ss.magic = 0x00790001;
    ss.count = 5;
    ss.stride = 0x000A4000;
    ss.data_offset = 64;
    CHECK(dwg2::saving::CanSaveFirstSlot(ss));
    CHECK(!dwg2::saving::CanSaveFirstSlot(ss, false));
    ss.caller = dwg2::saving::kResultsSaveCaller;
    CHECK(dwg2::saving::CanSaveFirstSlot(ss));
    CHECK(!dwg2::saving::CanSaveFirstSlot(ss, false));
    ss.caller = dwg2::addrs::kAutoSaveOptionsCaller;
    CHECK(dwg2::saving::CanSaveFirstSlot(ss) && !dwg2::saving::IsMissionSaveCaller(ss.caller));
    CHECK(!dwg2::saving::CanSaveFirstSlot(ss, false));
    ss.caller = 0x82168934u;
    CHECK(!dwg2::saving::CanSaveFirstSlot(ss));
    ss.caller = 0x8212670Cu;
    CHECK(!dwg2::saving::CanSaveFirstSlot(ss));
    ss.caller = dwg2::saving::kResultsSaveCaller;
    ss.magic = 0;
    CHECK(!dwg2::saving::CanSaveFirstSlot(ss));
    CHECK(dwg2::saving::CanStartResultsSave(dwg2::saving::kResultsSaveVtable, 0, 5));
    CHECK(dwg2::saving::CanStartResultsSave(dwg2::saving::kResultsSaveVtable, 0, 4));
    CHECK(!dwg2::saving::CanStartResultsSave(dwg2::saving::kResultsSaveVtable, 0, 5, false));
    CHECK(!dwg2::saving::CanStartResultsSave(dwg2::saving::kResultsSaveVtable, 0, 4, false));
    CHECK(!dwg2::saving::CanStartResultsSave(dwg2::saving::kResultsSaveVtable, 0, 1));
    for (uint32_t state = 1; state <= 7; ++state)
      CHECK(!dwg2::saving::CanStartResultsSave(dwg2::saving::kResultsSaveVtable, state, 5));
    CHECK(!dwg2::saving::CanStartResultsSave(0, 0, 5));
    CHECK(dwg2::saving::CanShortenMissionSaveMessage(8, 1, 1));
    CHECK(!dwg2::saving::CanShortenMissionSaveMessage(7, 1, 1));
    CHECK(!dwg2::saving::CanShortenMissionSaveMessage(0, 0, 1));
    CHECK(!dwg2::saving::CanShortenMissionSaveMessage(8, 2, 1));
    CHECK(!dwg2::saving::CanShortenMissionSaveMessage(8, 1, 0));

#if defined(DWG2_REGION_JP)
    constexpr const char* kJpSystemStorage =
        "\x83\x56\x83\x58\x83\x65\x83\x80\x83\x58\x83\x67\x83\x8C\x81\x5B\x83\x57";
    CHECK(dwg2::storage::DisplayText("Xbox360\x83\x6E\x81\x5B\x83\x68\x83\x66\x83\x42\x83\x58\x83\x4E") ==
          kJpSystemStorage);
    CHECK(dwg2::storage::DisplayText("Xbox360\x83\x81\x83\x82\x83\x8A\x81\x5B\x83\x86\x83\x6A\x83\x62\x83\x67") ==
          kJpSystemStorage);
    CHECK(dwg2::storage::DisplayText(
              "DEVICE\n\x82\xF0\x83\x60\x83\x46\x83\x62\x83\x4E\x92\x86\x82\xC5\x82\xB7") ==
          std::string(kJpSystemStorage) +
              "\n\x82\xF0\x83\x60\x83\x46\x83\x62\x83\x4E\x92\x86\x82\xC5\x82\xB7");
    CHECK(dwg2::startup::AdvanceStorageNotice(
        dwg2::addrs::kStartupLoadCaller, 2, 1, dwg2::startup::kStartupStorageNoticePrefix));
    CHECK(!dwg2::startup::AdvanceStorageNotice(
        dwg2::addrs::kMissionSaveCaller, 2, 1, dwg2::startup::kStartupStorageNoticePrefix));
#else
    CHECK(dwg2::storage::DisplayText("Xbox 360 Hard Drive") == "System Storage");
    CHECK(dwg2::storage::DisplayText("Checking the DEVICE...") == "Checking system storage...");
    CHECK(dwg2::startup::AdvanceStorageNotice(
        dwg2::addrs::kStartupLoadCaller, 2, 1, dwg2::startup::kStartupStorageNoticePrefix));
    CHECK(!dwg2::startup::AdvanceStorageNotice(
        dwg2::addrs::kMissionSaveCaller, 2, 1, dwg2::startup::kStartupStorageNoticePrefix));
#endif
  }

  // XMA2 packet offset bounds and 3-stream interleaved skip traversal checks.
  CHECK(!dwg2::xma::HasFrameStart(31));
  CHECK(dwg2::xma::HasFrameStart(32));
  CHECK(dwg2::xma::HasFrameStart(16340u + dwg2::xma::kBitsPerPacketHeader));  // 16372 < 16384
  CHECK(dwg2::xma::HasFrameStart(dwg2::xma::kBitsPerPacket - 1));
  CHECK(!dwg2::xma::HasFrameStart(dwg2::xma::kBitsPerPacket));
  CHECK(!dwg2::xma::HasFrameStart(0x7FFFu + dwg2::xma::kBitsPerPacketHeader));  // 32799

  auto write_xma2_hdr = [](uint8_t* pkt, uint32_t offset_val, uint8_t skip) {
    pkt[0] = uint8_t((1u << 2) | ((offset_val >> 13) & 0x3u));
    pkt[1] = uint8_t((offset_val >> 5) & 0xFFu);
    pkt[2] = uint8_t(((offset_val & 0x1Fu) << 3) | 1u);
    pkt[3] = skip;
  };
  constexpr uint32_t kPkts = 16;
  std::array<uint8_t, kPkts * 2048> block{};
  for (uint32_t i = 0; i < kPkts; ++i) {
    write_xma2_hdr(&block[i * 2048], 64, (i + 3 >= kPkts) ? 0xFF : 2);
  }
  // Stream 1 packets (1, 4, 7, 10, 13): two 0x7FFF continuations then packet 7 frame,
  // ending with valid last-32-bit frame at packet 13 (skip=0xFF).
  write_xma2_hdr(&block[1 * 2048], 0x7FFF, 2);
  write_xma2_hdr(&block[4 * 2048], 0x7FFF, 2);
  write_xma2_hdr(&block[7 * 2048], 128, 2);
  write_xma2_hdr(&block[13 * 2048], 16340, 0xFF);
  CHECK(dwg2::xma::NextPacketIndex(1, 2, kPkts) == 4);
  CHECK(dwg2::xma::FindNextPacketReadOffset(block.data(), 1, kPkts) ==
        7u * dwg2::xma::kBitsPerPacket + 128u + dwg2::xma::kBitsPerPacketHeader);
  CHECK(dwg2::xma::FindNextPacketReadOffset(block.data(), 13, kPkts) ==
        13u * dwg2::xma::kBitsPerPacket + 16340u + dwg2::xma::kBitsPerPacketHeader);
  CHECK(dwg2::xma::NextPacketIndex(13, 0xFF, kPkts) == kPkts);
  CHECK(dwg2::xma::FindNextPacketReadOffset(block.data(), kPkts, kPkts) ==
        dwg2::xma::kBitsPerPacketHeader);
  // Continuation-only final packet with skip=0xFF must terminate without crossing into packet 14/15.
  write_xma2_hdr(&block[13 * 2048], 0x7FFF, 0xFF);
  CHECK(dwg2::xma::FindNextPacketReadOffset(block.data(), 13, kPkts) ==
        dwg2::xma::kBitsPerPacketHeader);

  // Prompt auto-detection, SDL3 controller classification, and explicit override checks.
  dwg2::prompts::has_input_activity.store(false);
  dwg2::prompts::controller_seeded.store(false);
  dwg2::prompts::choice.store(0);
  dwg2::prompts::last_device.store(1);
  dwg2::prompts::last_controller.store(1);
  dwg2::prompts::SeedConnectedController(dwg2::prompts::kXboxSeries);
  CHECK(dwg2::prompts::Effective() == dwg2::prompts::kXboxSeries);
  CHECK(dwg2::prompts::last_controller.load() == dwg2::prompts::kXboxSeries);
  // Seeding happens at most once until real input activity.
  dwg2::prompts::SeedConnectedController(dwg2::prompts::kPs5);
  CHECK(dwg2::prompts::Effective() == dwg2::prompts::kXboxSeries);
  CHECK(dwg2::prompts::NotifyActivity(dwg2::prompts::kPs4, true));
  CHECK(dwg2::prompts::Effective() == dwg2::prompts::kPs4);
  // Once input activity happened, SeedConnectedController does not clobber active device.
  dwg2::prompts::controller_seeded.store(false);
  dwg2::prompts::SeedConnectedController(dwg2::prompts::kSwitch);
  CHECK(dwg2::prompts::Effective() == dwg2::prompts::kPs4);
  CHECK(dwg2::prompts::NotifyActivity(dwg2::prompts::kKeyboard, false));
  CHECK(dwg2::prompts::Effective() == dwg2::prompts::kKeyboard);
  // Manual choice honors explicit selection 1..8 (including Keyboard).
  dwg2::prompts::choice.store(dwg2::prompts::kPs5);
  CHECK(dwg2::prompts::Effective() == dwg2::prompts::kPs5);
  dwg2::prompts::choice.store(dwg2::prompts::kSwitch);
  CHECK(dwg2::prompts::Effective() == dwg2::prompts::kSwitch);
  dwg2::prompts::choice.store(dwg2::prompts::kKeyboard);
  CHECK(dwg2::prompts::Effective() == dwg2::prompts::kKeyboard);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(6, 6, 0x054C, 0x0CE6, true, "DualSense") == dwg2::prompts::kPs5);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(0, 0, 0x054C, 0x0DF2, true, "DualSense Edge") == dwg2::prompts::kPs5);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(5, 5, 0x054C, 0x05C4, false, "DualShock 4") == dwg2::prompts::kPs4);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(4, 4, 0x054C, 0x0268, false, "PS3") == dwg2::prompts::kPs3);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(7, 7, 0x057E, 0x2009, true, "Switch Pro Controller") == dwg2::prompts::kSwitch);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(10, 10, 0x057E, 0x2006, true, "Joy-Con Pair") == dwg2::prompts::kSwitch);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(3, 3, 0x045E, 0x0B12, true, "Xbox Wireless Controller") == dwg2::prompts::kXboxSeries);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(3, 3, 0x045E, 0x0B13, true, "Xbox Series BLE") == dwg2::prompts::kXboxSeries);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(3, 3, 0x0F0D, 0x0100, true, "Third-party Series") == dwg2::prompts::kXboxSeries);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(3, 3, 0x045E, 0x02EA, false, "Xbox One S") == dwg2::prompts::kXboxOne);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(3, 3, 0x045E, 0x0B00, false, "Xbox Elite 2") == dwg2::prompts::kXboxOne);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(2, 2, 0x045E, 0x028E, false, "X360") == dwg2::prompts::kXbox360);
  CHECK(dwg2::prompts::ClassifyGamepadStyle(1, 1, 0x1234, 0x5678, false, "Generic XInput") == dwg2::prompts::kXbox360);
  dwg2::prompts::choice.store(0);
  dwg2::prompts::last_device.store(1);
  dwg2::prompts::last_controller.store(1);
  dwg2::prompts::has_input_activity.store(false);
  dwg2::prompts::controller_seeded.store(false);

#ifdef DWG2_HAS_PROMPT_PACK_PNG_TESTS
  {
    auto decode_png = [](const uint8_t* data, size_t sz, int& w, int& h) -> std::vector<uint8_t> {
      w = h = 0;
      if (!data || sz == 0) return {};
      int ch = 0;
      stbi_uc* p = stbi_load_from_memory(data, int(sz), &w, &h, &ch, 4);
      if (!p) return {};
      std::vector<uint8_t> out(p, p + size_t(w) * size_t(h) * 4);
      stbi_image_free(p);
      return out;
    };
    CHECK(dwg2::prompt_packs::kPackAssetCount == 317);
    for (size_t i = 0; i < dwg2::prompt_packs::kPackAssetCount; ++i) {
      const auto& a = dwg2::prompt_packs::kPackAssets[i];
      if (i > 0) CHECK(std::string_view(dwg2::prompt_packs::kPackAssets[i - 1].path) < std::string_view(a.path));
      CHECK(dwg2::prompt_packs::FindEmbeddedAsset(a.path) == &a);
      int w = 0, h = 0;
      auto rgba = decode_png(dwg2::prompt_packs::kPackPngBlob + a.offset, a.size, w, h);
      CHECK(w > 0 && h > 0 && rgba.size() == size_t(w) * size_t(h) * 4);
    }

    auto has_nonzero_alpha = [](const std::vector<uint8_t>& buf, int aw, int x, int y, int w, int h) {
      for (int yy = 0; yy < h; ++yy)
        for (int xx = 0; xx < w; ++xx)
          if (buf[(size_t(y + yy) * size_t(aw) + size_t(x + xx)) * 4 + 3] != 0) return true;
      return false;
    };
    dwg2::keyboard::Bindings def_kb{}, def_kb_alt{};
    const auto kb_prof = dwg2::input::Defaults(0);
    for (int i = 0; i < 25; ++i) {
      def_kb[i] = kb_prof.bind[i].kind == 1 ? unsigned(kb_prof.bind[i].code) : 0u;
      def_kb_alt[i] = kb_prof.alternate[i].kind == 1 ? unsigned(kb_prof.alternate[i].code) : 0u;
    }
    dwg2::prompt_packs::GamepadBindings def_gp{};
    const auto xb_prof = dwg2::input::Defaults(2);
    for (int i = 0; i < 25; ++i) {
      def_gp.kind[i] = xb_prof.bind[i].kind;
      def_gp.code[i] = xb_prof.bind[i].code;
      def_gp.sign[i] = xb_prof.bind[i].sign;
    }

    for (int st : {1, 2, 3, 4, 5, 6, 7, 8}) {
      std::vector<uint8_t> k2(size_t(512) * 256 * 4, 0);
      k2[(size_t(150) * 512 + 10) * 4 + 3] = 200; // simulated backing inside (0,144,108,108)
      CHECK(dwg2::prompt_packs::ApplyPromptAtlas(k2, 512, 256, 2, st, decode_png, {}, def_kb, def_kb_alt, def_gp));
      CHECK(k2[(size_t(150) * 512 + 10) * 4 + 3] == 200);
      if (st != 1) CHECK(has_nonzero_alpha(k2, 512, 72, 72, 72, 72));

      std::vector<uint8_t> k3(size_t(1024) * 512 * 4, 0);
      CHECK(dwg2::prompt_packs::ApplyPromptAtlas(k3, 1024, 512, 3, st, decode_png, {}, def_kb, def_kb_alt, def_gp));
      if (st != 1) CHECK(has_nonzero_alpha(k3, 1024, 422, 177, 53, 27));

      std::vector<uint8_t> k4(size_t(1024) * 512 * 4, 0);
      CHECK(dwg2::prompt_packs::ApplyPromptAtlas(k4, 1024, 512, 4, st, decode_png, {}, def_kb, def_kb_alt, def_gp));
      if (st == 2 || st == 3 || st == 6 || st == 7 || st == 8) {
        CHECK(has_nonzero_alpha(k4, 1024, 688, 170, 44, 27));
      }

      std::vector<uint8_t> k5(131072, 0x5A);
      CHECK(dwg2::prompt_packs::ApplyControllerDiagram(st, decode_png, {}, def_kb, def_kb_alt, k5));
      CHECK(k5.size() == 131072);
      if (st == 1) CHECK(k5[0] == 0x5A);
      else CHECK(k5[0] != 0x5A || k5[8] != 0x5A);
    }

    // Dynamic remapping checks: Keyboard wide key + Switch/Xbox360/PS5 remap + unbound clear.
    auto remap_gp = def_gp;
    remap_gp.kind[0] = 2; remap_gp.code[0] = 9;   // A -> LB
    remap_gp.kind[2] = 0; remap_gp.code[2] = 0;   // X -> Unbound
    remap_gp.kind[9] = 2; remap_gp.code[9] = 20;  // Start -> Touchpad
    std::vector<uint8_t> ps5_k2(size_t(512) * 256 * 4, 123);
    CHECK(dwg2::prompt_packs::ApplyPromptAtlas(ps5_k2, 512, 256, 2, dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, remap_gp));
    CHECK(ps5_k2[(size_t(0) * 512 + 396) * 4 + 3] == 0); // unbound X cleared to transparent
    std::vector<uint8_t> ps5_k3(size_t(1024) * 512 * 4, 0);
    CHECK(dwg2::prompt_packs::ApplyPromptAtlas(ps5_k3, 1024, 512, 3, dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, remap_gp));
    CHECK(has_nonzero_alpha(ps5_k3, 1024, 422, 177, 53, 27));

    auto remap_kb = def_kb;
    remap_kb[0] = 'K';
    remap_kb[9] = VK_TAB;
    remap_kb[2] = 'L' | 0x100u; // Shift+L -> Keycap fallback
    std::vector<uint8_t> kb_k3(size_t(1024) * 512 * 4, 0);
    CHECK(dwg2::prompt_packs::ApplyPromptAtlas(kb_k3, 1024, 512, 3, dwg2::prompts::kKeyboard, decode_png, {}, remap_kb, def_kb_alt, def_gp));
    CHECK(has_nonzero_alpha(kb_k3, 1024, 297, 249, 28, 27));
    CHECK(has_nonzero_alpha(kb_k3, 1024, 422, 177, 53, 27));
    CHECK(has_nonzero_alpha(kb_k3, 1024, 705, 165, 28, 27));
    std::vector<uint8_t> kb_k5(131072, 0);
    CHECK(dwg2::prompt_packs::ApplyControllerDiagram(dwg2::prompts::kKeyboard, decode_png, {}, remap_kb, def_kb_alt, kb_k5));

    // JP button prompt atlas: fingerprints (kind=4 shoulders, kind=6 menu icons),
    // ApplyJpMenuIcons remapping all 17 JP slots, and JP controller diagram BC3.
    {
      std::vector<uint8_t> jp_icons(1024u * 512u * 4u, 0);
      for (int st : {1, 2, 3, 4, 5, 6, 7, 8}) {
        auto buf = jp_icons;
        CHECK(dwg2::atlas::ApplyJpMenuIcons(buf, 1024, 512, [&](std::vector<uint8_t>& staged) {
          return dwg2::prompt_packs::ApplyPromptAtlas(
              staged, 1024, 512, 3, st, decode_png, {}, def_kb, def_kb_alt, def_gp);
        }));
        if (st != 1) {
          // Verify JP a (381,291), start (97,329), and style-specific static icons.
          CHECK(has_nonzero_alpha(buf, 1024, 381, 291, 28, 27));
          CHECK(has_nonzero_alpha(buf, 1024, 97, 329, 53, 27));
          if (st == 2 || st == 3 || st == 6 || st == 7 || st == 8) {
            CHECK(has_nonzero_alpha(buf, 1024, 269, 260, 26, 28));
          }
          if (st == 3) {
            CHECK(has_nonzero_alpha(buf, 1024, 609, 205, 28, 27));
            CHECK(has_nonzero_alpha(buf, 1024, 953, 77, 28, 27));
          }
          // Ensure USA-only coordinates remain untouched in JP buffer.
          CHECK(!has_nonzero_alpha(buf, 1024, 297, 249, 28, 27));
        }
      }
      // Xbox 360 style=1 remapping (A -> LB, X -> unbound) preserves & swaps native JP icons.
      auto buf_xb = jp_icons;
      buf_xb[(size_t(295) * 1024 + 330) * 4 + 3] = 222; // pixel inside JP LB (326,293,26,21)
      buf_xb[(size_t(85) * 1024 + 905) * 4 + 3] = 211;  // pixel inside JP X (901,81,28,27)
      CHECK(dwg2::atlas::ApplyJpMenuIcons(buf_xb, 1024, 512, [&](std::vector<uint8_t>& staged) {
        return dwg2::prompt_packs::ApplyPromptAtlas(
            staged, 1024, 512, 3, dwg2::prompts::kXbox360, decode_png, {}, def_kb, def_kb_alt, remap_gp);
      }));
      CHECK(has_nonzero_alpha(buf_xb, 1024, 381, 291, 28, 27));   // A received LB
      CHECK(!has_nonzero_alpha(buf_xb, 1024, 901, 81, 28, 27));   // Unbound X cleared
    }

    // PromptPacks 4x scaling (scale=4) for HD 2D sheets (kinds 2, 3, and 4).
    {
      std::vector<uint8_t> hd_k2(size_t(2048) * 1024 * 4, 0);
      hd_k2[(size_t(150 * 4) * 2048 + 10 * 4) * 4 + 3] = 200;
      CHECK(dwg2::prompt_packs::ApplyPromptAtlas(
          hd_k2, 2048, 1024, 2, dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, remap_gp, 4));
      CHECK(hd_k2[(size_t(150 * 4) * 2048 + 10 * 4) * 4 + 3] == 200);
      // 4x slot {72,72,72,72} -> {288,288,288,288}; check outer quadrant beyond 1x size.
      CHECK(has_nonzero_alpha(hd_k2, 2048, 288 + 144, 288 + 144, 72, 72));
      CHECK(!has_nonzero_alpha(hd_k2, 2048, 396 * 4, 0, 72 * 4, 72 * 4)); // Unbound X cleared at 4x

      std::vector<uint8_t> hd_k3(size_t(4096) * 2048 * 4, 0);
      CHECK(dwg2::prompt_packs::ApplyPromptAtlas(
          hd_k3, 4096, 2048, 3, dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, def_gp, 4));
      // Action slot Start {422,177,53,27} -> {1688,708,212,108} and static slot {986,0,26,28} -> {3944,0,104,112}.
      CHECK(has_nonzero_alpha(hd_k3, 4096, 422 * 4 + 106, 177 * 4 + 54, 53, 27));
      CHECK(has_nonzero_alpha(hd_k3, 4096, 986 * 4 + 52, 56, 26, 28));

      std::vector<uint8_t> hd_k4(size_t(4096) * 2048 * 4, 0);
      CHECK(dwg2::prompt_packs::ApplyPromptAtlas(
          hd_k4, 4096, 2048, 4, dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, def_gp, 4));
      // Shoulders {688,170,44,27} -> {2752,680,176,108} and {148,208,44,27} -> {592,832,176,108}.
      CHECK(has_nonzero_alpha(hd_k4, 4096, 688 * 4 + 88, 170 * 4 + 54, 44, 27));
      CHECK(has_nonzero_alpha(hd_k4, 4096, 148 * 4 + 88, 208 * 4 + 54, 44, 27));

      // Dimension/scale mismatch must reject cleanly.
      std::vector<uint8_t> bad_k2(size_t(512) * 256 * 4, 0);
      CHECK(!dwg2::prompt_packs::ApplyPromptAtlas(
          bad_k2, 512, 256, 2, dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, def_gp, 4));
      CHECK(!dwg2::prompt_packs::ApplyPromptAtlas(
          bad_k2, 512, 256, 2, dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, def_gp, 0));
    }
  }
#endif

  // Keyboard diagram BC3 encode and prompt-atlas stamping checks.
  dwg2::keyboard::Bindings kb_primary{};
  dwg2::keyboard::Bindings kb_alt{};
  kb_primary[0] = 'J';
  kb_primary[1] = 'K';
  kb_primary[2] = 'L';
  kb_primary[3] = VK_SPACE;
  kb_alt[0] = VK_RETURN;
  const auto bc3 = dwg2::keyboard::Bc3(dwg2::keyboard::Diagram(kb_primary, kb_alt), 512, 256);
  CHECK(bc3.size() == 131072);
  std::vector<uint8_t> atlas512(size_t(512) * 256 * 4, 0);
  CHECK(dwg2::keyboard::Prompts(atlas512, 512, 256, 2, kb_primary, kb_alt));
  std::vector<uint8_t> atlas1024(size_t(1024) * 512 * 4, 0);
  CHECK(!dwg2::keyboard::Prompts(atlas1024, 1024, 512, 2, kb_primary, kb_alt));
  CHECK(dwg2::keyboard::Prompts(atlas1024, 1024, 512, 3, kb_primary, kb_alt));
  CHECK(dwg2::keyboard::Prompts(atlas1024, 1024, 512, 4, kb_primary, kb_alt));

  // game_ui_assets: Xbox BC3 decode, G1TG0050 parsing, corrupt/missing fallback, ASCII font coords.
  {
    // 16-byte Xbox BC3 block (16-bit word swapped): a0=255, a1=0, alpha_idx=0, c0=0xF800 (red), c1=0x07E0, color_idx=0.
    const uint8_t bc3_blk[16] = {
        0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xF8, 0x00, 0x07, 0xE0, 0x00, 0x00, 0x00, 0x00,
    };
    std::vector<uint8_t> rgba;
    CHECK(!dwg2::ui_assets::DecodeXboxBc3ToRgba(nullptr, 16, 4, 4, rgba));
    CHECK(!dwg2::ui_assets::DecodeXboxBc3ToRgba(bc3_blk, 8, 4, 4, rgba));
    CHECK(dwg2::ui_assets::DecodeXboxBc3ToRgba(bc3_blk, sizeof(bc3_blk), 4, 4, rgba));
    CHECK(rgba.size() == 64);
    CHECK(rgba[0] == 255 && rgba[1] == 0 && rgba[2] == 0 && rgba[3] == 255);
    CHECK(rgba[60] == 255 && rgba[61] == 0 && rgba[62] == 0 && rgba[63] == 255);

    std::vector<uint8_t> g1t(28 + 4 + 8 + 16, 0);
    std::memcpy(g1t.data(), "G1TG0050", 8);
    auto put_be32 = [&](size_t off, uint32_t v) {
      g1t[off + 0] = uint8_t(v >> 24);
      g1t[off + 1] = uint8_t(v >> 16);
      g1t[off + 2] = uint8_t(v >> 8);
      g1t[off + 3] = uint8_t(v);
    };
    put_be32(8, uint32_t(g1t.size()));
    put_be32(12, 28);  // head
    put_be32(16, 1);   // n
    put_be32(28, 4);   // relative offset from head
    g1t[32 + 1] = 8;   // fmt = BC3
    g1t[32 + 2] = 0x22;  // 4x4
    std::memcpy(g1t.data() + 40, bc3_blk, 16);

    dwg2::ui_assets::Image parsed;
    CHECK(dwg2::ui_assets::ParseLinkdataG1t(g1t, 0, 0, parsed));
    CHECK(parsed.width == 4 && parsed.height == 4 && parsed.rgba.size() == 64);
    CHECK(parsed.rgba[0] == 255 && parsed.rgba[1] == 0 && parsed.rgba[2] == 0 && parsed.rgba[3] == 255);
    CHECK(!dwg2::ui_assets::ParseLinkdataG1t(g1t, 0, 1, parsed));
    g1t[0] = 'X';
    CHECK(!dwg2::ui_assets::ParseLinkdataG1t(g1t, 0, 0, parsed));

    // fmt == 0 (big-endian A8R8G8B8 -> RGBA8) parsing check.
    {
      std::vector<uint8_t> g1t_argb(28 + 4 + 8 + 4 * 4 * 4, 0);
      std::memcpy(g1t_argb.data(), "G1TG0050", 8);
      auto put_be = [&](size_t off, uint32_t v) {
        g1t_argb[off + 0] = uint8_t(v >> 24);
        g1t_argb[off + 1] = uint8_t(v >> 16);
        g1t_argb[off + 2] = uint8_t(v >> 8);
        g1t_argb[off + 3] = uint8_t(v);
      };
      put_be(8, uint32_t(g1t_argb.size()));
      put_be(12, 28);
      put_be(16, 1);
      put_be(28, 4);
      g1t_argb[32 + 1] = 0;    // fmt = A8R8G8B8 BE
      g1t_argb[32 + 2] = 0x22; // 4x4
      for (size_t i = 0; i < 16; ++i) {
        g1t_argb[40 + i * 4 + 0] = 0x80; // A
        g1t_argb[40 + i * 4 + 1] = 0x11; // R
        g1t_argb[40 + i * 4 + 2] = 0x22; // G
        g1t_argb[40 + i * 4 + 3] = 0x33; // B
      }
      dwg2::ui_assets::Image argb_img;
      CHECK(dwg2::ui_assets::ParseLinkdataG1t(g1t_argb, 0, 0, argb_img));
      CHECK(argb_img.width == 4 && argb_img.height == 4 && argb_img.rgba.size() == 64);
      CHECK(argb_img.rgba[0] == 0x11 && argb_img.rgba[1] == 0x22 &&
            argb_img.rgba[2] == 0x33 && argb_img.rgba[3] == 0x80);
    }

    const auto missing = std::filesystem::temp_directory_path() / L"dwg2_missing_linkdata_test.bns";
    std::error_code ec;
    std::filesystem::remove(missing, ec);
    const auto fb_missing = dwg2::ui_assets::LoadPack(missing);
    CHECK(!fb_missing.from_game_data);
    // The six optional Options controls use text and geometry if their images are absent.
    for (int t = 0; t <= dwg2::ui_assets::kTexWhite; ++t) {
      CHECK(fb_missing.textures[t].width > 0 && fb_missing.textures[t].height > 0);
      CHECK(!fb_missing.textures[t].rgba.empty());
    }
    for (int t = dwg2::ui_assets::kTexGaugeSlot; t < dwg2::ui_assets::kTexCount; ++t) {
      CHECK(fb_missing.textures[t].rgba.empty());
    }
    CHECK(fb_missing.ascii_glyphs[' '].valid && fb_missing.ascii_glyphs[' '].advance == 10);
    CHECK(fb_missing.ascii_glyphs['0'].valid && fb_missing.ascii_glyphs['0'].cell_x == 0 &&
          fb_missing.ascii_glyphs['0'].cell_y == 1 * 28);
    CHECK(fb_missing.ascii_glyphs['A'].valid && fb_missing.ascii_glyphs['A'].cell_x == 1 * 28 &&
          fb_missing.ascii_glyphs['A'].cell_y == 2 * 28);
    CHECK(fb_missing.ascii_glyphs['Z'].valid && fb_missing.ascii_glyphs['Z'].cell_x == 10 * 28 &&
          fb_missing.ascii_glyphs['Z'].cell_y == 3 * 28);
    CHECK(fb_missing.ascii_glyphs['a'].valid && fb_missing.ascii_glyphs['a'].cell_x == 1 * 28 &&
          fb_missing.ascii_glyphs['a'].cell_y == 4 * 28);
    CHECK(fb_missing.ascii_glyphs['['].valid && fb_missing.ascii_glyphs['['].cell_x == 11 * 28 &&
          fb_missing.ascii_glyphs['['].cell_y == 3 * 28);
    CHECK(fb_missing.ascii_glyphs['%'].valid && fb_missing.ascii_glyphs['%'].cell_x == 5 * 28 &&
          fb_missing.ascii_glyphs['%'].cell_y == 0);
    CHECK(fb_missing.ascii_glyphs['A'].advance >= 6 && fb_missing.ascii_glyphs['A'].advance <= 28);

    // UTF-8 decoding and Latin-1 / European accented glyph table checks.
    {
      const std::string_view sample = "éèäöüßñçàìœŒ¡¿";
      size_t idx = 0;
      const uint32_t expected_cps[] = {
          0x00E9u, 0x00E8u, 0x00E4u, 0x00F6u, 0x00FCu, 0x00DFu, 0x00F1u,
          0x00E7u, 0x00E0u, 0x00ECu, 0x0153u, 0x0152u, 0x00A1u, 0x00BFu};
      for (uint32_t exp : expected_cps) {
        const uint32_t cp = dwg2::ui_assets::NextUtf8Codepoint(sample, idx);
        CHECK(cp == exp);
        CHECK(fb_missing.HasGlyph(cp));
      }
      CHECK(idx == sample.size());
      CHECK(fb_missing.GlyphForCodepoint(0x00E9u).cell_x == 13 * 28 &&
            fb_missing.GlyphForCodepoint(0x00E9u).cell_y == 6 * 28);
      CHECK(fb_missing.GlyphForCodepoint(0x0153u).cell_x == 5 * 28 &&
            fb_missing.GlyphForCodepoint(0x0153u).cell_y == 7 * 28);
      CHECK(fb_missing.GlyphForCodepoint(0x00BFu).cell_x == 0 &&
            fb_missing.GlyphForCodepoint(0x00BFu).cell_y == 9 * 28);
    }

    const auto corrupt = std::filesystem::temp_directory_path() / L"dwg2_corrupt_linkdata_test.bns";
    {
      std::ofstream out(corrupt, std::ios::binary | std::ios::trunc);
      const char garbage[32] = "NOT_A_VALID_LINKDATA_FILE_00000";
      out.write(garbage, sizeof(garbage));
    }
    const auto fb_corrupt = dwg2::ui_assets::LoadPack(corrupt);
    std::filesystem::remove(corrupt, ec);
    CHECK(!fb_corrupt.from_game_data);
    CHECK(fb_corrupt.textures[dwg2::ui_assets::kTexFont].width == 512);
  }

  // input_config & player_control_settings: RecompMenu defaults, legacy migration, guest LT suppression.
  {
    const auto kb_def = dwg2::input::Defaults(0);
    const auto ps_def = dwg2::input::Defaults(1);
    const auto xb_def = dwg2::input::Defaults(2);
    CHECK(dwg2::input::RecompMenu == 25 && dwg2::input::Count == 26);
    CHECK((kb_def.bind[dwg2::input::RecompMenu] == dwg2::input::Binding{1, 112, 1, 0}));
    CHECK((ps_def.bind[dwg2::input::RecompMenu] == dwg2::input::Binding{3, 4, 1, 0}));
    CHECK((ps_def.alternate[dwg2::input::RecompMenu] == dwg2::input::Binding{2, 20, 1, 0}));
    CHECK((ps_def.bind[dwg2::input::Fullscreen] == dwg2::input::Binding{}));
    CHECK((xb_def.bind[dwg2::input::RecompMenu] == dwg2::input::Binding{3, 4, 1, 0}));
    CHECK((xb_def.bind[dwg2::input::Fullscreen] == dwg2::input::Binding{}));

    dwg2::input::Raw raw_lt{};
    raw_lt.axes[4] = 1.0f;
    const auto mapped_xb = dwg2::input::Map(xb_def, raw_lt);
    CHECK(mapped_xb.recomp_menu && mapped_xb.recomp_menu_level >= 0.65f);
    CHECK(mapped_xb.lt == 0);

    dwg2::input::Raw raw_tp{};
    raw_tp.buttons[20] = true;
    const auto mapped_ps = dwg2::input::Map(ps_def, raw_tp);
    CHECK(mapped_ps.recomp_menu && mapped_ps.buttons == 0);

    dwg2::settings::Document doc_legacy;
    CHECK(doc_legacy.Parse(
        "[controls.playstation]\n"
        "fullscreen = 3,4,1,0\n"
        "fullscreen.alternate = 2,20,1,0\n"
        "[controls.xbox]\n"
        "fullscreen = 3,4,1,0\n"));
    std::array<dwg2::input::Profile, 3> mig = {kb_def, ps_def, xb_def};
    CHECK(dwg2::input::LoadPlayerControls(doc_legacy, mig));
    CHECK((mig[1].bind[dwg2::input::RecompMenu] == dwg2::input::Binding{3, 4, 1, 0}));
    CHECK((mig[1].alternate[dwg2::input::RecompMenu] == dwg2::input::Binding{2, 20, 1, 0}));
    CHECK((mig[1].bind[dwg2::input::Fullscreen] == dwg2::input::Binding{}));
    CHECK((mig[1].alternate[dwg2::input::Fullscreen] == dwg2::input::Binding{}));
    CHECK((mig[2].bind[dwg2::input::RecompMenu] == dwg2::input::Binding{3, 4, 1, 0}));
    CHECK((mig[2].bind[dwg2::input::Fullscreen] == dwg2::input::Binding{}));

    dwg2::settings::Document doc_custom;
    CHECK(doc_custom.Parse(
        "[controls.playstation]\n"
        "fullscreen = 2,15,1,0\n"
        "[controls.xbox]\n"
        "fullscreen = 3,4,1,0\n"
        "recomp_menu = 2,8,1,0\n"));
    std::array<dwg2::input::Profile, 3> cust = {kb_def, ps_def, xb_def};
    CHECK(dwg2::input::LoadPlayerControls(doc_custom, cust));
    CHECK((cust[1].bind[dwg2::input::Fullscreen] == dwg2::input::Binding{2, 15, 1, 0}));
    CHECK((cust[2].bind[dwg2::input::Fullscreen] == dwg2::input::Binding{3, 4, 1, 0}));
    CHECK((cust[2].bind[dwg2::input::RecompMenu] == dwg2::input::Binding{2, 8, 1, 0}));

    // Camera inversion defaults (Left-Right=Reverse(1), Up-Down=Standard(0)), persistence, and -32768 clamp.
    CHECK(!dwg2::input::invert_camera_y.load() && dwg2::input::invert_camera_x.load());
    CHECK(dwg2::input::InvertAxis(-32768, true) == 32767);
    CHECK(dwg2::input::InvertAxis(32767, true) == -32767);
    CHECK(dwg2::input::InvertAxis(-12345, false) == -12345);
    bool inv_y_def = true, inv_x_def = false;
    CHECK(dwg2::input::LoadPlayerControls(doc_custom, cust, &inv_y_def, &inv_x_def));
    CHECK(!inv_y_def && inv_x_def);
    dwg2::settings::Document doc_cam;
    CHECK(doc_cam.Parse("[controls]\ncamera_invert_y = 1\ncamera_invert_x = 0\n"));
    CHECK(dwg2::input::LoadPlayerControls(doc_cam, cust, &inv_y_def, &inv_x_def));
    CHECK(inv_y_def && !inv_x_def);
    dwg2::settings::Document doc_bad_cam;
    CHECK(doc_bad_cam.Parse("[controls]\ncamera_invert_x = 2\n"));
    CHECK(!dwg2::input::LoadPlayerControls(doc_bad_cam, cust, &inv_y_def, &inv_x_def));
    struct TestPad { unsigned short buttons=0; unsigned char left_trigger=0,right_trigger=0; short thumb_lx=0,thumb_ly=0,thumb_rx=0,thumb_ry=0; };
    dwg2::input::Output cam_out{};
    cam_out.rx = 12345; cam_out.ry = -20000;
    TestPad pad_rev_x{};
    dwg2::input::Write(cam_out, pad_rev_x, true, false);
    CHECK(pad_rev_x.thumb_rx == -12345 && pad_rev_x.thumb_ry == -20000);
    TestPad pad_rev_y{};
    dwg2::input::Write(cam_out, pad_rev_y, false, true);
    CHECK(pad_rev_y.thumb_rx == 12345 && pad_rev_y.thumb_ry == 20000);
  }

  // Recomp Menu tab navigation, actions, confirmation, controls, and mouse hit-testing.
  {
    using dwg2::recomp_menu::MainTab;
    using dwg2::recomp_menu::MenuCue;
    const std::array<dwg2::input::Profile, 3> saved_profiles = {
        dwg2::input::Get(0), dwg2::input::Get(1), dwg2::input::Get(2)};
    bool m_paused = false, m_full = false, m_hd_textures = false, m_hd_pack_avail = false,
         m_fps_cnt = false, m_vsync = false, m_turbo = false, m_recip = false,
         m_autosave = true, m_quit = false, m_jp_avail = false, m_alt_fmv_extracted = false,
         m_extract_should_fail = false, m_jp_game_avail = false, m_en_game_avail = true;
    int m_res = 1, m_fov = 0, m_fps = 60, m_prompts = 0, m_base_region = 0, m_voice = 0,
        m_fmv = 0, m_lang = 1, m_save_calls = 0, m_restarts = 0, m_voice_restarts = 0,
        m_fmv_live_calls = 0, m_fmv_extract_calls = 0, m_lang_restarts = 0,
        m_update_checks = 0, m_hd_set_calls = 0, m_hd_dl_calls = 0, m_turbo_set_calls = 0,
        m_recip_set_calls = 0, m_autosave_set_calls = 0, m_reset_calls = 0;
    std::string m_extract_toast_override;
    std::vector<MenuCue> cues;

    dwg2::recomp_menu::Actions act{};
    act.restart = [&]() -> std::string { ++m_restarts; return "Restart unavailable."; };
    act.reset_defaults = [&]() -> std::string { ++m_reset_calls; return "Defaults applied."; };
    act.check_updates = [&]() -> std::string { ++m_update_checks; return "Checking for updates..."; };
    act.play_cue = [&](MenuCue cue) { cues.push_back(cue); };
    act.toggle_pause = [&]() -> std::string { m_paused = !m_paused; return {}; };
    act.quit_game = [&]() { m_quit = true; };
    act.set_fullscreen = [&](bool v) -> std::string { m_full = v; return {}; };
    act.set_resolution = [&](int r) -> std::string { m_res = r; return {}; };
    act.set_fov = [&](int f) -> std::string { m_fov = f; return {}; };
    act.set_hd_textures = [&](bool v) -> std::string {
      ++m_hd_set_calls;
      m_hd_textures = v;
      return {};
    };
    act.download_and_enable_hd_textures = [&]() -> std::string {
      ++m_hd_dl_calls;
      m_hd_pack_avail = true;
      m_hd_textures = true;
      return dwg2::recomp_menu::l10n::Get(m_lang).toast_hd_download_ok;
    };
    act.set_fps = [&](int f) -> std::string { m_fps = f; return {}; };
    act.set_fps_counter = [&](bool v) -> std::string { m_fps_cnt = v; return {}; };
    act.set_vsync = [&](bool v) -> std::string { m_vsync = v; return {}; };
    act.set_turbo = [&](bool v) -> std::string { ++m_turbo_set_calls; m_turbo = v; return {}; };
    act.set_reciprocal_friendship = [&](bool v) -> std::string {
      ++m_recip_set_calls;
      m_recip = v;
      return {};
    };
    act.set_autosave = [&](bool v) -> std::string {
      ++m_autosave_set_calls;
      m_autosave = v;
      return {};
    };
    act.set_prompts = [&](int p) -> std::string { m_prompts = p; return {}; };
    act.apply_voice_language = [&](int v) -> std::string {
      m_voice = v;
      ++m_voice_restarts;
      return {};
    };
    act.set_fmv_language = [&](int f) -> std::string {
      m_fmv = f;
      ++m_fmv_live_calls;
      return {};
    };
    act.extract_and_apply_fmv = [&](int f) -> std::string {
      ++m_fmv_extract_calls;
      if (!m_extract_toast_override.empty()) return m_extract_toast_override;
      if (m_extract_should_fail) {
        return dwg2::recomp_menu::l10n::Get(m_lang).toast_fmv_extract_err;
      }
      m_alt_fmv_extracted = true;
      m_fmv = f;
      return dwg2::recomp_menu::l10n::Get(m_lang).toast_fmv_extract_ok;
    };
    act.apply_language = [&](int lang) -> std::string {
      m_lang = lang;
      ++m_lang_restarts;
      return {};
    };
    act.save_controls = [&](const std::array<dwg2::input::Profile, 3>&, bool, bool) -> std::string {
      ++m_save_calls;
      return {};
    };
    act.is_paused = [&]() { return m_paused; };
    act.is_fullscreen = [&]() { return m_full; };
    act.resolution = [&]() { return m_res; };
    act.fov = [&]() { return m_fov; };
    act.hd_textures = [&]() { return m_hd_textures; };
    act.hd_pack_available = [&]() { return m_hd_pack_avail; };
    act.fps = [&]() { return m_fps; };
    act.fps_counter = [&]() { return m_fps_cnt; };
    act.vsync = [&]() { return m_vsync; };
    act.turbo = [&]() { return m_turbo; };
    act.reciprocal_friendship = [&]() { return m_recip; };
    act.autosave = [&]() { return m_autosave; };
    act.prompt_choice = [&]() { return m_prompts; };
    act.base_region = [&]() { return m_base_region; };
    act.voice_language = [&]() { return m_voice; };
    act.jp_voices_available = [&]() { return m_jp_avail; };
    act.alt_voice_available = [&]() { return m_jp_avail; };
    act.fmv_language = [&]() { return m_fmv; };
    act.alt_fmv_extracted = [&]() { return m_alt_fmv_extracted; };
    act.language = [&]() { return m_lang; };
    act.jp_game_available = [&]() { return m_jp_game_avail; };
    act.en_game_available = [&]() { return m_en_game_avail; };

    CHECK(dwg2::recomp_menu::kMainItemCount == 27);
    struct TestAwards {
      struct Item { uint32_t id; std::string label, description, unachieved_description; int gamerscore; };
      std::vector<Item> loaded_achievements() const {
        std::vector<Item> items;
        for (unsigned i = 1; i <= 30; ++i)
          items.push_back({i, std::to_string(i), "Earned", "Keep\ngoing", 10});
        return items;
      }
      bool IsAchievementUnlocked(unsigned id) const { return id == 2 || id == 7 || id == 9; }
      uint64_t GetAchievementUnlockTime(unsigned id) const { return id == 2 ? 100 : 200; }
    } awards;
    act.achievements = [&](int, bool recent) {
      return std::make_shared<dwg2::recomp_menu::AchievementList>(
          dwg2::recomp_menu::ReadAchievements(awards, recent));
    };
    {
      using namespace dwg2::recomp_menu;
      for (bool jp : {false, true}) {
        auto& a = jp ? dwg2::addrs::kJapaneseGoals : dwg2::addrs::kWesternGoals;
        auto read = [&](uint32_t address, size_t size) {
          std::vector<uint8_t> b(size);
          if (address == a.counts) {
            b[3]=40; b[11]=66; b[26]=1; b[27]=127;
          } else if (address == a.official) b[6]=4;
          else if (address == a.missions) { b[0]=4; b[32*84+83]=4; }
          else if (address == a.totals) { b[2]=1; b[3]=3; b[2883]=150; }
          else if (address == a.pilots) { b[34]=1; b[35]=21; b[63]=3; }
          else if (address == a.suits) b[39]=129;
          else if (address == a.gallery) { b[1]=3; b[16]=1; b[2]=255; }
          return b;
        };
        auto goals = SampleGoals(jp ? 0x4E4D07FB : 0x4E4D0800, read);
        CHECK(goals[2].current == 1 && goals[2].target == 6);
        CHECK(goals[7].current == 1 && goals[8].current == 1);
        CHECK(goals[10].current == 22 && goals[11].current == 259);
        CHECK(goals[13].current == 100 && goals[14].current == 150);
        CHECK(goals[15].current == 1 && !goals[16].target);
        CHECK(goals[19].current == 2 && goals[22].current == 1 && goals[23].current == 1);
        CHECK(goals[25].target == (jp ? 40 : 0));
        CHECK(!SampleGoals(0,read)[2].target);
        const auto all = ReadAchievements(awards, false, goals);
        CHECK(all.size() == 30 && all[10].progress == 259 && !all[10].unlocked);
        CHECK(all[0].description == "Keep going" && !all[0].unlocked);
        CHECK(all[1].description == "Earned" && all[1].unlocked);
      }
    }
    dwg2::recomp_menu::SetOpen(false);
    CHECK(!dwg2::recomp_menu::IsOpen());
    dwg2::recomp_menu::Toggle(false);
    CHECK(dwg2::recomp_menu::IsOpen());
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kDisplay);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);

    uint64_t now = 100;
    auto kb_tap = [&](int vk) {
      dwg2::input::Raw r{};
      r.keys[vk] = true;
      dwg2::recomp_menu::HandleKeyboard(r, now, act);
      now += 20;
      dwg2::recomp_menu::HandleKeyboard(dwg2::input::Raw{}, now, act);
      now += 20;
    };
    auto gp_btn = [&](int button) {
      dwg2::input::Raw raw{};
      raw.buttons[button] = true;
      dwg2::recomp_menu::HandleGamepad(raw, 2, now, act);
      now += 20;
      dwg2::recomp_menu::HandleGamepad({}, 2, now, act);
      now += 20;
    };
    auto kb_focus = [&](int item, int direction = 40) {
      for (int n = 0; n < dwg2::recomp_menu::kMainItemCount; ++n) {
        if (dwg2::recomp_menu::Snapshot(act).focus == item) break;
        kb_tap(direction);
      }
      return dwg2::recomp_menu::Snapshot(act).focus == item;
    };

    kb_tap(13);  // Pause/Resume on left col (0)
    CHECK(m_paused && dwg2::recomp_menu::Snapshot(act).paused);
    CHECK(cues == std::vector{MenuCue::kConfirm});
    kb_tap(13);
    CHECK(!m_paused && dwg2::recomp_menu::IsOpen());
    kb_tap(39);  // Pause -> Restart (middle col 1)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kRestart);
    CHECK(cues.back() == MenuCue::kMove);
    kb_tap(13);
    auto restart = dwg2::recomp_menu::Snapshot(act);
    CHECK(restart.view == dwg2::recomp_menu::View::kConfirmRestart && !restart.confirm_quit_yes);
    kb_tap(13);
    CHECK(m_restarts == 0 && dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    CHECK(cues.back() == MenuCue::kBack);
    kb_tap(13);
    kb_tap(27);
    CHECK(m_restarts == 0 && dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kRestart);
    kb_tap(13);
    kb_tap(37);
    kb_tap(13);
    CHECK(m_restarts == 1 && dwg2::recomp_menu::IsOpen());
    CHECK(dwg2::recomp_menu::Snapshot(act).toast == "Restart unavailable.");
    // Row-1 left/right wrap + up/down row navigation (Pause | Restart | Quit Game).
    kb_tap(39);  // Restart -> Quit Game
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kQuitGame);
    kb_tap(39);  // Quit Game -> Pause (wrap right)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    kb_tap(37);
    CHECK(dwg2::recomp_menu::Snapshot(act).tabs_focused);
    gp_btn(11);  // Up wraps to Achievements.
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kAchievements);
    gp_btn(14);
    CHECK(!dwg2::recomp_menu::Snapshot(act).tabs_focused);
    kb_tap(39);
    auto by_time = dwg2::recomp_menu::Snapshot(act);
    CHECK(by_time.achievement_recent && by_time.achievements->size() == 30);
    CHECK(by_time.achievements->at(0).name == "7" && by_time.achievements->at(1).name == "9");
    CHECK(by_time.achievements->at(2).name == "2" && by_time.achievements->at(3).name == "1");
    kb_tap(37); // Left adjusts sorting rather than changing focus.
    CHECK(!dwg2::recomp_menu::Snapshot(act).tabs_focused);
    CHECK(dwg2::recomp_menu::Snapshot(act).achievements->front().name == "1");
    for (int i=0; i<30; ++i) gp_btn(12);
    CHECK(dwg2::recomp_menu::Snapshot(act).achievement_cursor == 29);
    CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == 24);
    gp_btn(13);
    gp_btn(12);
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kDisplay);
    gp_btn(0);
    CHECK(!dwg2::recomp_menu::Snapshot(act).tabs_focused && !m_paused);
    kb_tap(39);
    kb_tap(39);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kQuitGame);
    kb_tap(37);  // Quit Game -> Restart
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kRestart);
    kb_tap(37);  // Restart -> Pause
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    kb_tap(40);  // Pause -> Fullscreen (row 2)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kFullscreen);
    kb_tap(38);  // Fullscreen -> Pause
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    kb_tap(39);
    kb_tap(39);  // Pause -> Restart -> Quit Game
    kb_tap(38);  // Quit Game -> Reset Defaults (footer)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kResetDefaults);
    kb_tap(37);  // Reset Defaults -> Check for Updates
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kCheckUpdates);
    kb_tap(13);
    CHECK(m_update_checks == 1 && dwg2::recomp_menu::Snapshot(act).toast == "Checking for updates...");
    kb_tap(40);  // Check for Updates -> Pause (wrap down)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    kb_tap(40);  // Pause -> Fullscreen
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kFullscreen);
    kb_tap(38);  // Fullscreen -> Pause
    kb_tap(39);  // Pause -> Restart
    kb_tap(38);  // Restart -> Reset Defaults
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kResetDefaults);
    kb_tap(13);
    const auto reset = dwg2::recomp_menu::Snapshot(act);
    CHECK(reset.view == dwg2::recomp_menu::View::kConfirmResetDefaults && !reset.confirm_quit_yes);
    kb_tap(9);
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kDisplay);
    kb_tap(13);
    CHECK(m_reset_calls == 0 && dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    kb_tap(13);
    kb_tap(27);
    CHECK(m_reset_calls == 0 && dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kResetDefaults);
    kb_tap(13);
    kb_tap(37);
    kb_tap(13);
    CHECK(m_reset_calls == 1 && dwg2::recomp_menu::Snapshot(act).toast == "Defaults applied.");
    CHECK(cues.back() == MenuCue::kConfirm);
    kb_tap(40);

    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    kb_tap(40);
    for (const int item : dwg2::recomp_menu::kDisplayItems) {
      CHECK(dwg2::recomp_menu::Snapshot(act).focus == item);
      kb_tap(40);
    }
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kResetDefaults);
    kb_tap(40);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);

    // Resolution, FOV, FPS, FPS Counter, VSync, Prompts actions.
    CHECK(kb_focus(dwg2::recomp_menu::kResolution));
    kb_tap(39);  // Right -> 2
    CHECK(m_res == 2);
    kb_tap(39);  // Right -> 3
    CHECK(m_res == 3);
    kb_tap(40);  // FOV
    kb_tap(39);  // +5%
    CHECK(m_fov == 5);
    kb_tap(40);  // HD 2D Textures
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kHdTextures);
    // Pack missing: selecting On opens View::kConfirmHdDownload; No/Esc return to kMain; Yes downloads & enables.
    for (int lang : dwg2::recomp_menu::kLanguageOrder) {
      const std::string_view body(dwg2::recomp_menu::l10n::Get(lang).hd_download_body);
      CHECK(body.find("720p") != std::string_view::npos);
      CHECK(body.find("1440p") != std::string_view::npos);
      CHECK(body.find("4K") != std::string_view::npos);
      CHECK(body.find("1080p") == std::string_view::npos);
      CHECK(body.find("1.3") != std::string_view::npos);
    }
    CHECK(!m_hd_pack_avail && !m_hd_textures);
    kb_tap(13);  // Enter while Off & missing -> kConfirmHdDownload (default No)
    {
      const auto hs = dwg2::recomp_menu::Snapshot(act);
      CHECK(hs.view == dwg2::recomp_menu::View::kConfirmHdDownload && !hs.confirm_quit_yes);
    }
    kb_tap(13);  // No -> back to kMain without downloading
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    CHECK(m_hd_dl_calls == 0 && !m_hd_textures);
    kb_tap(37);  // Left -> kConfirmHdDownload
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmHdDownload);
    kb_tap(27);  // Esc -> back to kMain
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    CHECK(m_hd_dl_calls == 0 && !m_hd_textures);
    kb_tap(37);  // Left -> kConfirmHdDownload
    kb_tap(37);  // Left -> Yes
    CHECK(dwg2::recomp_menu::Snapshot(act).confirm_quit_yes);
    kb_tap(13);  // Confirm Yes -> download_and_enable_hd_textures
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(m_hd_dl_calls == 1 && m_hd_pack_avail && m_hd_textures);
    // Pack installed: toggling On -> Off -> On -> Off invokes set_hd_textures immediately with no modal.
    {
      const int calls0 = m_hd_set_calls;
      kb_tap(13);  // On -> Off
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
      CHECK(!m_hd_textures && m_hd_set_calls == calls0 + 1);
      kb_tap(39);  // Right while Off -> no-op
      CHECK(!m_hd_textures && m_hd_set_calls == calls0 + 1);
      kb_tap(13);  // Off -> On
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
      CHECK(m_hd_textures && m_hd_set_calls == calls0 + 2);
      kb_tap(37);  // Left while On -> no-op
      CHECK(m_hd_textures && m_hd_set_calls == calls0 + 2);
      kb_tap(39);  // Right -> Off
      CHECK(!m_hd_textures && m_hd_set_calls == calls0 + 3);
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    }
    // Japan base region (base_region=1) supports the HD 2D download confirmation & toggle identically.
    {
      const int prev_base = m_base_region;
      const int dl0 = m_hd_dl_calls, set0 = m_hd_set_calls;
      m_base_region = 1;
      m_hd_pack_avail = false;
      m_hd_textures = false;
      kb_tap(13);  // Enter while Off & missing -> kConfirmHdDownload
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmHdDownload);
      kb_tap(37);  // Left -> Yes
      kb_tap(13);  // Confirm -> download_and_enable_hd_textures
      CHECK(m_hd_dl_calls == dl0 + 1 && m_hd_pack_avail && m_hd_textures);
      kb_tap(13);  // Toggle Off
      CHECK(!m_hd_textures && m_hd_set_calls == set0 + 1);
      m_base_region = prev_base;
      m_hd_pack_avail = false;
      m_hd_textures = false;
    }
    kb_tap(40);  // FPS
    kb_tap(13);  // 60 -> 120
    CHECK(m_fps == 120);
    kb_tap(13);  // 120 -> 0
    CHECK(m_fps == 0);
    kb_tap(40);  // FPS Counter
    kb_tap(13);
    CHECK(m_fps_cnt);
    kb_tap(40);  // VSync
    kb_tap(13);
    CHECK(m_vsync);
    kb_tap(9);  // Display -> General with keyboard Tab.
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kGeneral);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kTurbo);
    CHECK(cues.back() == MenuCue::kMove);
    gp_btn(9);  // General -> Display with LB, restoring the remembered row.
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kDisplay);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kVsync);
    gp_btn(10); // Display -> General with RB.
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kGeneral);
    // R2/RT must switch just once per press, even when held past the repeat delay.
    for (int family : {1, 2}) {
      const auto count = cues.size();
      dwg2::input::Raw rt{};
      rt.axes[5] = 0.3f;
      dwg2::recomp_menu::HandleGamepad(rt, family, now += 20, act);
      CHECK(cues.size() == count);
      rt.axes[5] = 1.0f;
      dwg2::recomp_menu::HandleGamepad(rt, family, now += 20, act);
      dwg2::recomp_menu::HandleGamepad(rt, family, now += 500, act);
      CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kControls);
      CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kButtonPrompts);
      CHECK(cues.size() == count + 1 && cues.back() == MenuCue::kMove);
      dwg2::recomp_menu::HandleGamepad({}, family, now += 20, act);
      dwg2::recomp_menu::HandleGamepad(rt, family, now += 20, act);
      CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kAchievements);
      CHECK(dwg2::recomp_menu::Snapshot(act).achievement_cursor == 29);
      CHECK(cues.size() == count + 2 && cues.back() == MenuCue::kMove);
      dwg2::recomp_menu::HandleGamepad({}, family, now += 20, act);
      dwg2::recomp_menu::HandleGamepad(rt, family, now += 20, act);
      CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kDisplay);
      CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kVsync);
      CHECK(cues.size() == count + 3 && cues.back() == MenuCue::kMove);
      dwg2::recomp_menu::HandleGamepad({}, family, now += 20, act);
      dwg2::recomp_menu::HandleGamepad(rt, family, now += 20, act);
      dwg2::recomp_menu::HandleGamepad({}, family, now += 20, act);
      CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kGeneral);
      CHECK(cues.size() == count + 4);
    }
    for (const int item : dwg2::recomp_menu::kGeneralItems) {
      CHECK(dwg2::recomp_menu::Snapshot(act).focus == item);
      kb_tap(40);
    }
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kResetDefaults);
    CHECK(kb_focus(dwg2::recomp_menu::kTurbo));
    // Turbo Mode: keyboard, no-op repeat guard, gamepad, stick snapback and cross-source dedup.
    CHECK(!m_turbo && m_turbo_set_calls == 0);
    kb_tap(13);  // false -> true
    CHECK(m_turbo && dwg2::recomp_menu::Snapshot(act).turbo && m_turbo_set_calls == 1);
    kb_tap(13);  // true -> false
    CHECK(!m_turbo && !dwg2::recomp_menu::Snapshot(act).turbo && m_turbo_set_calls == 2);
    kb_tap(37);  // Left -> On
    CHECK(m_turbo && m_turbo_set_calls == 3);
    const size_t saved_cue_count = cues.size();
    kb_tap(37);  // Left again -> no-op
    CHECK(m_turbo && m_turbo_set_calls == 3);
    CHECK(cues.size() == saved_cue_count);
    kb_tap(39);  // Right -> Off
    CHECK(!m_turbo && m_turbo_set_calls == 4);
    kb_tap(39);  // Right again -> no-op
    CHECK(!m_turbo && m_turbo_set_calls == 4);
    {
      gp_btn(0);  // Gamepad A: false -> true
      CHECK(m_turbo && m_turbo_set_calls == 5);
      gp_btn(0);  // Gamepad A: true -> false
      CHECK(!m_turbo && m_turbo_set_calls == 6);
      gp_btn(13); // D-pad Left -> On
      CHECK(m_turbo && m_turbo_set_calls == 7);
      gp_btn(14); // D-pad Right -> Off
      CHECK(!m_turbo && m_turbo_set_calls == 8);
      gp_btn(13); // D-pad Left -> On for stick Right + snapback test
      CHECK(m_turbo && m_turbo_set_calls == 9);
      dwg2::input::Raw st{};
      st.axes[0] = 0.9f;  // Flick Left Stick right -> Off
      dwg2::recomp_menu::HandleGamepad(st, 2, now, act);
      CHECK(!m_turbo && m_turbo_set_calls == 10);
      now += 20;
      dwg2::recomp_menu::HandleGamepad(dwg2::input::Raw{}, 2, now, act);  // Release
      now += 80;
      st.axes[0] = -0.8f;   // Snapback left within 150ms must NOT flip Turbo back On
      dwg2::recomp_menu::HandleGamepad(st, 2, now, act);
      CHECK(!m_turbo && m_turbo_set_calls == 10);
      dwg2::recomp_menu::HandleGamepad(dwg2::input::Raw{}, 2, now + 10, act);
      now += 200;
      dwg2::recomp_menu::HandleGamepad(st, 2, now, act);  // Deliberate stick left after 200ms -> On
      CHECK(m_turbo && m_turbo_set_calls == 11);
      dwg2::recomp_menu::HandleGamepad(dwg2::input::Raw{}, 2, now + 10, act);
      now += 100;
      // Cross-source Enter + A within 20ms must toggle Turbo ONCE (true -> false).
      {
        dwg2::input::Raw kr{}, gr{};
        kr.keys[13] = true;
        gr.buttons[0] = true;
        dwg2::recomp_menu::HandleKeyboard(kr, now, act);
        dwg2::recomp_menu::HandleGamepad(gr, 2, now + 8, act);
        dwg2::recomp_menu::HandleKeyboard(dwg2::input::Raw{}, now + 20, act);
        dwg2::recomp_menu::HandleGamepad(dwg2::input::Raw{}, 2, now + 20, act);
        now += 120;
        CHECK(!m_turbo && m_turbo_set_calls == 12);
      }
      // Re-enable Turbo via Left for Button Prompts step next.
      kb_tap(37);
      CHECK(m_turbo && m_turbo_set_calls == 13);
    }
    {
      const auto tmp_ini = std::filesystem::temp_directory_path() / L"dwg2_turbo_settings_test.ini";
      std::error_code ec;
      std::filesystem::remove(tmp_ini, ec);
      {
        std::ofstream out(tmp_ini, std::ios::binary | std::ios::trunc);
        out << "[video]\nfps_counter = 0\nturbo = 1\n[prompts]\nstyle = 0\n";
      }
      for (int expected : {0, 1, 0}) {
        CHECK(dwg2::settings::Update(tmp_ini, {{"video/turbo", std::to_string(expected)}}));
        dwg2::settings::Document doc;
        CHECK(dwg2::settings::Read(tmp_ini, doc));
        CHECK(dwg2::settings::Integer(doc, "video", "turbo", -1, 0, 1) == expected);
      }
      std::filesystem::remove(tmp_ini, ec);
    }
    kb_tap(40);  // Reciprocal Friendship (below Turbo Mode)
    CHECK(!m_recip && m_recip_set_calls == 0);
    CHECK(!dwg2::recomp_menu::Snapshot(act).reciprocal_friendship);
    kb_tap(13);  // false -> true
    CHECK(m_recip && dwg2::recomp_menu::Snapshot(act).reciprocal_friendship && m_recip_set_calls == 1);
    kb_tap(37);  // Left while already On -> no-op
    CHECK(m_recip && m_recip_set_calls == 1);
    kb_tap(39);  // Right -> Off
    CHECK(!m_recip && m_recip_set_calls == 2);
    kb_tap(39);  // Right while already Off -> no-op
    CHECK(!m_recip && m_recip_set_calls == 2);
    {
      const auto tmp_ini =
          std::filesystem::temp_directory_path() / L"dwg2_recip_settings_test.ini";
      std::error_code ec;
      std::filesystem::remove(tmp_ini, ec);
      {
        std::ofstream out(tmp_ini, std::ios::binary | std::ios::trunc);
        out << "[general]\nlanguage = 1\nreciprocal_friendship = 0\n";
      }
      for (int expected : {1, 0, 1, 0}) {
        CHECK(dwg2::settings::Update(
            tmp_ini, {{"general/reciprocal_friendship", std::to_string(expected)}}));
        dwg2::settings::Document doc;
        CHECK(dwg2::settings::Read(tmp_ini, doc));
        CHECK(dwg2::settings::Integer(doc, "general", "reciprocal_friendship", -1, 0, 1) ==
              expected);
      }
      std::filesystem::remove(tmp_ini, ec);
    }
    kb_tap(40);  // Autosave (below Reciprocal Friendship)
    CHECK(m_autosave && m_autosave_set_calls == 0);
    CHECK(dwg2::recomp_menu::Snapshot(act).autosave);
    kb_tap(13);  // true -> false
    CHECK(!m_autosave && !dwg2::recomp_menu::Snapshot(act).autosave && m_autosave_set_calls == 1);
    kb_tap(39);  // Right while already Off -> no-op
    CHECK(!m_autosave && m_autosave_set_calls == 1);
    kb_tap(37);  // Left -> On
    CHECK(m_autosave && dwg2::recomp_menu::Snapshot(act).autosave && m_autosave_set_calls == 2);
    kb_tap(37);  // Left while already On -> no-op
    CHECK(m_autosave && m_autosave_set_calls == 2);
    {
      const auto tmp_ini =
          std::filesystem::temp_directory_path() / L"dwg2_autosave_settings_test.ini";
      std::error_code ec;
      std::filesystem::remove(tmp_ini, ec);
      {
        std::ofstream out(tmp_ini, std::ios::binary | std::ios::trunc);
        out << "[general]\nlanguage = 1\nautosave = 1\n";
      }
      for (int expected : {0, 1, 0, 1}) {
        CHECK(dwg2::settings::Update(tmp_ini, {{"general/autosave", std::to_string(expected)}}));
        dwg2::settings::Document doc;
        CHECK(dwg2::settings::Read(tmp_ini, doc));
        CHECK(dwg2::settings::Integer(doc, "general", "autosave", -1, 0, 1) == expected);
      }
      std::filesystem::remove(tmp_ini, ec);
    }
    // Voice Language selector: when alt voices are unavailable, keeps base region + shows missing
    // ISO toast with no restart popup; when available, cycles 0<->1 and opens Restart Required.
    CHECK(kb_focus(dwg2::recomp_menu::kVoiceLanguage));
    CHECK(dwg2::recomp_menu::Snapshot(act, now).pending_voice_language == 0);
    kb_tap(39);  // Right while !m_jp_avail -> stays English, sets missing-JP toast, stays in kMain
    {
      const auto vs = dwg2::recomp_menu::Snapshot(act, now);
      CHECK(vs.view == dwg2::recomp_menu::View::kMain);
      CHECK(vs.pending_voice_language == 0 && m_voice == 0 && m_voice_restarts == 0);
      CHECK(vs.toast == "JP voices missing: JP ISO required");
      CHECK(vs.toast == dwg2::recomp_menu::l10n::Get(1).toast_jp_voices_missing);
    }
    kb_tap(13);  // Confirm while !m_jp_avail -> stays in kMain
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(m_voice_restarts == 0);

    m_jp_avail = true;
    kb_tap(13);  // Unchanged (0 == 0) -> stays in kMain
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    kb_tap(39);  // 0 -> 1 (Japanese) without restarting
    CHECK(dwg2::recomp_menu::Snapshot(act, now).pending_voice_language == 1);
    CHECK(m_voice == 0 && m_voice_restarts == 0);
    kb_tap(13);  // Confirm -> Restart Required modal (default No)
    {
      const auto vs = dwg2::recomp_menu::Snapshot(act, now);
      CHECK(vs.view == dwg2::recomp_menu::View::kConfirmVoiceRestart && !vs.confirm_quit_yes);
    }
    kb_tap(13);  // Confirm No -> returns to kMain, reverts pending_voice_language
    CHECK(m_voice_restarts == 0 && m_voice == 0);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).pending_voice_language == 0);
    kb_tap(39);  // 0 -> 1
    kb_tap(13);  // Open modal
    kb_tap(27);  // Esc -> cancels & reverts
    CHECK(m_voice_restarts == 0 && dwg2::recomp_menu::Snapshot(act, now).pending_voice_language == 0);
    kb_tap(39);  // 0 -> 1
    kb_tap(13);  // Open modal
    kb_tap(37);  // Left -> Yes
    CHECK(dwg2::recomp_menu::Snapshot(act, now).confirm_quit_yes);
    kb_tap(13);  // Confirm Yes -> applies voice 1 & triggers restart
    CHECK(m_voice == 1 && m_voice_restarts == 1);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    m_voice = 0;

    // FMV Language selector (directly below Voice Language, above Language):
    // EN base, !m_alt_fmv_extracted -> switching to JP opens kConfirmFmvExtract (default No).
    kb_tap(40);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).focus == dwg2::recomp_menu::kFmvLanguage);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).pending_fmv_language == 0);
    kb_tap(39);  // Right -> opens JP FMV extraction warning popup (default No)
    {
      const auto fs = dwg2::recomp_menu::Snapshot(act, now);
      CHECK(fs.view == dwg2::recomp_menu::View::kConfirmFmvExtract && !fs.confirm_quit_yes);
      CHECK(fs.pending_fmv_language == 1);
    }
    kb_tap(13);  // Confirm No -> returns to kMain, reverts pending_fmv_language
    {
      const auto fs = dwg2::recomp_menu::Snapshot(act, now);
      CHECK(fs.view == dwg2::recomp_menu::View::kMain && fs.focus == dwg2::recomp_menu::kFmvLanguage);
      CHECK(fs.pending_fmv_language == 0 && m_fmv == 0 && m_fmv_extract_calls == 0);
    }
    kb_tap(13);  // Enter while !m_alt_fmv_extracted -> opens extraction popup
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kConfirmFmvExtract);
    kb_tap(27);  // Esc -> cancels & reverts
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).pending_fmv_language == 0);
    // Missing JP ISO error reverts FMV language and shows JP ISO missing toast.
    m_extract_toast_override = dwg2::recomp_menu::l10n::Get(1).toast_fmv_jp_iso_missing;
    kb_tap(39);  // Open popup
    kb_tap(37);  // Left -> Yes
    CHECK(dwg2::recomp_menu::Snapshot(act, now).confirm_quit_yes);
    kb_tap(13);  // Confirm Yes -> attempts extraction, reports missing JP ISO
    {
      const auto fs = dwg2::recomp_menu::Snapshot(act, now);
      CHECK(fs.view == dwg2::recomp_menu::View::kMain && m_fmv_extract_calls == 1);
      CHECK(m_fmv == 0 && fs.pending_fmv_language == 0);
      CHECK(fs.toast == dwg2::recomp_menu::l10n::Get(1).toast_fmv_jp_iso_missing);
    }
    m_extract_toast_override.clear();
    // Successful extraction enables alt FMVs; subsequent toggles switch live with no popup!
    kb_tap(39);
    kb_tap(37);
    kb_tap(13);
    CHECK(m_fmv_extract_calls == 2 && m_alt_fmv_extracted && m_fmv == 1);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).pending_fmv_language == 1);
    kb_tap(37);  // 1 -> 0 live (back to base_region)
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(m_fmv == 0 && m_fmv_live_calls == 1);
    kb_tap(39);  // 0 -> 1 live (already extracted!)
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(m_fmv == 1 && m_fmv_live_calls == 2);
    kb_tap(13);  // Enter toggles 1 -> 0 live
    CHECK(m_fmv == 0 && m_fmv_live_calls == 3);

    // JP-base reverse flow: default voice/FMV is 1 (JP), missing USA ISO shows USA toasts/popup,
    // and toggling when alt EN FMVs are extracted switches 1<->0 live!
    m_base_region = 1;
    m_voice = 1;
    m_fmv = 1;
    m_jp_avail = false;
    m_alt_fmv_extracted = false;
    kb_tap(38);  // Back up to kVoiceLanguage
    kb_tap(37);  // Attempt switch while !alt_voice_available -> stays JP, shows USA ISO missing toast
    {
      const auto vs = dwg2::recomp_menu::Snapshot(act, now);
      CHECK(vs.view == dwg2::recomp_menu::View::kMain);
      CHECK(vs.pending_voice_language == 1 && m_voice == 1);
      CHECK(vs.toast == "EN voices missing: USA ISO required");
    }
    kb_tap(40);  // Down to kFmvLanguage
    kb_tap(37);  // Attempt switch 1 -> 0 while !m_alt_fmv_extracted -> opens USA extraction popup
    {
      const auto fs = dwg2::recomp_menu::Snapshot(act, now);
      CHECK(fs.view == dwg2::recomp_menu::View::kConfirmFmvExtract && !fs.confirm_quit_yes);
      CHECK(fs.base_region == 1 && fs.pending_fmv_language == 0);
    }
    m_extract_toast_override = dwg2::recomp_menu::l10n::Get(1).toast_fmv_usa_iso_missing;
    kb_tap(37);  // Yes
    kb_tap(13);
    CHECK(m_fmv == 1 && dwg2::recomp_menu::Snapshot(act, now).toast ==
                        dwg2::recomp_menu::l10n::Get(1).toast_fmv_usa_iso_missing);
    m_extract_toast_override.clear();
    m_alt_fmv_extracted = true;
    kb_tap(37);  // Live toggle 1 -> 0 when extracted
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(m_fmv == 0 && m_fmv_live_calls == 4);
    kb_tap(39);  // Live toggle 0 -> 1 back to JP base
    CHECK(m_fmv == 1 && m_fmv_live_calls == 5);
    // Restore EN-base state for remaining Language & mouse tests.
    m_base_region = 0;
    m_voice = 0;
    m_fmv = 0;
    m_jp_avail = true;
    m_alt_fmv_extracted = false;
    dwg2::recomp_menu::SetAudioState(0, 0, true, 0, false);

    // Language selector: Confirm on unchanged language stays in kMain; left/right cycle
    // pending_language without restarting; Confirm on changed language opens Restart Required
    // modal (default No); No/Esc cancels and reverts; Yes applies & restarts.
    CHECK(kb_focus(dwg2::recomp_menu::kLanguage));
    kb_tap(13);  // Unchanged language (1 == 1) -> stays in kMain
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    for (int expected_lang : {4, 3, 6, 5, 2, 1}) {
      kb_tap(39);
      CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == expected_lang);
      CHECK(m_lang == 1 && m_lang_restarts == 0);
    }
    kb_tap(13);  // Wrapped back to 1 (unchanged) -> stays in kMain
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    // EN base -> Japanese (2): when JP game unavailable, shows toast and stays in kMain.
    m_jp_game_avail = false;
    kb_tap(37);  // Wrap left 1 -> 2 (Japanese)
    CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 2);
    kb_tap(13);  // Unavailable -> toast, reverts pending_language
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).pending_language == 1);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).toast ==
          dwg2::recomp_menu::l10n::Get(1).toast_jp_game_missing);
    CHECK(m_lang_restarts == 0);
    // When JP game IS available: opens View::kConfirmRegionSwitch (default Cancel); Cancel reverts, Confirm applies 2.
    m_jp_game_avail = true;
    kb_tap(37);  // 1 -> 2
    CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 2);
    kb_tap(13);
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmRegionSwitch &&
          !dwg2::recomp_menu::Snapshot(act).confirm_quit_yes);
    kb_tap(13);  // Cancel -> reverts
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 1 && m_lang_restarts == 0);
    kb_tap(37);  // 1 -> 2
    kb_tap(13);  // Open kConfirmRegionSwitch
    kb_tap(37);  // Left -> Switch & Restart
    CHECK(dwg2::recomp_menu::Snapshot(act).confirm_quit_yes);
    kb_tap(13);  // Confirm -> switches to 2
    CHECK(m_lang == 2 && m_lang_restarts == 1);
    // Reverse direction: JP base -> English (1): unavailable shows Japanese toast; available opens kConfirmRegionSwitch.
    m_base_region = 1;
    m_en_game_avail = false;
    dwg2::recomp_menu::SetAudioState(1, 1, false, 1, false);
    dwg2::recomp_menu::SetGameAvailability(true, false);
    kb_tap(39);  // 2 -> 1
    CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 1);
    kb_tap(13);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kMain);
    CHECK(dwg2::recomp_menu::Snapshot(act, now).toast ==
          dwg2::recomp_menu::l10n::Get(2).toast_en_game_missing);
    m_en_game_avail = true;
    kb_tap(39);  // 2 -> 1
    kb_tap(13);
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmRegionSwitch);
    kb_tap(37);
    kb_tap(13);
    CHECK(m_lang == 1 && m_lang_restarts == 2);
    // Restore EN base for remaining same-region language modal checks.
    m_base_region = 0;
    m_lang = 1;
    dwg2::recomp_menu::SetAudioState(0, 0, true, 0, false);
    kb_tap(37);  // Wrap left 1 -> 2
    kb_tap(37);  // 2 -> 5
    CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 5);
    kb_tap(13);  // Confirm -> Restart Required modal (default No)
    {
      auto lsnap = dwg2::recomp_menu::Snapshot(act);
      CHECK(lsnap.view == dwg2::recomp_menu::View::kConfirmLanguageRestart && !lsnap.confirm_quit_yes);
    }
    kb_tap(13);  // Confirm No -> returns to kMain, reverts pending_language
    CHECK(m_lang_restarts == 2 && m_lang == 1);
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 1);
    kb_tap(39);  // 1 -> 4
    kb_tap(39);  // 4 -> 3
    CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 3);
    kb_tap(13);  // Open modal
    kb_tap(27);  // Esc -> cancels & reverts
    CHECK(m_lang_restarts == 2 && dwg2::recomp_menu::Snapshot(act).pending_language == 1);
    kb_tap(39);  // 1 -> 4
    kb_tap(39);  // 4 -> 3
    kb_tap(13);  // Open modal
    kb_tap(37);  // Left -> Yes
    CHECK(dwg2::recomp_menu::Snapshot(act).confirm_quit_yes);
    kb_tap(13);  // Confirm Yes -> applies language 3 & triggers restart
    CHECK(m_lang == 3 && m_lang_restarts == 3);
    m_lang = 1;  // Reset for remaining English toast checks below.
    dwg2::recomp_menu::SetOpen(false);
    dwg2::recomp_menu::SetOpen(true, false);
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kGeneral);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kLanguage);

    // Reach the tabs from Check for Updates and return without changing the row.
    CHECK(kb_focus(dwg2::recomp_menu::kResetDefaults, 38));
    kb_tap(37);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kCheckUpdates);
    kb_tap(37);
    CHECK(dwg2::recomp_menu::Snapshot(act).tabs_focused);
    kb_tap(39);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kCheckUpdates);
    CHECK(kb_focus(dwg2::recomp_menu::kPause, 38));
    kb_tap(39);
    kb_tap(39);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kQuitGame);
    kb_tap(13);  // Open ConfirmQuit
    auto snap = dwg2::recomp_menu::Snapshot(act);
    CHECK(snap.view == dwg2::recomp_menu::View::kConfirmQuit && !snap.confirm_quit_yes);
    kb_tap(13);  // Confirm No -> returns to kMain, does not quit
    CHECK(!m_quit && dwg2::recomp_menu::IsOpen());
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
    kb_tap(13);  // Re-open ConfirmQuit
    kb_tap(37);  // Left -> Yes
    CHECK(dwg2::recomp_menu::Snapshot(act).confirm_quit_yes);
    kb_tap(13);  // Confirm Yes -> quits and closes
    CHECK(m_quit && !dwg2::recomp_menu::IsOpen());

    // Controls tab: Button Prompts profile drive, draft preservation, capture, cancel, clear,
    // deadzone, camera toggles, defaults, discard on Esc, and Save & Apply.
    dwg2::recomp_menu::SetOpen(true, false);
    kb_tap(9);  // General -> Controls
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kControls);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kButtonPrompts);
    for (int expected_style : {1, 4, 5, 7, 6, 2, 8, 3, 0}) {
      kb_tap(13);
      CHECK(m_prompts == expected_style);
      const int expected_prof =
          (expected_style == 3)
              ? 0
              : ((expected_style == 2 || expected_style == 6 || expected_style == 7) ? 1 : 2);
      const int expect_eff = (expected_style == 0) ? 2 : expected_prof;
      CHECK(dwg2::recomp_menu::Snapshot(act).wiz_profile == expect_eff);
    }
    // Select Keyboard (style 3 -> profile 0), capture action 0 -> 'J', cancel action 1, clear action 1.
    m_prompts = 3;
    kb_tap(40);  // kControlsRow (row 0)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kControlsRow);
    CHECK(dwg2::recomp_menu::Snapshot(act).wiz_profile == 0);
    kb_tap(13);
    CHECK(dwg2::recomp_menu::IsCapturing());
    kb_tap('J');
    CHECK(!dwg2::recomp_menu::IsCapturing());
    CHECK((dwg2::recomp_menu::Snapshot(act).working_profiles[0].bind[0] ==
           dwg2::input::Binding{1, 'J', 1, 0}));
    kb_tap(40);  // row 1 (B)
    kb_tap(13);
    CHECK(dwg2::recomp_menu::IsCapturing());
    kb_tap(27);  // Esc cancels capture
    CHECK(!dwg2::recomp_menu::IsCapturing());
    CHECK((dwg2::recomp_menu::Snapshot(act).working_profiles[0].bind[1] ==
           saved_profiles[0].bind[1]));
    kb_tap(46);  // Delete clears row 1
    CHECK((dwg2::recomp_menu::Snapshot(act).working_profiles[0].bind[1] ==
           dwg2::input::Binding{}));

    // Switch Button Prompts -> PS5 (profile 1), adjust PS5 deadzone, verify Keyboard drafts preserved.
    kb_tap(38);  // row 0
    kb_tap(38);  // kButtonPrompts
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kButtonPrompts);
    m_prompts = 2;  // PS5 -> profile 1
    while (dwg2::recomp_menu::Snapshot(act).focus != dwg2::recomp_menu::kControlsDeadzone) {
      kb_tap(40);
    }
    kb_tap(39);  // PS5 deadzone 0 -> 5
    CHECK(dwg2::recomp_menu::Snapshot(act).wiz_profile == 1);
    CHECK(dwg2::recomp_menu::Snapshot(act).working_profiles[1].deadzone == 5);
    CHECK((dwg2::recomp_menu::Snapshot(act).working_profiles[0].bind[0] ==
           dwg2::input::Binding{1, 'J', 1, 0}));

    // Switching tabs away and back preserves drafts; closing with Esc discards unsaved drafts.
    kb_tap(9);  // Controls -> Achievements
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kAchievements);
    gp_btn(9);  // Achievements -> Controls
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kControls);
    CHECK(dwg2::recomp_menu::Snapshot(act).working_profiles[1].deadzone == 5);
    kb_tap(27);  // Close menu without saving
    CHECK(m_save_calls == 0 && !dwg2::recomp_menu::IsOpen());

    // Reopen on Controls, edit PS5 deadzone & camera toggles, restore defaults, re-edit & save.
    dwg2::recomp_menu::SetOpen(true, false);
    CHECK(dwg2::recomp_menu::Snapshot(act).tab == MainTab::kControls);
    CHECK(dwg2::recomp_menu::Snapshot(act).working_profiles[1].deadzone == 0);
    kb_tap(39);  // deadzone 0 -> 5
    CHECK(dwg2::recomp_menu::Snapshot(act).working_profiles[1].deadzone == 5);
    kb_tap(40);  // kControlsCameraY (default Standard -> toggle Reverse)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kControlsCameraY);
    kb_tap(39);
    CHECK(dwg2::recomp_menu::Snapshot(act).working_camera_invert_y);
    kb_tap(40);  // kControlsCameraX (default Reverse -> toggle Standard)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kControlsCameraX);
    kb_tap(13);
    CHECK(!dwg2::recomp_menu::Snapshot(act).working_camera_invert_x);
    kb_tap(40);  // kControlsDefaults
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kControlsDefaults);
    kb_tap(13);
    CHECK(dwg2::recomp_menu::Snapshot(act).working_profiles[1].deadzone == 0);
    CHECK(!dwg2::recomp_menu::Snapshot(act).working_camera_invert_y);
    CHECK(dwg2::recomp_menu::Snapshot(act).working_camera_invert_x);
    kb_tap(39);  // kControlsSave
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kControlsSave);
    kb_tap(13);
    CHECK(m_save_calls == 1);
    m_prompts = 1;  // Xbox 360 -> profile 2 for mouse tests below

    // Mouse hit-testing & virtual coordinate mapping.
    float vx = 0, vy = 0;
    CHECK(dwg2::recomp_menu::ScreenToVirtual(960.0f, 540.0f, 1920.0f, 1080.0f, vx, vy));
    CHECK(vx > 639.0f && vx < 641.0f && vy > 359.0f && vy < 361.0f);
    CHECK(dwg2::recomp_menu::ScreenToVirtual(800.0f, 10.0f, 1600.0f, 1200.0f, vx, vy));
    CHECK(!dwg2::recomp_menu::ScreenToVirtual(400.0f, 10.0f, 800.0f, 1000.0f, vx, vy));

    using namespace dwg2::recomp_menu;
    const auto viewport = ComputeViewport(1280, 800);
    const auto draw_hits = [&](const MenuSnapshot& snapshot) {
      std::vector<HitRect> hits;
      DrawMenuLayout(snapshot, viewport.virt_w, "", [](Box, uint32_t) {}, [](auto...) {},
                     [](auto...) {}, [&](Box box, int id, int sub) {
                       hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
                     });
      UpdateHitRects(hits, snapshot.view, snapshot.main_scroll, snapshot.wiz_scroll, snapshot.tab);
      return hits;
    };
    const auto find_hit_in = [](const std::vector<HitRect>& hits, int id, int sub) {
      const auto found = std::find_if(hits.begin(), hits.end(), [&](const HitRect& hit) {
        return hit.id == id && hit.sub == sub;
      });
      return found == hits.end() ? HitRect{} : *found;
    };
    const auto click = [&](HitRect hit) {
      return hit.id != kHitNone &&
             HandleMouseDown((hit.x0 + hit.x1) / 2, (hit.y0 + hit.y1) / 2, act, now);
    };

    // Mouse wheel scrolls bindings on Controls tab; Button Prompts center/arrows cycle style.
    const int controls_scroll = Snapshot(act).wiz_scroll;
    HandleMouseWheel(-1.0f, act);
    CHECK(Snapshot(act).wiz_scroll == controls_scroll + 1 && cues.back() == MenuCue::kMove);
    {
      const auto controls_snap = Snapshot(act);
      const auto controls_hits = draw_hits(controls_snap);
      CHECK(controls_snap.tab == MainTab::kControls);
      CHECK(find_hit_in(controls_hits, kHitPromptChoice, 0).id == kHitNone);
      const auto prompt_row = find_hit_in(controls_hits, kHitMainRow, kButtonPrompts);
      const auto prompt_left = find_hit_in(controls_hits, kHitPromptChoice, -1);
      const auto prompt_right = find_hit_in(controls_hits, kHitPromptChoice, -2);
      CHECK(prompt_row.id == kHitMainRow && prompt_left.id == kHitPromptChoice &&
            prompt_right.id == kHitPromptChoice);
      const float prompt_cx = (prompt_left.x1 + prompt_right.x0) / 2;
      const float prompt_cy = (prompt_row.y0 + prompt_row.y1) / 2;
      CHECK(m_prompts == 1);
      CHECK(HandleMouseDown(prompt_cx, prompt_cy, act, now));
      CHECK(m_prompts == 4);  // Cycled forward 1 -> 4, did not reset to 0
      CHECK(click(find_hit_in(controls_hits, kHitMainTab, int(MainTab::kGeneral))));
    }
    const auto general = Snapshot(act);
    CHECK(general.view == View::kMain && general.tab == MainTab::kGeneral);
    CHECK(general.focus == kQuitGame && cues.back() == MenuCue::kMove);

    auto general_hits = draw_hits(general);
    CHECK(click(find_hit_in(general_hits, kHitMainTab, int(MainTab::kAchievements))));
    auto awards_hits = draw_hits(Snapshot(act));
    CHECK(click(find_hit_in(awards_hits, kHitAchievementSort, 1)));
    CHECK(Snapshot(act).achievement_recent && Snapshot(act).main_scroll == 0);
    awards_hits = draw_hits(Snapshot(act));
    CHECK(click(find_hit_in(awards_hits, kHitAchievementRow, 2)));
    CHECK(Snapshot(act).achievement_cursor == 2);
    HandleMouseWheel(-1.0f, act);
    CHECK(Snapshot(act).achievement_cursor == 3 && Snapshot(act).main_scroll == 1);
    CHECK(!click(find_hit_in(awards_hits, kHitAchievementRow, 2)));
    awards_hits = draw_hits(Snapshot(act));
    CHECK(click(find_hit_in(awards_hits, kHitMainTab, int(MainTab::kGeneral))));
    CHECK(Snapshot(act).focus == kQuitGame);
    general_hits = draw_hits(Snapshot(act));
    const auto general_turbo = find_hit_in(general_hits, kHitToggleOn, kTurbo);
    CHECK(general_turbo.id == kHitToggleOn);
    CHECK(click(find_hit_in(general_hits, kHitMainTab, int(MainTab::kDisplay))));
    CHECK(Snapshot(act).tab == MainTab::kDisplay && Snapshot(act).focus == kVsync);
    CHECK(cues.back() == MenuCue::kMove);
    CHECK(!click(general_turbo));  // The prior page's rectangles are stale.
    UpdateHitRects(general_hits, general.view, general.main_scroll, 0, general.tab);
    CHECK(!click(general_turbo));  // A delayed prior-page draw remains stale.

    const auto display = Snapshot(act);
    auto display_hits = draw_hits(display);
    const auto slider = find_hit_in(display_hits, kHitFovSlider, 0);
    CHECK(click(slider) && m_fov == 50);
    HandleMouseMove(slider.x0 + (slider.x1 - slider.x0) * 0.75f,
                    (slider.y0 + slider.y1) / 2, act);
    CHECK(m_fov == 75);
    // Segmented sound-style gauge still allows every five-percent stop, including zero.
    for (int step = 0; step <= 20; ++step) {
      const float x = std::lerp(slider.x0 + kSliderThumbRadius,
                                slider.x1 - kSliderThumbRadius, step / 20.0f);
      HandleMouseMove(x, (slider.y0 + slider.y1) / 2, act);
      CHECK(m_fov == step * 5);
    }
    HandleMouseUp();
    CHECK(click(find_hit_in(display_hits, kHitResStop, 1)) && m_res == 1);
    const size_t before_wheel = cues.size();
    HandleMouseWheel(-1.0f, act);
    CHECK(Snapshot(act).focus == kResolution && Snapshot(act).tab == MainTab::kDisplay);
    CHECK(cues.size() == before_wheel);
    CHECK(click(find_hit_in(display_hits, kHitToggleOn, kFullscreen)) && m_full);
    CHECK(click(find_hit_in(display_hits, kHitToggleOn, kFullscreen)) && m_full);
    CHECK(click(find_hit_in(display_hits, kHitToggleOff, kFullscreen)) && !m_full);
    CHECK(click(find_hit_in(display_hits, kHitMainTab, int(MainTab::kGeneral))));
    CHECK(Snapshot(act).tab == MainTab::kGeneral && Snapshot(act).focus == kQuitGame);
    general_hits = draw_hits(Snapshot(act));
    const auto click_row = [&](int id, int sub) { return click(find_hit_in(general_hits, id, sub)); };
    {
      CHECK(m_turbo);
      const int calls_before = m_turbo_set_calls;
      CHECK(click_row(kHitToggleOn, kTurbo) && m_turbo);
      CHECK(m_turbo_set_calls == calls_before);
      CHECK(click_row(kHitToggleOff, kTurbo) && !m_turbo);
      CHECK(click_row(kHitToggleOff, kTurbo) && !m_turbo);
      CHECK(m_turbo_set_calls == calls_before + 1);
      CHECK(click_row(kHitToggleOn, kTurbo) && m_turbo);
      CHECK(click_row(kHitToggleOff, kTurbo) && !m_turbo);
      CHECK(m_turbo_set_calls == calls_before + 3);
    }
    {
      CHECK(m_autosave);
      const int calls_before = m_autosave_set_calls;
      CHECK(click_row(kHitToggleOn, kAutosave) && m_autosave);
      CHECK(m_autosave_set_calls == calls_before);
      CHECK(click_row(kHitToggleOff, kAutosave) && !m_autosave);
      CHECK(click_row(kHitToggleOff, kAutosave) && !m_autosave);
      CHECK(m_autosave_set_calls == calls_before + 1);
      CHECK(click_row(kHitToggleOn, kAutosave) && m_autosave);
      CHECK(m_autosave_set_calls == calls_before + 2);
    }
    CHECK(click_row(kHitMainRow, kPause) && m_paused);
    CHECK(click_row(kHitMainRow, kPause) && !m_paused);
    CHECK(click_row(kHitMainRow, kRestart));
    CHECK(!click_row(kHitClose, 0));  // Stale main-page hit while the modal is active.
    const size_t before_modal_wheel = cues.size();
    HandleMouseWheel(-1.0f, act);
    CHECK(Snapshot(act).view == View::kConfirmRestart && cues.size() == before_modal_wheel);
    auto modal_hits = draw_hits(Snapshot(act));
    CHECK(modal_hits.size() == 2);
    const auto yes = find_hit_in(modal_hits, kHitQuitYes, 0);
    CHECK(yes.id == kHitQuitYes);
    CHECK(ScreenToVirtual(viewport.ox + (yes.x0 + yes.x1) / 2 * viewport.scale,
                          viewport.oy + (yes.y0 + yes.y1) / 2 * viewport.scale,
                          1280, 800, vx, vy));
    CHECK(HandleMouseDown(vx, vy, act, now) && m_restarts == 2);
    CHECK(Snapshot(act).view == View::kMain && cues.back() == MenuCue::kConfirm);

    {
      const auto main_snap = Snapshot(act);
      const auto main_hits = draw_hits(main_snap);
      CHECK(main_snap.tab == MainTab::kGeneral);
      // Language center click is a no-op when unchanged and opens modal when changed.

      const auto voice_row =
          find_hit_in(main_hits, dwg2::recomp_menu::kHitMainRow, dwg2::recomp_menu::kVoiceLanguage);
      const auto fmv_row =
          find_hit_in(main_hits, dwg2::recomp_menu::kHitMainRow, dwg2::recomp_menu::kFmvLanguage);
      const auto lang_row =
          find_hit_in(main_hits, dwg2::recomp_menu::kHitMainRow, dwg2::recomp_menu::kLanguage);
      CHECK(voice_row.id == dwg2::recomp_menu::kHitMainRow &&
            fmv_row.id == dwg2::recomp_menu::kHitMainRow &&
            lang_row.id == dwg2::recomp_menu::kHitMainRow &&
            voice_row.y1 < fmv_row.y0 && fmv_row.y1 < lang_row.y0);
      const auto fmv_left = find_hit_in(main_hits, dwg2::recomp_menu::kHitFmvChoice, -1);
      const auto fmv_center = find_hit_in(main_hits, dwg2::recomp_menu::kHitFmvChoice, 0);
      const auto fmv_right = find_hit_in(main_hits, dwg2::recomp_menu::kHitFmvChoice, -2);
      CHECK(fmv_left.id == dwg2::recomp_menu::kHitFmvChoice &&
            fmv_center.id == dwg2::recomp_menu::kHitFmvChoice &&
            fmv_right.id == dwg2::recomp_menu::kHitFmvChoice);
      CHECK(dwg2::recomp_menu::HandleMouseDown(
          (fmv_right.x0 + fmv_right.x1) / 2, (fmv_center.y0 + fmv_center.y1) / 2, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act, now).view == dwg2::recomp_menu::View::kConfirmFmvExtract);
      kb_tap(27);  // Esc back to kMain
      dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0, main_snap.tab);
      const auto voice_left = find_hit_in(main_hits, dwg2::recomp_menu::kHitVoiceChoice, -1);
      const auto voice_center = find_hit_in(main_hits, dwg2::recomp_menu::kHitVoiceChoice, 0);
      const auto voice_right = find_hit_in(main_hits, dwg2::recomp_menu::kHitVoiceChoice, -2);
      CHECK(voice_left.id == dwg2::recomp_menu::kHitVoiceChoice &&
            voice_center.id == dwg2::recomp_menu::kHitVoiceChoice &&
            voice_right.id == dwg2::recomp_menu::kHitVoiceChoice);
      const float vc_x = (voice_center.x0 + voice_center.x1) / 2;
      const float vc_y = (voice_center.y0 + voice_center.y1) / 2;
      CHECK(dwg2::recomp_menu::HandleMouseDown(vc_x, vc_y, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
      CHECK(dwg2::recomp_menu::HandleMouseDown((voice_right.x0 + voice_right.x1) / 2, vc_y, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).pending_voice_language == 1);
      CHECK(dwg2::recomp_menu::HandleMouseDown((voice_left.x0 + voice_left.x1) / 2, vc_y, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).pending_voice_language == 0);
      CHECK(dwg2::recomp_menu::HandleMouseDown((voice_right.x0 + voice_right.x1) / 2, vc_y, act, now));
      CHECK(dwg2::recomp_menu::HandleMouseDown(vc_x, vc_y, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmVoiceRestart);
      // Cancel Voice Restart modal via No button, re-open, and confirm Yes.
      {
        std::vector<dwg2::recomp_menu::HitRect> v_hits;
        auto v_modal = dwg2::recomp_menu::Snapshot(act);
        dwg2::recomp_menu::DrawMenuLayout(v_modal, viewport.virt_w, "",
            [](dwg2::recomp_menu::Box, uint32_t) {}, [](auto...) {}, [](auto...) {},
            [&](auto box, int id, int sub) {
              v_hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
            });
        CHECK(v_hits.size() == 2 && v_hits[0].id == dwg2::recomp_menu::kHitQuitYes &&
              v_hits[1].id == dwg2::recomp_menu::kHitQuitNo);
        dwg2::recomp_menu::UpdateHitRects(v_hits, v_modal.view, v_modal.main_scroll, 0, v_modal.tab);
        CHECK(dwg2::recomp_menu::HandleMouseDown(
            (v_hits[1].x0 + v_hits[1].x1) / 2, (v_hits[1].y0 + v_hits[1].y1) / 2, act, now));
        CHECK(m_voice_restarts == 1 && dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
        CHECK(dwg2::recomp_menu::Snapshot(act).pending_voice_language == 0);
        dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0, main_snap.tab);
        CHECK(dwg2::recomp_menu::HandleMouseDown((voice_right.x0 + voice_right.x1) / 2, vc_y, act, now));
        CHECK(dwg2::recomp_menu::HandleMouseDown(vc_x, vc_y, act, now));
        CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmVoiceRestart);
        dwg2::recomp_menu::UpdateHitRects(v_hits, dwg2::recomp_menu::View::kConfirmVoiceRestart,
                                          main_snap.main_scroll, 0, main_snap.tab);
        CHECK(dwg2::recomp_menu::HandleMouseDown(
            (v_hits[0].x0 + v_hits[0].x1) / 2, (v_hits[0].y0 + v_hits[0].y1) / 2, act, now));
        CHECK(m_voice == 1 && m_voice_restarts == 2);
        CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
        m_voice = 0;
        dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0, main_snap.tab);
      }

      const auto lang_left = find_hit_in(main_hits, dwg2::recomp_menu::kHitLanguageChoice, -1);
      const auto lang_center = find_hit_in(main_hits, dwg2::recomp_menu::kHitLanguageChoice, 0);
      const auto lang_right = find_hit_in(main_hits, dwg2::recomp_menu::kHitLanguageChoice, -2);
      CHECK(lang_left.id == dwg2::recomp_menu::kHitLanguageChoice &&
            lang_center.id == dwg2::recomp_menu::kHitLanguageChoice &&
            lang_right.id == dwg2::recomp_menu::kHitLanguageChoice);
      const float lc_x = (lang_center.x0 + lang_center.x1) / 2;
      const float lc_y = (lang_center.y0 + lang_center.y1) / 2;
      // Unchanged language center click stays in kMain.
      CHECK(dwg2::recomp_menu::HandleMouseDown(lc_x, lc_y, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
      // Cycle > (1->4), < (4->1), > (1->4), then center click -> opens modal.
      CHECK(dwg2::recomp_menu::HandleMouseDown((lang_right.x0 + lang_right.x1) / 2, lc_y, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 4);
      CHECK(dwg2::recomp_menu::HandleMouseDown((lang_left.x0 + lang_left.x1) / 2, lc_y, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).pending_language == 1);
      CHECK(dwg2::recomp_menu::HandleMouseDown((lang_right.x0 + lang_right.x1) / 2, lc_y, act, now));
      CHECK(dwg2::recomp_menu::HandleMouseDown(lc_x, lc_y, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmLanguageRestart);
    }
    modal_hits.clear();
    auto lang_modal = dwg2::recomp_menu::Snapshot(act);
    dwg2::recomp_menu::DrawMenuLayout(lang_modal, viewport.virt_w, "",
        [](dwg2::recomp_menu::Box, uint32_t) {}, [](auto...) {}, [](auto...) {},
        [&](auto box, int id, int sub) {
          modal_hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
        });
    CHECK(modal_hits.size() == 2 && modal_hits.front().id == dwg2::recomp_menu::kHitQuitYes);
    dwg2::recomp_menu::UpdateHitRects(modal_hits, lang_modal.view, lang_modal.main_scroll, 0, lang_modal.tab);
    const auto lang_yes = modal_hits.front();
    CHECK(dwg2::recomp_menu::HandleMouseDown(
        (lang_yes.x0 + lang_yes.x1) / 2, (lang_yes.y0 + lang_yes.y1) / 2, act, now));
    CHECK(m_lang == 4 && m_lang_restarts == 4);
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);

    const auto close_hits = draw_hits(Snapshot(act));
    CHECK(click(find_hit_in(close_hits, kHitClose, 0)) && !IsOpen());
    CHECK(cues.back() == MenuCue::kBack);
    for (int i = 0; i < 3; ++i) dwg2::input::Set(i, saved_profiles[i]);
  }

  // Layout and hit bounds for small, 16:10, 4:3, 4K, ultrawide and portrait windows across all 6
  // languages on both tabs.
  {
    using namespace dwg2::recomp_menu;
    const auto pack = dwg2::ui_assets::detail::BuildFallbackPack();
    // Apply opacity once in the layout. The source field must remain opaque.
    const auto field = dwg2::ui_assets::MenuField();
    CHECK(!field.rgba.empty());
    for (size_t i = 3; i < field.rgba.size(); i += 4) CHECK(field.rgba[i] == 255);
    MenuSnapshot snap{};
    snap.open = true;
    snap.resolution_pending = 3;
    snap.prompt_choice = 0;
    snap.prompt_style = dwg2::prompts::kXboxSeries; // Longest "Auto (Xbox Series)" label
    snap.version_text = std::string(64, 'W');
    snap.working_profiles[0] = dwg2::input::Defaults(0);
    CHECK(BindingLabel(snap.working_profiles[0].alternate[0], 0) == "Semicolon");
    CHECK(BindingLabel(snap.working_profiles[0].alternate[1], 0) == "Apostrophe");
    snap.working_profiles[0].bind[2] = {1, 8, 1, 7};
    snap.working_profiles[0].alternate[2] = {1, 192, 1, 7};
    constexpr std::array sizes{
        std::pair{640, 360}, std::pair{1024, 576}, std::pair{1280, 720}, std::pair{1280, 800},
        std::pair{1600, 1200}, std::pair{3840, 2160}, std::pair{3440, 1440},
        std::pair{3840, 1080}, std::pair{800, 1000},
    };
    auto strip_spaces = [](std::string_view sv) {
      std::string out;
      for (char ch : sv) if (ch != ' ') out.push_back(ch);
      return out;
    };
    // WrapModalLines: short Quit/Restart body stays 1 line; long localized bodies wrap
    // cleanly onto 1-3 lines without dropping text.
    {
      const auto join_lines = [](const WrappedLines& w) {
        std::string joined;
        for (int i = 0; i < w.count; ++i) {
          if (i > 0) joined.push_back(' ');
          joined.append(w.lines[i]);
        }
        return joined;
      };
      const auto short_w = WrapModalLines(l10n::Get(1).unsaved_lost);
      CHECK(short_w.count == 1 && short_w.lines[0] == l10n::Get(1).unsaved_lost);
      for (int lang : kLanguageOrder) {
        const auto& lt = l10n::Get(lang);
        for (const char* body :
             {lt.unsaved_lost, lt.lang_restart_body, lt.voice_restart_body,
              lt.fmv_extract_jp_body, lt.fmv_extract_en_body, lt.fmv_extracting_body,
              lt.region_switch_to_jp_body, lt.region_switch_to_en_body}) {
          const auto w = WrapModalLines(body);
          CHECK(w.count >= 1 && w.count <= 4);
          if (body == lt.region_switch_to_jp_body || body == lt.region_switch_to_en_body) {
            CHECK(w.count <= 3);
          }
          if (lang == kLangJapanese) CHECK(strip_spaces(join_lines(w)) == strip_spaces(body));
          else CHECK(join_lines(w) == body);
          for (int i = 0; i < w.count; ++i) {
            CHECK(!w.lines[i].empty() && w.lines[i].front() != ' ' && w.lines[i].back() != ' ');
          }
        }
      }
    }

    for (int lang : kLanguageOrder) {
      const auto& t = l10n::Get(lang);
      if (lang != kLangJapanese) {
        for (const char* extra_str : {t.voice_language_label, t.fmv_language_label, t.voice_english,
                                      t.voice_japanese, t.voice_restart_body, t.fmv_extract_title,
                                      t.fmv_extracting_title, t.fmv_extract_jp_body,
                                      t.fmv_extract_en_body, t.fmv_extracting_body,
                                      t.region_switch_title, t.region_switch_to_jp_body,
                                      t.region_switch_to_en_body, t.switch_and_restart, t.cancel,
                                      t.toast_voice_saved_no_launcher, t.toast_save_voice_err,
                                      t.toast_save_fmv_err, t.toast_jp_voices_missing,
                                      t.toast_en_voices_missing, t.toast_fmv_jp_iso_missing,
                                      t.toast_fmv_usa_iso_missing, t.toast_fmv_extract_ok,
                                      t.toast_fmv_extract_err, t.toast_jp_game_missing,
                                      t.toast_en_game_missing}) {
          std::string_view sv(extra_str);
          for (size_t i = 0; i < sv.size();) {
            CHECK(pack.HasGlyph(dwg2::ui_assets::NextUtf8Codepoint(sv, i)));
          }
        }
      }
      snap.language = lang;
      snap.pending_language = lang;
      snap.jp_voices_available = true;
      snap.alt_voice_available = true;
      snap.voice_language = 1;
      snap.pending_voice_language = 1;
      snap.fmv_language = 1;
      snap.pending_fmv_language = 1;
      snap.alt_fmv_extracted = true;
      snap.fmv_extract_bytes_done = 512;
      snap.fmv_extract_bytes_total = 1024;
      snap.fmv_extract_files_done = 3;
      snap.fmv_extract_files_total = 6;
      snap.hd_dl_bytes_done = 512ULL * 1024ULL * 1024ULL;
      snap.hd_dl_bytes_total = 1024ULL * 1024ULL * 1024ULL;
      snap.toast = t.toast_jp_voices_missing;
      for (int ps : {dwg2::prompts::kPs3, dwg2::prompts::kPs4, dwg2::prompts::kPs5}) {
        const auto s = l10n::FormatTabs(snap.language, ps);
        CHECK(s.starts_with(t.tab_hint_pad) && s.ends_with("L1 / R1"));
        CHECK(s.find("Tab") == std::string::npos);
      }
      for (int xb : {dwg2::prompts::kXbox360, dwg2::prompts::kXboxOne, dwg2::prompts::kXboxSeries}) {
        const auto s = l10n::FormatTabs(snap.language, xb);
        CHECK(s.starts_with(t.tab_hint_pad) && s.ends_with("LB / RB"));
        CHECK(s.find("Tab") == std::string::npos);
      }
      {
        const auto s = l10n::FormatTabs(snap.language, dwg2::prompts::kSwitch);
        CHECK(s.starts_with(t.tab_hint_pad) && s.ends_with("L / R"));
        CHECK(s.find("Tab") == std::string::npos);
      }
      CHECK(l10n::FormatTabs(snap.language, dwg2::prompts::kKeyboard) == t.tab_hint);
      CHECK(std::string_view(t.fov_mark_mid) == "+50%");
      for (auto [width, height] : sizes) {
        snap.fov = width == 1280 ? 50 : width < 1280 ? 0 : 100;
        snap.working_profiles[0].deadzone = snap.fov / 2;
        auto vp = ComputeViewport(float(width), float(height));
        auto fullscreen = [&](Box b) {
          return b.x0 == 0 && b.y0 == 0 && b.x1 == vp.virt_w && b.y1 == vp.virt_h;
        };
        for (const auto view : {View::kMain, View::kConfirmRestart,
                                View::kConfirmQuit, View::kConfirmLanguageRestart,
                                View::kConfirmRegionSwitch, View::kConfirmVoiceRestart,
                                View::kConfirmFmvExtract, View::kExtractingFmv,
                                View::kConfirmHdDownload, View::kDownloadingHdPack,
                                View::kConfirmResetDefaults}) {
          snap.base_region =
              ((view == View::kConfirmFmvExtract || view == View::kConfirmRegionSwitch) &&
               (width % 3 == 0))
                  ? 1
                  : 0;
          snap.view = view;
          for (const auto tab : {MainTab::kDisplay, MainTab::kGeneral, MainTab::kControls}) {
            snap.tab = tab;
            snap.confirm_quit_yes = tab == MainTab::kGeneral;
            snap.focus = (tab == MainTab::kDisplay)
                             ? kFullscreen
                             : (tab == MainTab::kGeneral ? kTurbo : kControlsCameraY);
            const bool is_confirm = detail::IsConfirmModalView(view);
            const bool is_busy = detail::IsBusyModalView(view);
            const bool is_modal = is_confirm || is_busy;
            const char* expected_modal_body = t.unsaved_lost;
            switch (view) {
              case View::kDownloadingHdPack: expected_modal_body = t.hd_downloading_body; break;
              case View::kExtractingFmv: expected_modal_body = t.fmv_extracting_body; break;
              case View::kConfirmHdDownload: expected_modal_body = t.hd_download_body; break;
              case View::kConfirmResetDefaults: expected_modal_body = t.reset_defaults_body; break;
              case View::kConfirmVoiceRestart: expected_modal_body = t.voice_restart_body; break;
              case View::kConfirmLanguageRestart: expected_modal_body = t.lang_restart_body; break;
              case View::kConfirmRegionSwitch:
                expected_modal_body =
                    snap.base_region == 1 ? t.region_switch_to_en_body : t.region_switch_to_jp_body;
                break;
              case View::kConfirmFmvExtract:
                expected_modal_body =
                    snap.base_region == 1 ? t.fmv_extract_en_body : t.fmv_extract_jp_body;
                break;
              default: break;
            }
            std::vector<Box> text_slots;
            std::vector<HitRect> hits;
            std::string modal_body_joined;
            bool dialog_started = false;
            std::vector<Box> focus_edges;
            bool saw_progress_label = false;
            bool expected_title_visible = false;
            bool saw_about = false;
            std::array<int, dwg2::ui_assets::kTexCount> texture_count{};
            std::vector<Box> opaque_boxes;
            bool geometry_ok = true;
            const auto require = [&](bool condition) { geometry_ok &= condition; };
            const auto check_box = [&](Box box) {
              require(box.x0 >= 0 && box.y0 >= 0 && box.x1 <= vp.virt_w && box.y1 <= vp.virt_h);
              require(box.Width() > 0 && box.Height() > 0);
            };
            DrawMenuLayout(snap, vp.virt_w, "120 FPS / 120 SWAP", [&](Box box, uint32_t color) {
              check_box(box);
              require(!fullscreen(box));  // No second dimming layer, even behind a dialog.
              if (color == Rgba(21, 5, 8, 255)) opaque_boxes.push_back(box);
              if (is_modal && box.y0 == 224 && box.Height() == 1 && box.Width() == 580) {
                dialog_started = true;
                text_slots.clear(); // The dialog starts a new visual layer.
              }
            }, [&](float x0, float y0, float x1, float y1, float x2, float y2, uint32_t) {
              for (float px : {x0, x1, x2}) require(px >= 0.0f && px <= vp.virt_w);
              for (float py : {y0, y1, y2}) require(py >= 0.0f && py <= vp.virt_h);
            }, [&](Box box, std::string_view label, float size, uint32_t, Align align) {
              check_box(box);
              if (label.empty()) return;
              float advance = 0;
              for (size_t i = 0; i < label.size();) {
                const uint32_t cp = dwg2::ui_assets::NextUtf8Codepoint(label, i);
                if (lang != kLangJapanese) require(pack.HasGlyph(cp));
                advance += pack.GlyphForCodepoint(cp).advance;
              }
              const auto place = PlaceText(box, advance, size, align);
              if (dialog_started && box.y0 >= 298.0f && box.y1 <= 402.0f) {
                require(place.scale >= 0.65f);  // Fallback 5x7 font is monospace (~18px/char).
                if (!modal_body_joined.empty()) modal_body_joined.push_back(' ');
                modal_body_joined.append(label);
              }
              if ((view == View::kExtractingFmv && label == "50% (3/6)") ||
                  (view == View::kDownloadingHdPack && label == "50% (512 / 1024 MB)")) {
                saw_progress_label = true;
              }
              const Box fitted{place.x, place.y, place.x + advance * place.scale,
                               place.y + 28.0f * place.scale};
              constexpr float epsilon = 0.001f;
              require(fitted.x0 >= box.x0 - epsilon && fitted.y0 >= box.y0 - epsilon);
              require(fitted.x1 <= box.x1 + epsilon && fitted.y1 <= box.y1 + epsilon);
              for (const auto& other : text_slots) {
                require(fitted.x1 <= other.x0 || other.x1 <= fitted.x0 ||
                        fitted.y1 <= other.y0 || other.y1 <= fitted.y0);
              }
              text_slots.push_back(fitted);
              expected_title_visible |=
                  (view == View::kMain && label == t.title_main) ||
                  (view == View::kConfirmRestart && label == t.restart_title) ||
                  (view == View::kConfirmQuit && label == t.quit_title) ||
                  ((view == View::kConfirmLanguageRestart || view == View::kConfirmVoiceRestart) &&
                   label == t.lang_restart_title) ||
                  (view == View::kConfirmRegionSwitch && label == t.region_switch_title) ||
                  (view == View::kConfirmFmvExtract && label == t.fmv_extract_title) ||
                  (view == View::kExtractingFmv && label == t.fmv_extracting_title) ||
                  (view == View::kConfirmHdDownload && label == t.hd_download_title) ||
                  (view == View::kDownloadingHdPack && label == t.hd_downloading_title) ||
                  (view == View::kConfirmResetDefaults && label == t.reset_defaults_title);
              if (view == View::kMain &&
                  label == l10n::FormatVersion(snap.language, snap.version_text) + " / " + t.made_by) {
                saw_about = true;
              }
            }, [&](Box box, int id, int sub) {
              check_box(box);
              float x = (box.x0 + box.x1) / 2, y = (box.y0 + box.y1) / 2, vx = 0, vy = 0;
              require(ScreenToVirtual(vp.ox + x * vp.scale, vp.oy + y * vp.scale,
                                      float(width), float(height), vx, vy));
              require(std::abs(vx - x) < 0.001f && std::abs(vy - y) < 0.001f);
              hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
            }, [&](dwg2::ui_assets::TexId id, Box box, Box uv, uint32_t tint) {
              check_box(box);
              require(fullscreen(box) == (id == dwg2::ui_assets::kTexMenuField));
              if (id == dwg2::ui_assets::kTexMenuField) require((tint >> 24) == 128);
              if (id == dwg2::ui_assets::kTexFocusRing) focus_edges.push_back(box);
              require(uv.x0 >= 0 && uv.y0 >= 0 && uv.x1 <= 1 && uv.y1 <= 1 &&
                      uv.Width() > 0 && uv.Height() > 0);
              require(id >= 0 && id < dwg2::ui_assets::kTexCount);
              if (geometry_ok) ++texture_count[id];
              return true;
            });
            CHECK(geometry_ok);
            {
              // Every outer heading/text region sits inside a 100%-opaque dark box.
              const auto has_opaque_at = [&](float x, float y) {
                return std::any_of(opaque_boxes.begin(), opaque_boxes.end(), [&](Box b) {
                  return x >= b.x0 && x <= b.x1 && y >= b.y0 && y <= b.y1;
                });
              };
              const float rail = vp.virt_w / 3.0f;
              const float edge = (vp.virt_w - std::min(vp.virt_w - 64.0f, 1184.0f)) / 2.0f;
              const float left = edge + 26.0f, right = vp.virt_w - left;
              CHECK(has_opaque_at(left + 10.0f, 58.0f));          // Top-left heading
              CHECK(has_opaque_at(right - 172.0f, 40.0f));        // Top-right FPS box
              CHECK(has_opaque_at(right - 20.0f, 40.0f));         // Top-right Close/Back box
              for (float ty : {157.0f, 217.0f, 277.0f, 337.0f}) {
                CHECK(has_opaque_at((left + rail) * 0.5f, ty));   // Sidebar tabs
              }
              if (view == View::kMain) {
                CHECK(has_opaque_at((left + rail) * 0.5f, 600.0f)); // About card
                if (!is_modal) {
                  CHECK(has_opaque_at((left + rail) * 0.5f, 392.0f)); // Tab hint
                  CHECK(has_opaque_at(right - 20.0f, 682.0f));        // Bottom footer
                }
              }
            }
            CHECK(texture_count[dwg2::ui_assets::kTexMenuField] == 1);
            int fallback_fills = 0;
            DrawMenuLayout(snap, vp.virt_w, "", [&](Box box, uint32_t color) {
              if (fullscreen(box)) {
                ++fallback_fills;
                require(color == Rgba(0, 0, 0, 128));
              }
            }, [](auto...) {}, [](auto...) {}, [](auto...) {});
            CHECK(geometry_ok && fallback_fills == 1);
            CHECK(expected_title_visible);
            CHECK(texture_count[dwg2::ui_assets::kTexBackdrop] == (is_modal ? 2 : 1));
            CHECK(texture_count[dwg2::ui_assets::kTexOuterPanel] == (is_modal ? 16 : 8));
            if (is_modal) {
              CHECK(dialog_started);
              if (lang == kLangJapanese) CHECK(strip_spaces(modal_body_joined) == strip_spaces(expected_modal_body));
              else CHECK(modal_body_joined == expected_modal_body);
            }
            if (is_busy) {
              CHECK(saw_progress_label);
              CHECK(hits.empty());
            }
            if (is_confirm) {
              CHECK(hits.size() == 2 && hits[0].id == kHitQuitYes && hits[1].id == kHitQuitNo);
              CHECK(focus_edges.size() == 8);
              const auto& selected = hits[snap.confirm_quit_yes ? 0 : 1];
              for (auto edge : focus_edges) {
                CHECK(edge.x0 < selected.x1 && edge.x1 > selected.x0 &&
                      edge.y0 < selected.y1 && edge.y1 > selected.y0);
              }
            }
            const auto find_hit = [&](int id, int sub = 0) {
              return std::find_if(hits.begin(), hits.end(), [&](const HitRect& hit) {
                return hit.id == id && hit.sub == sub;
              });
            };
            if (view == View::kMain) {
              CHECK(saw_about);
              using namespace dwg2::ui_assets;
              CHECK(texture_count[kTexFocusRing] >= 8);
              CHECK(texture_count[kTexGlowBeam] > 0);
              const bool display = tab == MainTab::kDisplay;
              const bool general = tab == MainTab::kGeneral;
              const bool controls = tab == MainTab::kControls;
              const int active_profile = ActiveControlsProfile(snap);
              CHECK(texture_count[kTexScrollBar] == (controls ? 1 : 0));
              CHECK(texture_count[kTexGaugeSlot] == (display ? 20 : (controls ? 50 : 0)));
              CHECK(texture_count[kTexGaugeFill] ==
                    (display ? snap.fov / 5 : (controls ? snap.working_profiles[active_profile].deadzone : 0)));
              const auto first = find_hit(kHitMainTab, int(MainTab::kDisplay));
              const auto second = find_hit(kHitMainTab, int(MainTab::kGeneral));
              const auto third = find_hit(kHitMainTab, int(MainTab::kControls));
              const auto fourth = find_hit(kHitMainTab, int(MainTab::kAchievements));
              CHECK(first != hits.end() && second != hits.end() && third != hits.end() &&
                    fourth != hits.end() && first->y1 <= second->y0 && second->y1 <= third->y0 &&
                    third->y1 <= fourth->y0);
              for (const int item : {kPause, kRestart, kQuitGame}) {
                CHECK(find_hit(kHitMainRow, item) != hits.end());
              }
              if (controls) {
                CHECK(find_hit(kHitMainRow, kButtonPrompts) != hits.end());
                CHECK(find_hit(kHitPromptChoice, -1) != hits.end() &&
                      find_hit(kHitPromptChoice, -2) != hits.end());
                for (int id : {kHitWizDeadzone, kHitWizCameraY, kHitWizCameraX,
                               kHitWizDefaults, kHitWizSave}) CHECK(find_hit(id) != hits.end());
                CHECK(find_hit(kHitWizCameraY, 0) != hits.end() && find_hit(kHitWizCameraY, 1) != hits.end());
                CHECK(find_hit(kHitWizCameraX, 0) != hits.end() && find_hit(kHitWizCameraX, 1) != hits.end());
                float row_bottom = find_hit(kHitMainRow, kButtonPrompts)->y1;
                for (int i = 0; i < kWizVisibleRows; ++i) {
                  auto row = find_hit(kHitWizRow, i);
                  CHECK(row != hits.end() && row->x0 >= third->x1 && row->y0 >= row_bottom);
                  row_bottom = row->y1;
                }
                CHECK(row_bottom <= find_hit(kHitWizDeadzone)->y0);
                CHECK(find_hit(kHitWizDeadzone)->y1 < find_hit(kHitWizCameraY, 0)->y0);
                CHECK(find_hit(kHitWizCameraY, 0)->y1 < find_hit(kHitWizCameraX, 0)->y0);
                CHECK(find_hit(kHitWizCameraX, 0)->y1 < find_hit(kHitWizDefaults)->y0);
                CHECK(find_hit(kHitWizDefaults)->x1 <= find_hit(kHitWizSave)->x0);
              } else {
                for (const int item : {kCheckUpdates, kResetDefaults}) {
                  CHECK(find_hit(kHitMainRow, item) != hits.end());
                }
                const float footer_top = std::min(find_hit(kHitMainRow, kCheckUpdates)->y0,
                                                  find_hit(kHitMainRow, kResetDefaults)->y0);
                std::vector<int> visible;
                float prior_bottom = 0;
                for (const auto& hit : hits) {
                  if (hit.id != kHitMainRow || hit.sub < kFullscreen || hit.sub > kLanguage) continue;
                  CHECK(hit.y0 >= prior_bottom && hit.y1 <= footer_top);
                  CHECK(hit.x0 >= std::max(first->x1, second->x1));
                  prior_bottom = hit.y1;
                  visible.push_back(hit.sub);
                }
                for (const int item : {kFullscreen, kHdTextures, kFpsCounter, kVsync, kTurbo,
                                       kReciprocalFriendship, kAutosave}) {
                  if (display != (item <= kVsync)) continue;
                  const auto on = find_hit(kHitToggleOn, item);
                  const auto off = find_hit(kHitToggleOff, item);
                  CHECK(on != hits.end() && off != hits.end());
                  CHECK(on->x1 <= off->x0 && on->y0 == off->y0 && on->y1 == off->y1);
                }
                const int toggles = lang == kLangEnglish ? (display ? 4 : 3) : 0;
                // Only Autosave starts enabled in this snapshot.
                const int enabled = toggles && general ? 1 : 0;
                CHECK(texture_count[kTexOnActive] == enabled && texture_count[kTexOffIdle] == enabled);
                CHECK(texture_count[kTexOnIdle] == toggles - enabled &&
                      texture_count[kTexOffActive] == toggles - enabled);
                if (display) {
                  CHECK(std::equal(visible.begin(), visible.end(), kDisplayItems.begin(), kDisplayItems.end()));
                } else {
                  CHECK(std::equal(visible.begin(), visible.end(), kGeneralItems.begin(), kGeneralItems.end()));
                }
              }
            }
          }
        }
      }
    }
    // Verify Achievements tab summary opaque box and text bounds across all 6 languages & window sizes.
    {
      auto ach = std::make_shared<AchievementList>(AchievementList{
          {"First Sortie", "Complete one mission.", 1, 1, true, 100, 10},
          {"Ace Pilot", "Destroy 100 enemies.", 42, 100, false, 0, 25},
      });
      snap.view = View::kMain;
      snap.tab = MainTab::kAchievements;
      snap.focus = kAchievementEntry;
      snap.achievement_cursor = 1;
      snap.achievements = ach;
      for (int lang : kLanguageOrder) {
        snap.language = lang;
        for (auto [width, height] : sizes) {
          auto vp = ComputeViewport(float(width), float(height));
          std::vector<Box> text_slots, opaque_boxes;
          bool ok = true;
          DrawMenuLayout(snap, vp.virt_w, "120 FPS / 120 SWAP", [&](Box b, uint32_t c) {
            ok &= (b.x0 >= 0 && b.y0 >= 0 && b.x1 <= vp.virt_w && b.y1 <= vp.virt_h);
            if (c == Rgba(21, 5, 8, 255)) opaque_boxes.push_back(b);
          }, [](auto...) {}, [&](Box b, std::string_view l, float size, uint32_t, Align align) {
            ok &= (b.x0 >= 0 && b.y0 >= 0 && b.x1 <= vp.virt_w && b.y1 <= vp.virt_h);
            if (l.empty()) return;
            float adv = 0;
            for (size_t i = 0; i < l.size();) adv += pack.GlyphForCodepoint(dwg2::ui_assets::NextUtf8Codepoint(l, i)).advance;
            auto pl = PlaceText(b, adv, size, align);
            Box fit{pl.x, pl.y, pl.x + adv * pl.scale, pl.y + 28.0f * pl.scale};
            for (const auto& o : text_slots) ok &= (fit.x1 <= o.x0 || o.x1 <= fit.x0 || fit.y1 <= o.y0 || o.y1 <= fit.y0);
            text_slots.push_back(fit);
          }, [](auto...) {}, [&](dwg2::ui_assets::TexId, Box, Box, uint32_t) { return true; });
          CHECK(ok);
          const float rail = vp.virt_w / 3.0f;
          const float left = (vp.virt_w - std::min(vp.virt_w - 64.0f, 1184.0f)) * 0.5f + 26.0f;
          CHECK(std::any_of(opaque_boxes.begin(), opaque_boxes.end(), [&](Box b) {
            return (left + rail) * 0.5f >= b.x0 && (left + rail) * 0.5f <= b.x1 && 470.0f >= b.y0 && 470.0f <= b.y1;
          }));
        }
      }
    }
  }

  // dwg2::voice: redirect path matching, LINKDATA.ANS validation, base-region detection, and FMV live toggle.
  {
    CHECK(dwg2::voice::IsVoiceArchiveRelPath("data\\LINKDATA.ANS"));
    CHECK(dwg2::voice::IsVoiceArchiveRelPath("/data/linkdata.ans"));
    CHECK(!dwg2::voice::IsVoiceArchiveRelPath("Res\\Movie\\EOF01.wmv"));
    CHECK(dwg2::voice::IsMovieRelPath("Res\\Movie\\EOF01.wmv"));
    CHECK(dwg2::voice::IsMovieRelPath("res/movie/GSC01.WMV"));
    CHECK(!dwg2::voice::IsMovieRelPath("data\\LINKDATA.ANS"));
    CHECK(dwg2::voice::IsJpAudioRedirectRelPath("data\\LINKDATA.ANS"));
    CHECK(dwg2::voice::IsJpAudioRedirectRelPath("Res\\Movie\\EOF01.wmv"));
    CHECK(!dwg2::voice::IsJpAudioRedirectRelPath(""));
    CHECK(!dwg2::voice::IsJpAudioRedirectRelPath("data\\LINKDATA.BNS"));
    CHECK(!dwg2::voice::IsJpAudioRedirectRelPath("..\\jp-audio\\data\\LINKDATA.ANS"));
    CHECK(!dwg2::voice::IsJpAudioRedirectRelPath("Res\\Movie\\note.txt"));
    CHECK(!dwg2::voice::IsJpAudioRedirectRelPath("Res\\Movie\\.wmv"));

    const auto root = std::filesystem::temp_directory_path() / L"dwg2_voice_control_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    const auto ans_path = root / "jp-audio" / "data" / "LINKDATA.ANS";
    const auto base_ans = root / "game-data" / "data" / "LINKDATA.ANS";
    std::filesystem::create_directories(ans_path.parent_path(), ec);
    std::filesystem::create_directories(base_ans.parent_path(), ec);

    // Absent LINKDATA.ANS -> Configure(kJapanese) falls back to English; FMVs disabled until extracted.
    CHECK(!dwg2::voice::ValidateJpLinkdataAns(ans_path));
    dwg2::voice::Configure(dwg2::voice::kJapanese, root, dwg2::voice::kJapanese);
    CHECK(dwg2::voice::BaseRegion() == dwg2::voice::kEnglish);
    CHECK(!dwg2::voice::JpAvailable() && !dwg2::voice::AltVoiceAvailable());
    CHECK(dwg2::voice::ActiveLanguage() == dwg2::voice::kEnglish);
    CHECK(!dwg2::voice::AltFmvExtracted() && dwg2::voice::ActiveFmvLanguage() == dwg2::voice::kEnglish);
    CHECK(!dwg2::voice::ShouldRedirectToJp() && !dwg2::voice::ShouldRedirectVoice());
    CHECK(!dwg2::voice::ShouldRedirectFmv());

    // Valid synthetic LINKDATA.ANS header (0x1EDE/776/2048/0) + 776 valid entries.
    std::vector<uint8_t> ans(8192 + 16, 0);
    auto put_be32 = [&](size_t off, uint32_t v) {
      ans[off + 0] = uint8_t(v >> 24);
      ans[off + 1] = uint8_t(v >> 16);
      ans[off + 2] = uint8_t(v >> 8);
      ans[off + 3] = uint8_t(v);
    };
    put_be32(0, 0x1EDEu);
    put_be32(4, 776u);
    put_be32(8, 2048u);
    put_be32(12, 0u);
    for (uint32_t i = 0; i < 776u; ++i) {
      put_be32(16u + size_t(i) * 8u, 4u);
      put_be32(16u + size_t(i) * 8u + 4u, 16u);
    }
    {
      std::ofstream out(ans_path, std::ios::binary | std::ios::trunc);
      out.write(reinterpret_cast<const char*>(ans.data()), std::streamsize(ans.size()));
    }
    CHECK(dwg2::voice::ValidateJpLinkdataAns(ans_path));
    dwg2::voice::Configure(dwg2::voice::kJapanese, root, dwg2::voice::kFmvAuto);
    CHECK(dwg2::voice::JpAvailable() && dwg2::voice::ActiveLanguage() == dwg2::voice::kJapanese);
    CHECK(dwg2::voice::ShouldRedirectToJp() && dwg2::voice::ShouldRedirectVoice());
    CHECK(dwg2::voice::JpAudioRoot() == (root / "jp-audio"));
    CHECK(!dwg2::voice::AltFmvExtracted() && !dwg2::voice::ShouldRedirectFmv());
    // SetActiveFmvLanguage must stay clamped when !AltFmvExtracted().
    dwg2::voice::SetActiveFmvLanguage(dwg2::voice::kJapanese);
    CHECK(dwg2::voice::ActiveFmvLanguage() == dwg2::voice::kEnglish && !dwg2::voice::ShouldRedirectFmv());

    // Add a non-empty .wmv in jp-audio/Res/Movie -> AltFmvExtracted() true, live toggle works!
    std::filesystem::create_directories(root / "jp-audio" / "Res" / "Movie", ec);
    {
      std::ofstream wmv(root / "jp-audio" / "Res" / "Movie" / "EOF01.wmv", std::ios::binary | std::ios::trunc);
      wmv << "WMV";
    }
    CHECK(dwg2::voice::HasExtractedMovies(root, dwg2::voice::kJapanese));
    dwg2::voice::Configure(dwg2::voice::kEnglish, root, dwg2::voice::kJapanese);
    CHECK(dwg2::voice::AltFmvExtracted() && dwg2::voice::ActiveFmvLanguage() == dwg2::voice::kJapanese);
    CHECK(dwg2::voice::ShouldRedirectFmv() && !dwg2::voice::ShouldRedirectVoice());
    dwg2::voice::SetActiveFmvLanguage(dwg2::voice::kEnglish);
    CHECK(dwg2::voice::ActiveFmvLanguage() == dwg2::voice::kEnglish && !dwg2::voice::ShouldRedirectFmv());
    dwg2::voice::SetActiveFmvLanguage(dwg2::voice::kJapanese);
    CHECK(dwg2::voice::ActiveFmvLanguage() == dwg2::voice::kJapanese && dwg2::voice::ShouldRedirectFmv());

    // JP-base detection via slot 56 tag (0x0a03131d).
    {
      auto jp_base = ans;
      jp_base[8192 + 4] = 0x0au;
      jp_base[8192 + 5] = 0x03u;
      jp_base[8192 + 6] = 0x13u;
      jp_base[8192 + 7] = 0x1du;
      std::ofstream out(base_ans, std::ios::binary | std::ios::trunc);
      out.write(reinterpret_cast<const char*>(jp_base.data()), std::streamsize(jp_base.size()));
    }
    CHECK(dwg2::voice::DetectBaseRegion(root) == dwg2::voice::kJapanese);
    dwg2::voice::Configure(dwg2::voice::kFmvAuto, root, dwg2::voice::kFmvAuto);
    CHECK(dwg2::voice::BaseRegion() == dwg2::voice::kJapanese);
    CHECK(dwg2::voice::ActiveLanguage() == dwg2::voice::kJapanese);
    CHECK(dwg2::voice::ActiveFmvLanguage() == dwg2::voice::kJapanese);
    CHECK(!dwg2::voice::AltVoiceAvailable() && !dwg2::voice::AltFmvExtracted());

    // Corrupt magic & truncated file rejection.
    ans[3] = 0;
    {
      std::ofstream out(ans_path, std::ios::binary | std::ios::trunc);
      out.write(reinterpret_cast<const char*>(ans.data()), std::streamsize(ans.size()));
    }
    CHECK(!dwg2::voice::ValidateJpLinkdataAns(ans_path));
    {
      std::ofstream out(ans_path, std::ios::binary | std::ios::trunc);
      out.write(reinterpret_cast<const char*>(ans.data()), 4096);
    }
    CHECK(!dwg2::voice::ValidateJpLinkdataAns(ans_path));

    // FindRegionIso checks app_root/game/ first, skips unrelated dirs (bin/, cache/),
    // and ExtractMoviesFromIso emits monotonic progress and cleans up .tmp on cancel.
    {
      auto make_synthetic_jp_iso = [&](const std::filesystem::path& iso_path) {
        std::filesystem::create_directories(iso_path.parent_path(), ec);
        constexpr uint32_t kSec = 2048u;
        constexpr uint32_t kASize = 1572864u;  // 1.5 MiB (multi-chunk)
        constexpr uint32_t kBSize = 524288u;   // 512 KiB
        std::vector<uint8_t> img(1066u * kSec, 0);
        auto put_le32 = [&](size_t off, uint32_t v) {
          img[off + 0] = uint8_t(v);
          img[off + 1] = uint8_t(v >> 8);
          img[off + 2] = uint8_t(v >> 16);
          img[off + 3] = uint8_t(v >> 24);
        };
        auto put_le16 = [&](size_t off, uint16_t v) {
          img[off + 0] = uint8_t(v);
          img[off + 1] = uint8_t(v >> 8);
        };
        auto put_node = [&](size_t off, uint16_t left, uint16_t right, uint32_t sec,
                            uint32_t sz, uint8_t attr, const char* name) {
          put_le16(off + 0, left);
          put_le16(off + 2, right);
          put_le32(off + 4, sec);
          put_le32(off + 8, sz);
          img[off + 12] = attr;
          const size_t nlen = std::strlen(name);
          img[off + 13] = uint8_t(nlen);
          std::memcpy(&img[off + 14], name, nlen);
        };
        std::memcpy(&img[0x10000], "MICROSOFT*XBOX*MEDIA", 20);
        put_le32(0x10014, 33u);
        put_le32(0x10018, 48u);
        put_node(33u * kSec, 0, 6, 34u, 32u, 0x10u, "data");
        put_node(33u * kSec + 24, 0, 0, 35u, 32u, 0x10u, "Res");
        put_node(34u * kSec, 0, 0, 36u, 8208u, 0x00u, "LINKDATA.ANS");
        put_node(35u * kSec, 0, 0, 41u, 64u, 0x10u, "Movie");
        put_node(41u * kSec, 0, 6, 42u, kASize, 0x00u, "A.wmv");
        put_node(41u * kSec + 24, 0, 0, 810u, kBSize, 0x00u, "B.wmv");

        auto jp_ans = ans;
        jp_ans[0] = 0x00u;
        jp_ans[1] = 0x00u;
        jp_ans[2] = 0x1Eu;
        jp_ans[3] = 0xDEu;
        jp_ans[8192 + 4] = 0x0Au;
        jp_ans[8192 + 5] = 0x03u;
        jp_ans[8192 + 6] = 0x13u;
        jp_ans[8192 + 7] = 0x1Du;
        std::memcpy(&img[36u * kSec], jp_ans.data(), jp_ans.size());
        std::memset(&img[42u * kSec], 0xA5, kASize);
        std::memset(&img[810u * kSec], 0x5B, kBSize);

        std::ofstream iso_out(iso_path, std::ios::binary | std::ios::trunc);
        iso_out.write(reinterpret_cast<const char*>(img.data()), std::streamsize(img.size()));
        CHECK(bool(iso_out));
        // Reciprocal Friendship (Todo #49): independent clamping, met-flag visibility, non-playable guard,
  // probe recovery at cap/floor, BatchWriter mode=0/1, and MissionTracker snapshot/abort rules.
  {
    namespace rf = dwg2::reciprocal_friendship;
    CHECK(rf::ClampAffinity(-50) == 0u && rf::ClampAffinity(1500) == 1000u && rf::ClampAffinity(500) == 500u);
    CHECK(rf::AffinityTier(199) == 0 && rf::AffinityTier(200) == 1 && rf::AffinityTier(799) == 5 && rf::AffinityTier(800) == 6);
    CHECK(rf::CanMirrorPair(6, 21, 72));
    CHECK(!rf::CanMirrorPair(6, 6, 72));   // self
    CHECK(!rf::CanMirrorPair(6, 59, 72));  // non-playable target-only NPC
    CHECK(!rf::CanMirrorPair(59, 6, 72));  // non-playable subject
    CHECK(!rf::CanMirrorPair(6, 39, 30));  // out of active count

    uint16_t ra = 0;
    uint8_t rf_out = 0;
    // Forward at cap (1000) with +47 effective delta still gives +47 to reverse + sets met bit (0x08).
    CHECK(rf::ApplyReverseDelta(500u, 0x30u, 47, ra, rf_out));
    CHECK(ra == 547u && rf_out == 0x38u);
    // Negative delta (shootdown -39) mirrors symmetrically and clamps at 0.
    CHECK(rf::ApplyReverseDelta(500u, 0x30u, -39, ra, rf_out));
    CHECK(ra == 461u && rf_out == 0x38u);
    CHECK(rf::ApplyReverseDelta(20u, 0x10u, -39, ra, rf_out));
    CHECK(ra == 0u && rf_out == 0x18u);
    CHECK(rf::ApplyReverseDelta(980u, 0x30u, 47, ra, rf_out));
    CHECK(ra == 1000u && rf_out == 0x38u);
    CHECK(!rf::ApplyReverseDelta(500u, 0x30u, 0, ra, rf_out));
    // Promotion-safe Set (mode=1) does not demote an already-higher reverse bond.
    CHECK(rf::ApplyReverseSet(900u, 0x30u, 800, ra, rf_out));
    CHECK(ra == 900u && rf_out == 0x38u);
    CHECK(rf::ApplyReverseSet(500u, 0x30u, 800, ra, rf_out));
    CHECK(ra == 800u && rf_out == 0x38u);

    uint16_t tmp = 0;
    CHECK(rf::NeedsProbe(1000u, false, tmp) && tmp == 500u);
    CHECK(rf::NeedsProbe(0u, false, tmp) && tmp == 500u);
    CHECK(!rf::NeedsProbe(500u, false, tmp));
    CHECK(rf::NeedsProbe(998u, true, tmp) && tmp == 900u);
    CHECK(rf::NeedsProbe(10u, true, tmp) && tmp == 100u);
    CHECK(!rf::NeedsProbe(500u, true, tmp));

    // MissionTracker: snapshots at mission start (ignores mid-mission toggle), discards on abort/restart.
    rf::MissionTracker tr{};
    CHECK(tr.BeginOrResume(6, true, true));
    // Re-entering with working==saved and no pending deltas does not count as a fresh start.
    CHECK(!tr.BeginOrResume(6, true, true));
    tr.Accumulate(21, 27);
    tr.Accumulate(21, 4);
    tr.Accumulate(21, 47);
    // Mid-mission reinforcement while working!=saved keeps snapshot=true even if user toggles Off.
    CHECK(!tr.BeginOrResume(6, false, false));
    CHECK(tr.enabled_snapshot);
    // Abort/new mission (working==saved) resets accumulated deltas and picks up new setting!
    CHECK(tr.BeginOrResume(6, false, true));
    CHECK(!tr.enabled_snapshot && tr.pending_delta[21] == 0);
    // Aborting an enabled=false mission and starting a new mission with the same pilot resets to true.
    tr.Accumulate(12, 15);
    CHECK(tr.BeginOrResume(6, true, true));
    CHECK(tr.enabled_snapshot && tr.pending_delta[12] == 0);
    // ResetAll() clears an aborted enabled=false mission even if working!=saved on next entry.
    tr.ResetAll();
    CHECK(!tr.active);
    CHECK(tr.BeginOrResume(19, false, true));
    CHECK(!tr.enabled_snapshot);
    tr.ResetAll();
    CHECK(tr.BeginOrResume(19, true, false));
    CHECK(tr.enabled_snapshot);
    tr.ResetAll();
    // Next mission with On: commits accumulated deltas on victory.
    CHECK(tr.BeginOrResume(19, true, true));
    tr.Accumulate(12, 47);
    tr.Accumulate(14, -39);
    bool win_on = false;
    auto committed = tr.FinishVictory(win_on);
    CHECK(win_on && !tr.active && tr.has_last_mission && tr.last_mission_enabled);
    CHECK(committed[12] == 47 && committed[14] == -39);
  }
  return 0;
      };

      const auto iso_root = root / "iso_lookup";
      const auto iso_bin = iso_root / "bin" / "ignored.iso";
      const auto iso_top = iso_root / "top.iso";
      const auto iso_jp = iso_root / "jp-audio" / "jp.iso";
      const auto iso_game = iso_root / "game" / "game.iso";
      CHECK(make_synthetic_jp_iso(iso_bin) == 0);
      CHECK(dwg2::voice::FindRegionIso(iso_root, dwg2::voice::kJapanese).empty());
      CHECK(make_synthetic_jp_iso(iso_top) == 0);
      CHECK(dwg2::voice::FindRegionIso(iso_root, dwg2::voice::kJapanese) == iso_top);
      CHECK(make_synthetic_jp_iso(iso_jp) == 0);
      CHECK(dwg2::voice::FindRegionIso(iso_root, dwg2::voice::kJapanese) == iso_jp);
      CHECK(make_synthetic_jp_iso(iso_game) == 0);
      CHECK(dwg2::voice::FindRegionIso(iso_root, dwg2::voice::kJapanese) == iso_game);

      const auto movie_dest = root / "extract_ok" / "Res" / "Movie";
      struct ProgStep { uint64_t done, total; int fd, ft; };
      std::vector<ProgStep> steps;
      const int extracted = dwg2::voice::ExtractMoviesFromIso(
          iso_game, movie_dest,
          [&](uint64_t done, uint64_t total, int fd, int ft) {
            steps.push_back({done, total, fd, ft});
          });
      CHECK(extracted == 2);
      CHECK(steps.size() >= 4);
      CHECK(steps.front().done == 0 && steps.front().fd == 0 && steps.front().ft == 2);
      CHECK(steps.back().done == steps.back().total &&
            steps.back().total == 1572864ULL + 524288ULL &&
            steps.back().fd == 2 && steps.back().ft == 2);
      for (size_t i = 1; i < steps.size(); ++i) {
        CHECK(steps[i].done >= steps[i - 1].done);
        CHECK(steps[i].fd >= steps[i - 1].fd);
        CHECK(steps[i].total == steps[0].total && steps[i].ft == 2);
      }
      CHECK(std::filesystem::file_size(movie_dest / "A.wmv") == 1572864ULL);
      CHECK(std::filesystem::file_size(movie_dest / "B.wmv") == 524288ULL);

      // Cancellation during chunk copy deletes .tmp and returns 0.
      const auto cancel_dest = root / "extract_cancel" / "Res" / "Movie";
      std::atomic<bool> cancel_flag{false};
      const int cancelled = dwg2::voice::ExtractMoviesFromIso(
          iso_game, cancel_dest,
          [&](uint64_t done, uint64_t, int, int) {
            if (done > 0) cancel_flag.store(true);
          },
          &cancel_flag);
      CHECK(cancelled == 0);
      CHECK(!std::filesystem::exists(cancel_dest / "A.wmv.tmp"));
      CHECK(!std::filesystem::exists(cancel_dest / "A.wmv"));
      CHECK(!std::filesystem::exists(cancel_dest / "B.wmv"));
    }

    // View::kExtractingFmv blocks all input, updates progress 0% -> 50% -> 100%, and restores cleanly.
    {
      using namespace dwg2::recomp_menu;
      SetAudioState(0, 0, true, 0, false);
      SetOpen(true);
      BeginFmvExtraction();
      auto snap = Snapshot();
      CHECK(snap.open && snap.view == View::kExtractingFmv);
      CHECK(snap.fmv_extract_bytes_done == 0 && snap.fmv_extract_files_total == 0);

      UpdateFmvExtractionProgress(500, 1000, 3, 6);
      snap = Snapshot();
      CHECK(snap.fmv_extract_bytes_done == 500 && snap.fmv_extract_bytes_total == 1000 &&
            snap.fmv_extract_files_done == 3 && snap.fmv_extract_files_total == 6);

      // Keyboard (Esc, Enter, Backspace, F1 close), Gamepad (B, A, Back, Start, LT close),
      // Toggle(), MouseDown, MouseMove, and MouseWheel must all be ignored.
      Actions dummy_act;
      for (int key : {27, 13, 32, 8, 112}) {
        dwg2::input::Raw kb{};
        kb.keys[key] = true;
        HandleKeyboard(kb, 100, dummy_act);
      }
      for (int btn : {0, 1, 4, 6}) {
        dwg2::input::Raw gp{};
        gp.buttons[btn] = true;
        HandleGamepad(gp, 2, 110, dummy_act);
      }
      {
        dwg2::input::Raw gp_lt{};
        gp_lt.axes[4] = 1.0f;
        HandleGamepad(gp_lt, 2, 120, dummy_act);
      }
      Toggle();
      HandleMouseWheel(-1.0f);
      HandleMouseMove(200.0f, 200.0f, dummy_act);
      CHECK(!HandleMouseDown(200.0f, 200.0f, dummy_act, 130));
      snap = Snapshot();
      CHECK(snap.open && snap.view == View::kExtractingFmv);

      UpdateFmvExtractionProgress(1000, 1000, 6, 6);
      snap = Snapshot();
      CHECK(snap.fmv_extract_bytes_done == 1000 && snap.fmv_extract_files_done == 6);

      FinishFmvExtraction(true, 1, l10n::Get(1).toast_fmv_extract_ok, 200);
      snap = Snapshot({}, 250);
      CHECK(snap.open && snap.view == View::kMain && snap.focus == kFmvLanguage);
      CHECK(snap.alt_fmv_extracted && snap.fmv_language == 1 && snap.pending_fmv_language == 1);
      CHECK(snap.toast == l10n::Get(1).toast_fmv_extract_ok);
      SetOpen(false);
    }

    // View::kDownloadingHdPack blocks keyboard/gamepad/mouse/wheel input, renders cleanly, and restores on Finish.
    {
      using namespace dwg2::recomp_menu;
      SetHdPackState(false, false);
      SetOpen(true);
      BeginHdPackDownload();
      auto snap = Snapshot();
      CHECK(snap.open && snap.view == View::kDownloadingHdPack && snap.focus == kHdTextures);
      UpdateHdPackDownloadProgress(512ULL * 1024ULL * 1024ULL, 1024ULL * 1024ULL * 1024ULL);
      snap = Snapshot();
      CHECK(snap.hd_dl_bytes_done == 512ULL * 1024ULL * 1024ULL &&
            snap.hd_dl_bytes_total == 1024ULL * 1024ULL * 1024ULL);

      Actions dummy_act;
      for (int key : {27, 13, 32, 8, 112}) {
        dwg2::input::Raw kb{};
        kb.keys[key] = true;
        HandleKeyboard(kb, 200, dummy_act);
      }
      for (int btn : {0, 1, 4, 6}) {
        dwg2::input::Raw gp{};
        gp.buttons[btn] = true;
        HandleGamepad(gp, 2, 210, dummy_act);
      }
      {
        dwg2::input::Raw gp_lt{};
        gp_lt.axes[4] = 1.0f;
        HandleGamepad(gp_lt, 2, 220, dummy_act);
      }
      Toggle();
      HandleMouseWheel(-1.0f);
      HandleMouseMove(200.0f, 200.0f, dummy_act);
      CHECK(!HandleMouseDown(200.0f, 200.0f, dummy_act, 230));
      snap = Snapshot();
      CHECK(snap.open && snap.view == View::kDownloadingHdPack);

      bool saw_dl_title = false, saw_dl_pct = false;
      std::vector<HitRect> dl_hits;
      DrawMenuLayout(snap, 1280.0f, "", [](Box, uint32_t) {}, [](auto...) {},
                     [&](Box, std::string_view text, float, uint32_t, Align) {
                       if (text == l10n::Get(snap.language).hd_downloading_title) {
                         saw_dl_title = true;
                       }
                       if (text == "50% (512 / 1024 MB)") saw_dl_pct = true;
                     },
                     [&](Box box, int id, int sub) {
                       dl_hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
                     });
      CHECK(saw_dl_title && saw_dl_pct && dl_hits.empty());

      FinishHdPackDownload(true, true, l10n::Get(1).toast_hd_download_ok, 300);
      snap = Snapshot({}, 320);
      CHECK(snap.open && snap.view == View::kMain && snap.focus == kHdTextures);
      CHECK(snap.hd_pack_available && snap.hd_textures);
      CHECK(snap.toast == l10n::Get(1).toast_hd_download_ok);
      SetHdPackState(false, false);
      SetOpen(false);
    }

    // Symmetric dual-slot voice/FMV detection, DWG2_GAME_DATA_ROOT priority, and Jp/EnGameAvailable.
    {
      const auto slot_root = root / "dual_slot";
      const auto gd = slot_root / "game-data";
      const auto gd_jp = slot_root / "game-data-jp";
      std::filesystem::create_directories(gd / "data", ec);
      std::filesystem::create_directories(gd_jp / "data", ec);
      std::filesystem::create_directories(gd_jp / "Res" / "Movie", ec);
      {
        auto en_ans = ans;
        en_ans[0] = 0x00u; en_ans[1] = 0x00u; en_ans[2] = 0x1Eu; en_ans[3] = 0xDEu;
        en_ans[8192 + 4] = 0x0Cu; en_ans[8192 + 5] = 0x11u;
        en_ans[8192 + 6] = 0x0Au; en_ans[8192 + 7] = 0x23u;
        std::ofstream out(gd / "data" / "LINKDATA.ANS", std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(en_ans.data()), std::streamsize(en_ans.size()));
      }
      {
        auto jp_ans = ans;
        jp_ans[0] = 0x00u; jp_ans[1] = 0x00u; jp_ans[2] = 0x1Eu; jp_ans[3] = 0xDEu;
        jp_ans[8192 + 4] = 0x0Au; jp_ans[8192 + 5] = 0x03u;
        jp_ans[8192 + 6] = 0x13u; jp_ans[8192 + 7] = 0x1Du;
        std::ofstream out(gd_jp / "data" / "LINKDATA.ANS", std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(jp_ans.data()), std::streamsize(jp_ans.size()));
      }
      {
        std::ofstream wmv(gd_jp / "Res" / "Movie" / "OP01.wmv", std::ios::binary | std::ios::trunc);
        wmv << "WMV";
      }
      {
        std::ofstream xex(gd / "default.xex", std::ios::binary | std::ios::trunc);
        xex << "XEX2";
      }
      {
        std::ofstream xex(gd_jp / "default.xex", std::ios::binary | std::ios::trunc);
        xex << "XEX2";
      }
      SetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", nullptr);
      CHECK(dwg2::voice::DetectBaseRegion(slot_root) == dwg2::voice::kEnglish);
      dwg2::voice::Configure(dwg2::voice::kJapanese, slot_root, dwg2::voice::kJapanese);
      CHECK(dwg2::voice::AltVoiceAvailable() && dwg2::voice::AltVoiceRoot() == gd_jp);
      CHECK(dwg2::voice::ShouldRedirectVoice());
      CHECK(dwg2::voice::AltFmvExtracted() && dwg2::voice::AltMoviesRoot() == gd_jp);
      CHECK(dwg2::voice::ShouldRedirectFmv());
      CHECK(dwg2::voice::JpGameAvailable() && dwg2::voice::EnGameAvailable());

      // DWG2_GAME_DATA_ROOT pointing at game-data-jp/ overrides game-data/ for both base region and BNS lookup.
      SetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", gd_jp.c_str());
      CHECK(dwg2::voice::DetectBaseRegion(slot_root) == dwg2::voice::kJapanese);
      dwg2::voice::Configure(dwg2::voice::kEnglish, slot_root, dwg2::voice::kFmvAuto);
      CHECK(dwg2::voice::BaseRegion() == dwg2::voice::kJapanese);
      CHECK(dwg2::voice::AltVoiceAvailable() && dwg2::voice::AltVoiceRoot() == gd);
      CHECK(dwg2::voice::ShouldRedirectVoice());
      CHECK(!dwg2::voice::AltFmvExtracted());
      SetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", nullptr);

      // ApplyLanguageAndRestart: Western -> JP resets fmv_language to Auto (-1) so JP uses Japanese FMVs.
      {
        const auto lang_ini = slot_root / "settings_lang_switch.ini";
        {
          std::ofstream out(lang_ini, std::ios::binary | std::ios::trunc);
          out << "[general]\nlanguage = 1\nvoice_language = 0\nfmv_language = 0\n";
        }
        SetEnvironmentVariableW(L"DWG2_RESTART_EVENT", nullptr);
        dwg2::controls::active_language.store(dwg2::recomp_menu::kLangEnglish);
        dwg2::voice::Configure(dwg2::voice::kEnglish, slot_root, dwg2::voice::kEnglish);
        CHECK(dwg2::voice::BaseRegion() == dwg2::voice::kEnglish);

        const std::string toast = dwg2::controls::ApplyLanguageAndRestart(
            nullptr, dwg2::recomp_menu::kLangJapanese, lang_ini);
        CHECK(toast == dwg2::recomp_menu::l10n::Get(dwg2::recomp_menu::kLangEnglish).toast_lang_saved_no_launcher);

        dwg2::settings::Document doc;
        CHECK(dwg2::settings::Read(lang_ini, doc));
        CHECK(doc.Get("general", "language") == "2");
        CHECK(doc.Get("general", "voice_language") == "1");
        CHECK(doc.Get("general", "fmv_language") == "-1");

        // Post-restart JP boot with fmv_language = -1 resolves to Japanese FMVs with no alt-FMV redirect.
        SetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", gd_jp.c_str());
        dwg2::voice::Configure(std::stoi(doc.Get("general", "voice_language")), slot_root,
                               std::stoi(doc.Get("general", "fmv_language")));
        CHECK(dwg2::voice::BaseRegion() == dwg2::voice::kJapanese);
        CHECK(dwg2::voice::ActiveLanguage() == dwg2::voice::kJapanese);
        CHECK(dwg2::voice::ActiveFmvLanguage() == dwg2::voice::kJapanese);
        CHECK(!dwg2::voice::ShouldRedirectFmv());

        // Switching JP -> Western preserves explicit voice/fmv choices while updating text language.
        dwg2::controls::active_language.store(dwg2::recomp_menu::kLangJapanese);
        CHECK(dwg2::controls::ApplyLanguageAndRestart(
                  nullptr, dwg2::recomp_menu::kLangEnglish, lang_ini) ==
              dwg2::recomp_menu::l10n::Get(dwg2::recomp_menu::kLangJapanese).toast_lang_saved_no_launcher);
        CHECK(dwg2::settings::Read(lang_ini, doc));
        CHECK(doc.Get("general", "language") == "1");
        CHECK(doc.Get("general", "voice_language") == "1");
        CHECK(doc.Get("general", "fmv_language") == "-1");

        // Switching Western -> another Western language preserves existing voice/fmv overrides.
        SetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", nullptr);
        {
          std::ofstream out(lang_ini, std::ios::binary | std::ios::trunc);
          out << "[general]\nlanguage = 1\nvoice_language = 0\nfmv_language = 0\n";
        }
        dwg2::controls::active_language.store(dwg2::recomp_menu::kLangEnglish);
        dwg2::voice::Configure(dwg2::voice::kEnglish, slot_root, dwg2::voice::kEnglish);
        CHECK(dwg2::controls::ApplyLanguageAndRestart(
                  nullptr, dwg2::recomp_menu::kLangFrench, lang_ini) ==
              dwg2::recomp_menu::l10n::Get(dwg2::recomp_menu::kLangEnglish).toast_lang_saved_no_launcher);
        CHECK(dwg2::settings::Read(lang_ini, doc));
        CHECK(doc.Get("general", "language") == "4");
        CHECK(doc.Get("general", "voice_language") == "0");
        CHECK(doc.Get("general", "fmv_language") == "0");
      }
    }

    std::filesystem::remove_all(root, ec);
  }

  // Real USA BNS[1247] + real JP BNS[1212] (streamed from local JP ISO) + 100% 6-language glyph check.
  {
    auto verify_all_6_languages = [&](const dwg2::ui_assets::AssetPack& pack,
                                      uint32_t toggle_width) -> bool {
      if (!pack.from_game_data) {
        std::fprintf(stderr, "verify_all_6_languages: !from_game_data\n");
        return false;
      }
      if (pack.textures[dwg2::ui_assets::kTexFont].width != 512 ||
          pack.textures[dwg2::ui_assets::kTexFont].height != 512) return false;
      if (pack.textures[dwg2::ui_assets::kTexFontJis0].width != 1024 ||
          pack.textures[dwg2::ui_assets::kTexFontJis0].height != 1024) return false;
      if (pack.textures[dwg2::ui_assets::kTexFontJis1].width != 1024 ||
          pack.textures[dwg2::ui_assets::kTexFontJis1].height != 1024) return false;
      using namespace dwg2::ui_assets;
      auto has_image = [&](TexId id, uint32_t width, uint32_t height) {
        const auto& img = pack.textures[id];
        return img.width == width && img.height == height && img.rgba.size() == width * height * 4u;
      };
      if (!has_image(kTexGaugeSlot, 16, 16) || !has_image(kTexGaugeFill, 16, 8)) return false;
      for (auto id : {kTexOnActive, kTexOnIdle, kTexOffActive, kTexOffIdle}) {
        if (!has_image(id, toggle_width, 32)) return false;
      }
      if (pack.textures[kTexOnActive].rgba == pack.textures[kTexOnIdle].rgba ||
          pack.textures[kTexOffActive].rgba == pack.textures[kTexOffIdle].rgba) return false;

      auto check_sv = [&](std::string_view sv) -> bool {
        for (size_t i = 0; i < sv.size();) {
          const uint32_t cp = dwg2::ui_assets::NextUtf8Codepoint(sv, i);
          if (!pack.HasGlyph(cp)) {
            std::fprintf(stderr, "verify_all_6_languages: missing U+%04X\n", cp);
            return false;
          }
          const auto& g = pack.GlyphForCodepoint(cp);
          if (!g.valid || g.advance == 0) {
            std::fprintf(stderr, "verify_all_6_languages: invalid metric U+%04X\n", cp);
            return false;
          }
        }
        return true;
      };

      for (int lang : dwg2::recomp_menu::kLanguageOrder) {
        if (!check_sv(dwg2::recomp_menu::LanguageNativeName(lang))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::FormatClose(lang, dwg2::prompts::kXbox360))) return false;
        for (int pstyle : {dwg2::prompts::kKeyboard, dwg2::prompts::kPs5,
                           dwg2::prompts::kXbox360, dwg2::prompts::kSwitch}) {
          if (!check_sv(dwg2::recomp_menu::l10n::FormatTabs(lang, pstyle))) return false;
        }
        if (!check_sv(dwg2::recomp_menu::l10n::FormatFov(lang, 50))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::FormatDeadzone(lang, 15))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::FormatVersion(lang, "0.8.8-alpha"))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::VoiceLanguageName(lang, 0))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::VoiceLanguageName(lang, 1))) return false;
        const auto& s = dwg2::recomp_menu::l10n::Get(lang);
        for (const char* field : {
                 s.title_main, s.title_wizard, s.close_word, s.back, s.grp_file, s.grp_display,
                 s.grp_performance, s.grp_controls, s.grp_language, s.grp_about, s.restart,
                 s.tab_general, s.tab_controls, s.tab_hint, s.tab_hint_pad, s.grp_gameplay, s.reset_defaults, s.reset_defaults_title,
                 s.reset_defaults_body, s.toast_reset_ok, s.toast_reset_err,
                 s.pause, s.resume, s.quit_game, s.fullscreen, s.off, s.on, s.resolution,
                 s.applying_res, s.fov_default, s.fov_prefix, s.fov_mark_default, s.fov_mark_mid,
                 s.hd_textures,
                 s.frame_rate, s.uncapped, s.fps_note, s.fps_counter, s.vsync, s.turbo_mode,
                 s.reciprocal_friendship, s.reciprocal_note,
                 s.autosave, s.autosave_note,
                 s.button_prompts, s.prompt_auto, s.prompt_keyboard, s.configure_controls,
                 s.voice_language_label, s.fmv_language_label, s.voice_english, s.voice_japanese,
                 s.language_label, s.version_prefix, s.unknown, s.made_by, s.check_updates,
                 s.footer_hint, s.restart_title, s.quit_title, s.lang_restart_title,
                 s.fmv_extract_title, s.fmv_extracting_title, s.hd_download_title,
                 s.hd_downloading_title, s.region_switch_title,
                 s.unsaved_lost, s.lang_restart_body, s.voice_restart_body,
                 s.fmv_extract_jp_body, s.fmv_extract_en_body, s.fmv_extracting_body,
                 s.hd_download_body, s.hd_downloading_body,
                 s.region_switch_to_jp_body, s.region_switch_to_en_body, s.yes, s.no,
                 s.switch_and_restart, s.cancel, s.wiz_keyboard, s.wiz_press_input, s.wiz_hint,
                 s.wiz_waiting, s.wiz_deadzone_prefix, s.wiz_camera_y, s.wiz_camera_x,
                 s.wiz_cam_standard, s.wiz_cam_reverse, s.wiz_defaults, s.wiz_save,
                 s.toast_capture_kb, s.toast_capture_gp, s.toast_save_err, s.toast_saved_controls,
                 s.toast_cleared, s.toast_defaults, s.toast_cancelled, s.toast_updated,
                 s.toast_restart_launcher, s.toast_restart_err, s.toast_lang_saved_no_launcher,
                 s.toast_voice_saved_no_launcher, s.toast_update_launcher, s.toast_update_err,
                 s.toast_update_checking, s.toast_res_pending, s.toast_save_fullscreen_err,
                 s.toast_save_fov_err, s.toast_save_hd_err, s.toast_save_fps_err, s.toast_save_fps_counter_err,
                 s.toast_save_vsync_err, s.toast_save_turbo_err, s.toast_save_reciprocal_err, s.toast_save_autosave_err, s.toast_save_prompts_err,
                 s.toast_save_language_err, s.toast_save_voice_err, s.toast_save_fmv_err,
                 s.toast_jp_voices_missing, s.toast_en_voices_missing, s.toast_fmv_jp_iso_missing,
                 s.toast_fmv_usa_iso_missing, s.toast_fmv_extract_ok, s.toast_fmv_extract_err,
                 s.toast_hd_download_ok, s.toast_hd_download_err,
                 s.toast_jp_game_missing, s.toast_en_game_missing, s.bind_unbound,
                 s.bind_button_unknown, s.bind_axis_unknown, s.bind_dpad_up, s.bind_dpad_down,
                 s.bind_dpad_left, s.bind_dpad_right, s.bind_ls_x, s.bind_ls_y, s.bind_rs_x,
                 s.bind_rs_y, s.bind_space, s.bind_key_prefix}) {
          if (!check_sv(field)) return false;
        }
        for (const char* act_str : s.actions) {
          if (!check_sv(act_str)) return false;
        }
      }
      // Verify previously-missing JP ASCII & Latin-1 backfills all exist and have valid metrics.
      for (uint32_t cp : std::array<uint32_t, 22>{
               '%', '<', '>', '#', '$', ';', '[', ']', '_', '`', '{',
               '|', '}', '~', 0x00E9u, 0x00C4u, 0x00DFu, 0x00F1u, 0x00BFu, 0x00A1u, 0x0153u, 0x0152u}) {
        if (!pack.HasGlyph(cp)) return false;
      }
      return true;
    };

    std::error_code ec;
    const char* usa_bns_env = std::getenv("DWG2_TEST_USA_BNS");
    if (usa_bns_env && *usa_bns_env && std::filesystem::is_regular_file(usa_bns_env, ec)) {
      const auto usa_pack = dwg2::ui_assets::LoadPack(usa_bns_env);
      CHECK(verify_all_6_languages(usa_pack, 128));
      CHECK(usa_pack.GlyphForCodepoint(0x65E5u).tex_id == dwg2::ui_assets::kTexFontJis1); // 日 (idx 1480 >= 1296)
      CHECK(usa_pack.GlyphForCodepoint(0x8A9Eu).tex_id == dwg2::ui_assets::kTexFontJis0); // 語 (idx 762 < 1296)
    }

    const char* jp_iso_env = std::getenv("DWG2_TEST_JP_ISO");
    if (jp_iso_env && *jp_iso_env && std::filesystem::is_regular_file(jp_iso_env, ec)) {
      const std::filesystem::path jp_iso(jp_iso_env);
      std::ifstream iso_in(jp_iso, std::ios::binary);
      CHECK(bool(iso_in));
      const uint64_t iso_sz = std::filesystem::file_size(jp_iso, ec);
      dwg2::voice::detail::XdvdfsVolume vol;
      CHECK(dwg2::voice::detail::OpenXdvdfs(iso_in, iso_sz, vol));
      dwg2::voice::detail::XdvdfsEntry bns_ent;
      CHECK(dwg2::voice::detail::FindXdvdfsPath(iso_in, vol, {"data", "LINKDATA.BNS"}, bns_ent));
      const uint64_t bns_off = vol.game_offset + uint64_t(bns_ent.sector) * 2048ULL;
      auto read_jp_bns_entry = [&](uint32_t idx) -> std::vector<uint8_t> {
        uint8_t rec[8]{};
        iso_in.seekg(std::streamoff(bns_off + 16ULL + uint64_t(idx) * 8ULL), std::ios::beg);
        iso_in.read(reinterpret_cast<char*>(rec), 8);
        const uint32_t packed = dwg2::ui_assets::detail::ReadBE32(rec);
        const uint32_t size = dwg2::ui_assets::detail::ReadBE32(rec + 4);
        const uint64_t off = uint64_t(packed & 0x1FFFFFu) << 11;
        std::vector<uint8_t> buf(size);
        iso_in.seekg(std::streamoff(bns_off + off), std::ios::beg);
        iso_in.read(reinterpret_cast<char*>(buf.data()), std::streamsize(size));
        return buf;
      };
      const auto e1212 = read_jp_bns_entry(1212);
      const auto e1214 = read_jp_bns_entry(1214);
      const auto e1211 = read_jp_bns_entry(1211);
      CHECK(!e1212.empty() && !e1214.empty() && !e1211.empty());

      // Build a minimal 2490-entry synthetic JP LINKDATA.BNS containing real JP[1212] and JP[1214] to test LoadPack.
      const auto tmp_jp_bns = std::filesystem::temp_directory_path() / L"dwg2_real_jp_bns_test.bns";
      {
        const uint32_t kHdrBytes = 16u + 2490u * 8u;
        const uint32_t s1212 = (kHdrBytes + 2047u) / 2048u;
        const uint32_t s1214 = s1212 + uint32_t((e1212.size() + 2047u) / 2048u);
        const uint64_t total_sz = uint64_t(s1214) * 2048ULL + e1214.size();
        std::vector<uint8_t> bns_blob(total_sz, 0);
        auto put_be = [&](size_t at, uint32_t v) {
          bns_blob[at + 0] = uint8_t(v >> 24);
          bns_blob[at + 1] = uint8_t(v >> 16);
          bns_blob[at + 2] = uint8_t(v >> 8);
          bns_blob[at + 3] = uint8_t(v);
        };
        put_be(0, 7902u);
        put_be(4, 2490u);
        put_be(8, 2048u);
        put_be(16 + 1212 * 8, s1212);
        put_be(16 + 1212 * 8 + 4, uint32_t(e1212.size()));
        put_be(16 + 1214 * 8, s1214);
        put_be(16 + 1214 * 8 + 4, uint32_t(e1214.size()));
        std::memcpy(bns_blob.data() + uint64_t(s1212) * 2048ULL, e1212.data(), e1212.size());
        std::memcpy(bns_blob.data() + uint64_t(s1214) * 2048ULL, e1214.data(), e1214.size());
        std::ofstream out(tmp_jp_bns, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bns_blob.data()), std::streamsize(bns_blob.size()));
      }
      const auto jp_pack = dwg2::ui_assets::LoadPack(tmp_jp_bns);
      std::filesystem::remove(tmp_jp_bns, ec);
      CHECK(verify_all_6_languages(jp_pack, 64));

      // Verify real JP[1211] tex[0] (kind=4) & tex[1] (kind=6) fingerprints (BE ARGB -> BGRA as in Xenos k_8_8_8_8).
      auto g1t_to_bgra = [&](const std::vector<uint8_t>& g1t, uint32_t tidx, uint32_t w, uint32_t h) {
        const uint32_t head = dwg2::ui_assets::detail::ReadBE32(g1t.data() + 12);
        const uint32_t rel = dwg2::ui_assets::detail::ReadBE32(g1t.data() + head + tidx * 4u);
        const uint8_t* src = g1t.data() + head + rel + 8u;
        std::vector<uint8_t> out(size_t(w) * h * 4u);
        for (size_t i = 0; i < size_t(w) * h; ++i) {
          out[i * 4 + 0] = src[i * 4 + 3];
          out[i * 4 + 1] = src[i * 4 + 2];
          out[i * 4 + 2] = src[i * 4 + 1];
          out[i * 4 + 3] = src[i * 4 + 0];
        }
        return out;
      };
      const auto jp_shoulders = g1t_to_bgra(e1211, 0, 1024, 512);
      const auto jp_menu_icons = g1t_to_bgra(e1211, 1, 1024, 512);
      CHECK(dwg2::atlas::Identify(jp_shoulders, 1024, 512) == 4);
      CHECK(dwg2::atlas::Identify(jp_menu_icons, 1024, 512) == 6);

      // Verify FindLinkdataBns() prioritizes DWG2_GAME_DATA_ROOT over game-data/.
      {
        const auto env_dir = std::filesystem::temp_directory_path() / L"dwg2_find_bns_env_test";
        std::filesystem::create_directories(env_dir / "data", ec);
        {
          std::ofstream out(env_dir / "data" / "LINKDATA.BNS", std::ios::binary | std::ios::trunc);
          out << "TEST";
        }
        SetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", env_dir.c_str());
        CHECK(dwg2::ui_assets::FindLinkdataBns() == (env_dir / "data" / "LINKDATA.BNS"));
        SetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", nullptr);
        std::filesystem::remove_all(env_dir, ec);
      }

      // Verify real JP[1214] sub[42] (offset 458512) BC3 hash after 16-bit Xenos GpuSwap.
      const uint32_t head42 = dwg2::ui_assets::detail::ReadBE32(e1214.data() + 458512u + 12u);
      const uint32_t rel42 = dwg2::ui_assets::detail::ReadBE32(e1214.data() + 458512u + head42);
      const uint8_t* raw42 = e1214.data() + 458512u + head42 + rel42 + 8u;
      std::vector<uint8_t> sw42(131072);
      for (size_t i = 0; i < 131072; i += 2) {
        sw42[i] = raw42[i + 1];
        sw42[i + 1] = raw42[i];
      }
      const auto h42 = dwg2::atlas::Hash(sw42);
      CHECK(h42.a == 0xc566bb65c1c5f3f2ULL && h42.b == 0x8bf355447c8ce185ULL);
#ifdef DWG2_HAS_PROMPT_PACK_PNG_TESTS
      {
        auto decode_png = [](const uint8_t* data, size_t sz, int& w, int& h) -> std::vector<uint8_t> {
          w = h = 0;
          if (!data || sz == 0) return {};
          int ch = 0;
          stbi_uc* p = stbi_load_from_memory(data, int(sz), &w, &h, &ch, 4);
          if (!p) return {};
          std::vector<uint8_t> out(p, p + size_t(w) * size_t(h) * 4);
          stbi_image_free(p);
          return out;
        };
        dwg2::keyboard::Bindings def_kb{}, def_kb_alt{};
        const auto kb_prof = dwg2::input::Defaults(0);
        for (int i = 0; i < 25; ++i) {
          def_kb[i] = kb_prof.bind[i].kind == 1 ? unsigned(kb_prof.bind[i].code) : 0u;
          def_kb_alt[i] = kb_prof.alternate[i].kind == 1 ? unsigned(kb_prof.alternate[i].code) : 0u;
        }
        dwg2::prompt_packs::GamepadBindings def_gp{};
        const auto xb_prof = dwg2::input::Defaults(2);
        for (int i = 0; i < 25; ++i) {
          def_gp.kind[i] = xb_prof.bind[i].kind;
          def_gp.code[i] = xb_prof.bind[i].code;
          def_gp.sign[i] = xb_prof.bind[i].sign;
        }
        auto jp_icons_ps5 = jp_menu_icons;
        CHECK(dwg2::atlas::ApplyJpMenuIcons(jp_icons_ps5, 1024, 512, [&](std::vector<uint8_t>& staged) {
          return dwg2::prompt_packs::ApplyPromptAtlas(
              staged, 1024, 512, 3, dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, def_gp);
        }));
        CHECK(jp_icons_ps5 != jp_menu_icons);
        auto sw42_xb = sw42;
        CHECK(dwg2::prompt_packs::ApplyControllerDiagram(
            dwg2::prompts::kXbox360, decode_png, {}, def_kb, def_kb_alt, sw42_xb));
        CHECK(sw42_xb == sw42); // Native JP diagram untouched on Xbox 360 style
        auto sw42_ps5 = sw42;
        CHECK(dwg2::prompt_packs::ApplyControllerDiagram(
            dwg2::prompts::kPs5, decode_png, {}, def_kb, def_kb_alt, sw42_ps5));
        CHECK(sw42_ps5 != sw42);
      }
#endif
    }
  }
  // Reciprocal Friendship (Todo #49): independent clamping, met-flag visibility, non-playable guard,
  // probe recovery at cap/floor, BatchWriter mode=0/1, and MissionTracker snapshot/abort rules.
  {
    namespace rf = dwg2::reciprocal_friendship;
    CHECK(rf::ClampAffinity(-50) == 0u && rf::ClampAffinity(1500) == 1000u && rf::ClampAffinity(500) == 500u);
    CHECK(rf::AffinityTier(199) == 0 && rf::AffinityTier(200) == 1 && rf::AffinityTier(799) == 5 && rf::AffinityTier(800) == 6);
    CHECK(rf::CanMirrorPair(6, 21, 72));
    CHECK(!rf::CanMirrorPair(6, 6, 72));   // self
    CHECK(!rf::CanMirrorPair(6, 59, 72));  // non-playable target-only NPC
    CHECK(!rf::CanMirrorPair(59, 6, 72));  // non-playable subject
    CHECK(!rf::CanMirrorPair(6, 39, 30));  // out of active count

    uint16_t ra = 0;
    uint8_t rf_out = 0;
    // Forward at cap (1000) with +47 effective delta still gives +47 to reverse + sets met bit (0x08).
    CHECK(rf::ApplyReverseDelta(500u, 0x30u, 47, ra, rf_out));
    CHECK(ra == 547u && rf_out == 0x38u);
    // Negative delta (shootdown -39) mirrors symmetrically and clamps at 0.
    CHECK(rf::ApplyReverseDelta(500u, 0x30u, -39, ra, rf_out));
    CHECK(ra == 461u && rf_out == 0x38u);
    CHECK(rf::ApplyReverseDelta(20u, 0x10u, -39, ra, rf_out));
    CHECK(ra == 0u && rf_out == 0x18u);
    CHECK(rf::ApplyReverseDelta(980u, 0x30u, 47, ra, rf_out));
    CHECK(ra == 1000u && rf_out == 0x38u);
    CHECK(!rf::ApplyReverseDelta(500u, 0x30u, 0, ra, rf_out));
    // Promotion-safe Set (mode=1) does not demote an already-higher reverse bond.
    CHECK(rf::ApplyReverseSet(900u, 0x30u, 800, ra, rf_out));
    CHECK(ra == 900u && rf_out == 0x38u);
    CHECK(rf::ApplyReverseSet(500u, 0x30u, 800, ra, rf_out));
    CHECK(ra == 800u && rf_out == 0x38u);

    uint16_t tmp = 0;
    CHECK(rf::NeedsProbe(1000u, false, tmp) && tmp == 500u);
    CHECK(rf::NeedsProbe(0u, false, tmp) && tmp == 500u);
    CHECK(!rf::NeedsProbe(500u, false, tmp));
    CHECK(rf::NeedsProbe(998u, true, tmp) && tmp == 900u);
    CHECK(rf::NeedsProbe(10u, true, tmp) && tmp == 100u);
    CHECK(!rf::NeedsProbe(500u, true, tmp));

    // MissionTracker: snapshots at mission start (ignores mid-mission toggle), discards on abort/restart.
    rf::MissionTracker tr{};
    CHECK(tr.BeginOrResume(6, true, true));
    // Re-entering with working==saved and no pending deltas does not count as a fresh start.
    CHECK(!tr.BeginOrResume(6, true, true));
    tr.Accumulate(21, 27);
    tr.Accumulate(21, 4);
    tr.Accumulate(21, 47);
    // Mid-mission reinforcement while working!=saved keeps snapshot=true even if user toggles Off.
    CHECK(!tr.BeginOrResume(6, false, false));
    CHECK(tr.enabled_snapshot);
    // Abort/new mission (working==saved) resets accumulated deltas and picks up new setting!
    CHECK(tr.BeginOrResume(6, false, true));
    CHECK(!tr.enabled_snapshot && tr.pending_delta[21] == 0);
    // Aborting an enabled=false mission and starting a new mission with the same pilot resets to true.
    tr.Accumulate(12, 15);
    CHECK(tr.BeginOrResume(6, true, true));
    CHECK(tr.enabled_snapshot && tr.pending_delta[12] == 0);
    // ResetAll() clears an aborted enabled=false mission even if working!=saved on next entry.
    tr.ResetAll();
    CHECK(!tr.active);
    CHECK(tr.BeginOrResume(19, false, true));
    CHECK(!tr.enabled_snapshot);
    tr.ResetAll();
    CHECK(tr.BeginOrResume(19, true, false));
    CHECK(tr.enabled_snapshot);
    tr.ResetAll();
    // Next mission with On: commits accumulated deltas on victory.
    CHECK(tr.BeginOrResume(19, true, true));
    tr.Accumulate(12, 47);
    tr.Accumulate(14, -39);
    bool win_on = false;
    auto committed = tr.FinishVictory(win_on);
    CHECK(win_on && !tr.active && tr.has_last_mission && tr.last_mission_enabled);
    CHECK(committed[12] == 47 && committed[14] == -39);
  }

  // dwg2::hd_pack binary .hdpack roundtrip (raw + Zstd), lookup, and corrupt-header rejection.
  {
    namespace hp = dwg2::hd_pack;
    static_assert(sizeof(hp::PackHeader) == 64);
    static_assert(sizeof(hp::PackEntry) == 64);

    // 256-byte pattern ((i*7 ^ 0xA5) & 0xFF) * 4, Zstd-compressed (83 bytes).
    static constexpr uint8_t kZstdPayload[83] = {
        0x28, 0xb5, 0x2f, 0xfd, 0x60, 0x00, 0x00, 0x4d, 0x02, 0x00, 0x04, 0x04, 0xa5, 0xa2,
        0xab, 0xb0, 0xb9, 0x86, 0x8f, 0x94, 0x9d, 0x9a, 0xe3, 0xe8, 0xf1, 0xfe, 0xc7, 0xcc,
        0xd5, 0xd2, 0xdb, 0x20, 0x29, 0x36, 0x3f, 0x04, 0x0d, 0x0a, 0x13, 0x18, 0x61, 0x6e,
        0x77, 0x7c, 0x45, 0x42, 0x4b, 0x50, 0x59, 0xa6, 0xaf, 0xb4, 0xbd, 0xba, 0x83, 0x88,
        0x91, 0x9e, 0xe7, 0xec, 0xf5, 0xf2, 0xfb, 0xc0, 0xc9, 0xd6, 0xdf, 0x24, 0x2d, 0x2a,
        0x33, 0x38, 0x01, 0x0e, 0x17, 0x1c, 0x01, 0x00, 0x40, 0x6f, 0xa0, 0x42, 0x14};
    std::vector<uint8_t> zstd_expected(256);
    for (size_t i = 0; i < 256; ++i) zstd_expected[i] = uint8_t(((i & 63u) * 7u) ^ 0xA5u);

    std::vector<uint8_t> raw_expected(1024);
    for (size_t i = 0; i < raw_expected.size(); ++i) raw_expected[i] = uint8_t((i * 13u + 5u) & 0xFFu);

    const auto root = std::filesystem::temp_directory_path() / L"dwg2_hdpack_roundtrip_test";
    const auto hd_dir = root / L"hd-textures";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    CHECK(std::filesystem::create_directories(hd_dir, ec));
    CHECK(!hp::HasInstalledPack(root));

    hp::PackHeader hdr{};
    std::memcpy(hdr.magic, hp::kMagic, sizeof(hp::kMagic));
    hdr.version = hp::kVersion;
    hdr.entry_count = 2;
    hdr.index_offset = sizeof(hp::PackHeader);
    hdr.data_offset = sizeof(hp::PackHeader) + 2u * sizeof(hp::PackEntry);

    hp::PackEntry entries[2]{};
    entries[0].fnv1a_a = 0x1122334455667788ULL;
    entries[0].fnv1a_b = 0x99AABBCCDDEEFF00ULL;
    entries[0].native_width = 4;
    entries[0].native_height = 4;
    entries[0].hd_width = 16;
    entries[0].hd_height = 16;
    entries[0].xenos_format = hp::kXenosFormatRGBA8;
    entries[0].dxgi_format = hp::kDxgiFormatRGBA8;
    entries[0].compression = hp::kCompressionRaw;
    entries[0].flags = hp::kFlagPromptAtlas;
    entries[0].row_pitch = 64;
    entries[0].data_offset = hdr.data_offset;
    entries[0].compressed_size = uint32_t(raw_expected.size());
    entries[0].uncompressed_size = uint32_t(raw_expected.size());

    entries[1].fnv1a_a = 0xCAFEBABE12345678ULL;
    entries[1].fnv1a_b = 0x0F1E2D3C4B5A6978ULL;
    entries[1].native_width = 4;
    entries[1].native_height = 4;
    entries[1].hd_width = 16;
    entries[1].hd_height = 16;
    entries[1].xenos_format = hp::kXenosFormatDXT4_5;
    entries[1].dxgi_format = hp::kDxgiFormatBC7;
    entries[1].compression = hp::kCompressionZstd;
    entries[1].flags = hp::kFlagSharpUiOrFont;
    entries[1].row_pitch = 64;
    entries[1].data_offset = hdr.data_offset + raw_expected.size();
    entries[1].compressed_size = sizeof(kZstdPayload);
    entries[1].uncompressed_size = uint32_t(zstd_expected.size());

    const auto pack_path = hd_dir / hp::kDefaultPackFilename;
    {
      std::ofstream out(pack_path, std::ios::binary | std::ios::trunc);
      out.write(reinterpret_cast<const char*>(&hdr), sizeof(hdr));
      out.write(reinterpret_cast<const char*>(entries), sizeof(entries));
      out.write(reinterpret_cast<const char*>(raw_expected.data()),
                std::streamsize(raw_expected.size()));
      out.write(reinterpret_cast<const char*>(kZstdPayload), sizeof(kZstdPayload));
      CHECK(bool(out));
    }

    CHECK(hp::ValidatePackFile(pack_path));
    CHECK(hp::FindPackInDirectory(hd_dir) == pack_path);
    CHECK(hp::HasInstalledPack(root));

    hp::PackIndex idx;
    CHECK(idx.LoadFromDirectory(hd_dir));
    CHECK(!idx.Empty() && idx.EntryCount() == 2);
    CHECK(idx.HasCandidate(4, 4, hp::kXenosFormatRGBA8));
    CHECK(idx.HasCandidate(4, 4, hp::kXenosFormatDXT4_5));
    CHECK(!idx.HasCandidate(8, 8, hp::kXenosFormatRGBA8));
    CHECK(!idx.HasCandidate(4, 4, hp::kXenosFormatDXT1));

    const uint32_t i0 = idx.Find(4, 4, hp::kXenosFormatRGBA8, entries[0].fnv1a_a, entries[0].fnv1a_b);
    const uint32_t i1 = idx.Find(4, 4, hp::kXenosFormatDXT4_5, entries[1].fnv1a_a, entries[1].fnv1a_b);
    CHECK(i0 == 0 && i1 == 1);
    CHECK(idx.Find(4, 4, hp::kXenosFormatRGBA8, entries[0].fnv1a_a ^ 1ULL, entries[0].fnv1a_b) == UINT32_MAX);

    std::vector<uint8_t> decoded;
    CHECK(idx.ReadDecompressed(i0, decoded, nullptr));
    CHECK(decoded == raw_expected);
    CHECK(!idx.ReadDecompressed(i1, decoded, nullptr));
    CHECK(idx.ReadDecompressed(i1, decoded, dwg2_zstd::ZSTD_decompress));
    CHECK(decoded == zstd_expected);
    CHECK(!idx.ReadDecompressed(2, decoded, dwg2_zstd::ZSTD_decompress));

    idx.Clear();
    CHECK(idx.Empty());

    // Corrupt-header rejection checks (bad magic, bad version, 0 entries, out-of-bounds data_offset).
    for (int mode = 0; mode < 4; ++mode) {
      auto bad_hdr = hdr;
      if (mode == 0) bad_hdr.magic[0] = 'X';
      else if (mode == 1) bad_hdr.version = 99;
      else if (mode == 2) bad_hdr.entry_count = 0;
      else bad_hdr.data_offset = 1000000ULL;
      {
        std::fstream mut(pack_path, std::ios::binary | std::ios::in | std::ios::out);
        mut.seekp(0);
        mut.write(reinterpret_cast<const char*>(&bad_hdr), sizeof(bad_hdr));
      }
      CHECK(!hp::ValidatePackFile(pack_path));
      CHECK(!hp::HasInstalledPack(root));
      CHECK(!idx.LoadFromDirectory(hd_dir));
    }

    std::filesystem::remove_all(root, ec);
  }
  {
    // Verify resolve_downscale group addressing (8B for 8bpp, 16B for 16/32/64bpp) across 1x/2x/3x.
    auto resolve_downscale_src_offset = [](uint32_t tile_index, uint32_t pixel_index,
                                           uint32_t pixel_size_log2, uint32_t scale_x,
                                           uint32_t scale_y, uint32_t half_pixel_offset) {
      const uint32_t pixel_size = 1u << pixel_size_log2;
      const uint32_t scale_xy = scale_x * scale_y;
      const uint32_t tile_size_scaled = 32u * 32u * pixel_size * scale_xy;
      uint32_t block_sample_offset = 0u;
      if (half_pixel_offset != 0u && scale_xy > 1u) {
        block_sample_offset = (scale_x >> 1u) * scale_y + (scale_y >> 1u);
      }
      const uint32_t group_size = (pixel_size_log2 == 0u) ? 8u : 16u;
      const uint32_t byte_in_tile = pixel_index * pixel_size;
      return tile_index * tile_size_scaled +
             ((byte_in_tile / group_size) * scale_xy + block_sample_offset) * group_size +
             (byte_in_tile % group_size);
    };
    for (uint32_t log2 = 0; log2 <= 3; ++log2) {
      const uint32_t pixel_size = 1u << log2;
      const uint32_t group_size = (log2 == 0u) ? 8u : 16u;
      for (uint32_t scale : {1u, 2u, 3u}) {
        const uint32_t scale_xy = scale * scale;
        const uint32_t tile_count = 2u;
        const uint32_t total_scaled_bytes = tile_count * 1024u * pixel_size * scale_xy;
        std::vector<uint8_t> buf(total_scaled_bytes, 0u);
        std::vector<uint8_t> seen(total_scaled_bytes, 0u);
        for (uint32_t t = 0; t < tile_count; ++t) {
          for (uint32_t p = 0; p < 1024u; ++p) {
            const uint32_t byte_in_tile = p * pixel_size;
            for (uint32_t sx = 0; sx < scale; ++sx) {
              for (uint32_t sy = 0; sy < scale; ++sy) {
                const uint32_t sub = sx * scale + sy;
                const uint32_t base = t * 1024u * pixel_size * scale_xy +
                                      ((byte_in_tile / group_size) * scale_xy + sub) * group_size +
                                      (byte_in_tile % group_size);
                const uint8_t tag = uint8_t(((t * 37u + p * 13u + sub * 7u) & 0xFFu) ^ (log2 * 53u));
                for (uint32_t b = 0; b < pixel_size; ++b) {
                  CHECK(base + b < total_scaled_bytes);
                  CHECK(seen[base + b] == 0u);
                  seen[base + b] = 1u;
                  buf[base + b] = uint8_t(tag ^ (b * 19u));
                }
              }
            }
          }
        }
        for (uint8_t s : seen) CHECK(s == 1u);
        for (uint32_t half : {0u, 1u}) {
          const uint32_t sx = (half && scale_xy > 1u) ? (scale >> 1u) : 0u;
          const uint32_t sy = (half && scale_xy > 1u) ? (scale >> 1u) : 0u;
          const uint32_t sub = sx * scale + sy;
          for (uint32_t t = 0; t < tile_count; ++t) {
            for (uint32_t p = 0; p < 1024u; ++p) {
              const uint32_t off = resolve_downscale_src_offset(t, p, log2, scale, scale, half);
              const uint8_t tag = uint8_t(((t * 37u + p * 13u + sub * 7u) & 0xFFu) ^ (log2 * 53u));
              for (uint32_t b = 0; b < pixel_size; ++b) {
                CHECK(buf[off + b] == uint8_t(tag ^ (b * 19u)));
              }
            }
          }
        }
      }
    }
  }
  // Also verify dynamic tab hints fit cleanly inside the sidebar hint box across all 3 input styles x 6 languages x 9 sizes.
  constexpr std::array tab_sizes{
      std::pair{640, 360}, std::pair{1024, 576}, std::pair{1280, 720}, std::pair{1280, 800},
      std::pair{1600, 1200}, std::pair{3840, 2160}, std::pair{3440, 1440},
      std::pair{3840, 1080}, std::pair{800, 1000},
  };
  for (int lang : dwg2::recomp_menu::kLanguageOrder) {
    for (int style : {dwg2::prompts::kKeyboard, dwg2::prompts::kPs5, dwg2::prompts::kXbox360}) {
      const auto tab_text = dwg2::recomp_menu::l10n::FormatTabs(lang, style);
      for (auto [width, height] : tab_sizes) {
        auto snap = dwg2::recomp_menu::Snapshot(dwg2::recomp_menu::Actions{});
        snap.open = true;
        snap.language = lang;
        snap.prompt_style = style;
        snap.view = dwg2::recomp_menu::View::kMain;
        snap.tab = dwg2::recomp_menu::MainTab::kDisplay;
        auto vp = dwg2::recomp_menu::ComputeViewport(float(width), float(height));
        bool saw_hint = false;
        bool bounds_ok = true;
        bool sep_ok = true;
        std::vector<dwg2::recomp_menu::Box> texts;
        dwg2::recomp_menu::DrawMenuLayout(
            snap, vp.virt_w, {},
            [&](dwg2::recomp_menu::Box, uint32_t) {},
            [&](float, float, float, float, float, float, uint32_t) {},
            [&](dwg2::recomp_menu::Box b, std::string_view lbl, float, uint32_t, dwg2::recomp_menu::Align) {
              if (!(b.x0 >= 0 && b.y0 >= 0 && b.x1 <= vp.virt_w && b.y1 <= vp.virt_h)) bounds_ok = false;
              for (const auto& prev : texts) {
                if (b.x1 > prev.x0 && prev.x1 > b.x0 && b.y1 > prev.y0 && prev.y1 > b.y0) sep_ok = false;
              }
              texts.push_back(b);
              if (lbl == tab_text) saw_hint = true;
            },
            [&](dwg2::recomp_menu::Box, int, int) {});
        CHECK(bounds_ok && sep_ok && saw_hint);
      }
    }
  }

  // Verify automatic menu-audio extraction from LINKDATA.ANS when user-data/menu-audio is absent.
  {
    std::array<dwg2::recomp_menu::audio::RawCue, 3> bad{};
    CHECK(!dwg2::recomp_menu::audio::ExtractMenuCuesFromRoot({}, bad));
    CHECK(!dwg2::recomp_menu::audio::ExtractMenuCuesFromAns(L"nonexistent-linkdata.ans", bad));
    const std::filesystem::path ans_candidates[] = {
        std::filesystem::path("Working Build") / "game-data" / "data" / "LINKDATA.ANS",
        std::filesystem::path("Working Build") / "game-data-jp" / "data" / "LINKDATA.ANS",
    };
    for (const auto& ans : ans_candidates) {
      std::error_code ec;
      if (!std::filesystem::is_regular_file(ans, ec)) continue;
      std::array<dwg2::recomp_menu::audio::RawCue, 3> cues{};
      CHECK(dwg2::recomp_menu::audio::ExtractMenuCuesFromAns(ans, cues));
      for (const auto& cue : cues) {
        CHECK(cue.rate == 22050);
        CHECK(cue.samples >= 2000 && cue.samples <= 22050);
        CHECK(!cue.packets.empty() && (cue.packets.size() % 2048) == 0);
      }
    }
    const auto first_ans = std::filesystem::is_regular_file(ans_candidates[0])
                               ? ans_candidates[0]
                               : ans_candidates[1];
    if (std::filesystem::is_regular_file(first_ans)) {
      std::array<dwg2::recomp_menu::audio::RawCue, 3> cues{};
      CHECK(dwg2::recomp_menu::audio::ExtractMenuCuesFromAns(first_ans, cues));
      const auto tmp_root = std::filesystem::temp_directory_path() / "dwg2_test_menu_audio_root";
      std::error_code ec;
      std::filesystem::remove_all(tmp_root, ec);
      for (size_t i = 0; i < 3; ++i) {
        std::vector<int16_t> pcm(cues[i].samples, 1000);
        const auto wp = tmp_root / "user-data" / "menu-audio" / dwg2::recomp_menu::audio::kCueFileNames[i];
        CHECK(dwg2::recomp_menu::audio::WriteWavMono16(wp, cues[i].rate, pcm.data(), pcm.size()));
        CHECK(std::filesystem::is_regular_file(wp, ec));
        CHECK(std::filesystem::file_size(wp, ec) == 44 + cues[i].samples * 2);
      }
      std::filesystem::remove_all(tmp_root, ec);
    }
  }
  // Verify 2D texture fingerprint table is sorted, covers USA/EU/JP sharp & clamped textures, and rejects unknowns.
  {
    namespace u2 = dwg2::ui2d;
    CHECK(u2::kEntryCount == 3533);
    for (size_t i = 0; i < u2::kEntryCount; ++i) {
      const auto& cur = u2::kEntries[i];
      CHECK(cur.flags == u2::kClamp || cur.flags == (u2::kClamp | u2::kSharp));
      if (i > 0) {
        const auto& prev = u2::kEntries[i - 1];
        const bool ordered =
            (prev.width < cur.width) ||
            (prev.width == cur.width && prev.height < cur.height) ||
            (prev.width == cur.width && prev.height == cur.height && prev.format < cur.format) ||
            (prev.width == cur.width && prev.height == cur.height && prev.format == cur.format &&
             (prev.a < cur.a || (prev.a == cur.a && prev.b < cur.b)));
        CHECK(ordered);
      }
    }
    CHECK(u2::HasCandidate(1024, 1024, 6));
    CHECK(u2::HasCandidate(1024, 256, 6));
    CHECK(!u2::HasCandidate(777, 777, 6));
    CHECK(u2::Lookup(1024, 1024, 6, 0x1d1ecc42be4e7fbfULL, 0x48966f8ae687ff1cULL) == (u2::kClamp | u2::kSharp));
    CHECK(u2::Lookup(1024, 256, 6, 0x395e6f1c667f8255ULL, 0x7b720c1baeb369f6ULL) == (u2::kClamp | u2::kSharp));
    CHECK(u2::Lookup(1024, 512, 6, 0x403afa8fff9a0526ULL, 0xfe211f8e72d8500dULL) == (u2::kClamp | u2::kSharp));
    CHECK(u2::Lookup(1024, 1024, 6, 0xa32ab0c0ecce1af1ULL, 0xf9e1111972bef91eULL) == (u2::kClamp | u2::kSharp));
    CHECK(u2::Lookup(512, 512, 20, 0x7cb631f43d8754a0ULL, 0xb9d30f1d6f5d6817ULL) == u2::kClamp);
    CHECK(u2::Lookup(512, 512, 20, 0x7cb631f43d8754a1ULL, 0xb9d30f1d6f5d6817ULL) == 0u);
    CHECK(u2::Lookup(1024, 1024, 18, 0x1d1ecc42be4e7fbfULL, 0x48966f8ae687ff1cULL) == 0u);
  }
  return 0;
}
