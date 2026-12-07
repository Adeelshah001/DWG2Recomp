#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "automatic_save.h"
#include "camera_control.h"
#include "camera_refresh.h"
#include "fov_effects.h"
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
#include "video_control.h"
#include "voice_control.h"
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
    for (int t = 0; t < dwg2::ui_assets::kTexCount; ++t) {
      CHECK(fb_missing.textures[t].width > 0 && fb_missing.textures[t].height > 0);
      CHECK(!fb_missing.textures[t].rgba.empty());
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
  }

  // recomp_menu_state: open/close, 12-item nav, actions, quit modal, controls wizard, mouse hit-test.
  {
    const std::array<dwg2::input::Profile, 3> saved_profiles = {
        dwg2::input::Get(0), dwg2::input::Get(1), dwg2::input::Get(2)};
    bool m_paused = false, m_full = false, m_fps_cnt = false, m_vsync = false, m_turbo = false,
         m_recip = false, m_autosave = true, m_quit = false, m_jp_avail = false,
         m_alt_fmv_extracted = false, m_extract_should_fail = false, m_jp_game_avail = false,
         m_en_game_avail = true;
    int m_res = 1, m_fov = 0, m_fps = 60, m_prompts = 0, m_base_region = 0, m_voice = 0,
        m_fmv = 0, m_lang = 1, m_save_calls = 0, m_restarts = 0, m_voice_restarts = 0,
        m_fmv_live_calls = 0, m_fmv_extract_calls = 0, m_lang_restarts = 0,
        m_update_checks = 0, m_turbo_set_calls = 0, m_recip_set_calls = 0,
        m_autosave_set_calls = 0;
    std::string m_extract_toast_override;

    dwg2::recomp_menu::Actions act{};
    act.restart = [&]() -> std::string { ++m_restarts; return "Restart unavailable."; };
    act.check_updates = [&]() -> std::string { ++m_update_checks; return "Checking for updates..."; };
    act.toggle_pause = [&]() -> std::string { m_paused = !m_paused; return {}; };
    act.quit_game = [&]() { m_quit = true; };
    act.set_fullscreen = [&](bool v) -> std::string { m_full = v; return {}; };
    act.set_resolution = [&](int r) -> std::string { m_res = r; return {}; };
    act.set_fov = [&](int f) -> std::string { m_fov = f; return {}; };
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
    act.save_controls = [&](const std::array<dwg2::input::Profile, 3>&) -> std::string {
      ++m_save_calls;
      return {};
    };
    act.is_paused = [&]() { return m_paused; };
    act.is_fullscreen = [&]() { return m_full; };
    act.resolution = [&]() { return m_res; };
    act.fov = [&]() { return m_fov; };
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

    CHECK(dwg2::recomp_menu::kMainItemCount == 18);
    CHECK(dwg2::recomp_menu::kMainRowCount == 16);
    CHECK(dwg2::recomp_menu::MaxMainScroll() == 8);
    dwg2::recomp_menu::SetOpen(false);
    CHECK(!dwg2::recomp_menu::IsOpen());
    dwg2::recomp_menu::Toggle(false);
    CHECK(dwg2::recomp_menu::IsOpen());
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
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

    kb_tap(13);  // Pause/Resume on left col (0)
    CHECK(m_paused && dwg2::recomp_menu::Snapshot(act).paused);
    kb_tap(13);
    CHECK(!m_paused && dwg2::recomp_menu::IsOpen());
    kb_tap(39);  // Pause -> Restart (middle col 1)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kRestart);
    kb_tap(13);
    auto restart = dwg2::recomp_menu::Snapshot(act);
    CHECK(restart.view == dwg2::recomp_menu::View::kConfirmRestart && !restart.confirm_quit_yes);
    kb_tap(13);
    CHECK(m_restarts == 0 && dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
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
    kb_tap(37);  // Pause -> Quit Game (wrap left)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kQuitGame);
    kb_tap(37);  // Quit Game -> Restart
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kRestart);
    kb_tap(37);  // Restart -> Pause
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    kb_tap(40);  // Pause -> Fullscreen (row 2)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kFullscreen);
    kb_tap(38);  // Fullscreen -> Pause
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    kb_tap(37);  // Pause -> Quit Game
    kb_tap(38);  // Quit Game -> Check for Updates (bottom row)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kCheckUpdates);
    kb_tap(13);
    CHECK(m_update_checks == 1 && dwg2::recomp_menu::Snapshot(act).toast == "Checking for updates...");
    kb_tap(40);  // Check for Updates -> Pause (wrap down)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    kb_tap(40);  // Pause -> Fullscreen
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kFullscreen);
    kb_tap(38);  // Fullscreen -> Pause
    kb_tap(39);  // Pause -> Restart
    kb_tap(38);  // Restart -> Check for Updates
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kCheckUpdates);
    kb_tap(40);  // Check for Updates -> Pause
    kb_tap(38);  // Pause -> Check for Updates (wrap up)
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kCheckUpdates);
    kb_tap(40);  // Back to Pause

    // Walk all 12 main rows (Pause, Fullscreen..CheckUpdates) and verify automatic main_scroll
    // tracking plus top<->bottom wrap.
    CHECK(dwg2::recomp_menu::MaxMainScroll() > 0);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == 0);
    kb_tap(40);
    for (int i = dwg2::recomp_menu::kFullscreen; i < dwg2::recomp_menu::kMainItemCount; ++i) {
      const auto s_walk = dwg2::recomp_menu::Snapshot(act);
      CHECK(s_walk.focus == i);
      const int row = dwg2::recomp_menu::FocusToMainRow(i);
      CHECK(row >= s_walk.main_scroll && row <= dwg2::recomp_menu::LastVisibleMainRow(s_walk.main_scroll));
      kb_tap(40);  // Down
    }
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == 0);
    kb_tap(38);  // Wrap Up Pause -> CheckUpdates
    {
      const auto s_bot = dwg2::recomp_menu::Snapshot(act);
      CHECK(s_bot.focus == dwg2::recomp_menu::kCheckUpdates);
      CHECK(s_bot.main_scroll == dwg2::recomp_menu::MaxMainScroll());
      CHECK(dwg2::recomp_menu::LastVisibleMainRow(s_bot.main_scroll) ==
            dwg2::recomp_menu::kMainRowCount - 1);
    }
    kb_tap(40);  // Wrap Down CheckUpdates -> Pause
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kPause);
    CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == 0);

    // Resolution, FOV, FPS, FPS Counter, VSync, Prompts actions.
    while (dwg2::recomp_menu::Snapshot(act).focus != dwg2::recomp_menu::kResolution) kb_tap(40);
    kb_tap(39);  // Right -> 2
    CHECK(m_res == 2);
    kb_tap(39);  // Right -> 3
    CHECK(m_res == 3);
    kb_tap(40);  // FOV
    kb_tap(39);  // +5%
    CHECK(m_fov == 5);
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
    kb_tap(40);  // Turbo Mode: keyboard, no-op repeat guard, gamepad, stick snapback & cross-source dedup
    CHECK(!m_turbo && m_turbo_set_calls == 0);
    kb_tap(13);  // false -> true
    CHECK(m_turbo && dwg2::recomp_menu::Snapshot(act).turbo && m_turbo_set_calls == 1);
    kb_tap(13);  // true -> false
    CHECK(!m_turbo && !dwg2::recomp_menu::Snapshot(act).turbo && m_turbo_set_calls == 2);
    kb_tap(39);  // Right -> On
    CHECK(m_turbo && m_turbo_set_calls == 3);
    kb_tap(39);  // Right again -> no-op
    CHECK(m_turbo && m_turbo_set_calls == 3);
    kb_tap(37);  // Left -> Off
    CHECK(!m_turbo && m_turbo_set_calls == 4);
    kb_tap(37);  // Left again -> no-op
    CHECK(!m_turbo && m_turbo_set_calls == 4);
    {
      auto gp_btn = [&](int btn) {
        dwg2::input::Raw g{};
        g.buttons[btn] = true;
        dwg2::recomp_menu::HandleGamepad(g, 2, now, act);
        now += 20;
        dwg2::recomp_menu::HandleGamepad(dwg2::input::Raw{}, 2, now, act);
        now += 20;
      };
      gp_btn(0);  // Gamepad A: false -> true
      CHECK(m_turbo && m_turbo_set_calls == 5);
      gp_btn(0);  // Gamepad A: true -> false
      CHECK(!m_turbo && m_turbo_set_calls == 6);
      gp_btn(14); // D-pad Right -> On
      CHECK(m_turbo && m_turbo_set_calls == 7);
      gp_btn(13); // D-pad Left -> Off
      CHECK(!m_turbo && m_turbo_set_calls == 8);
      gp_btn(14); // D-pad Right -> On for stick Left + snapback test
      CHECK(m_turbo && m_turbo_set_calls == 9);
      dwg2::input::Raw st{};
      st.axes[0] = -0.9f;  // Flick Left Stick left -> Off
      dwg2::recomp_menu::HandleGamepad(st, 2, now, act);
      CHECK(!m_turbo && m_turbo_set_calls == 10);
      now += 20;
      dwg2::recomp_menu::HandleGamepad(dwg2::input::Raw{}, 2, now, act);  // Release
      now += 80;
      st.axes[0] = 0.8f;   // Snapback right within 150ms must NOT flip Turbo back On
      dwg2::recomp_menu::HandleGamepad(st, 2, now, act);
      CHECK(!m_turbo && m_turbo_set_calls == 10);
      dwg2::recomp_menu::HandleGamepad(dwg2::input::Raw{}, 2, now + 10, act);
      now += 200;
      dwg2::recomp_menu::HandleGamepad(st, 2, now, act);  // Deliberate stick right after 200ms -> On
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
      // Re-enable Turbo via Right for Button Prompts step next.
      kb_tap(39);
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
    kb_tap(39);  // Right while already On -> no-op
    CHECK(m_recip && m_recip_set_calls == 1);
    kb_tap(37);  // Left -> Off
    CHECK(!m_recip && m_recip_set_calls == 2);
    kb_tap(37);  // Left while already Off -> no-op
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
    kb_tap(37);  // Left while already Off -> no-op
    CHECK(!m_autosave && m_autosave_set_calls == 1);
    kb_tap(39);  // Right -> On
    CHECK(m_autosave && dwg2::recomp_menu::Snapshot(act).autosave && m_autosave_set_calls == 2);
    kb_tap(39);  // Right while already On -> no-op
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
    kb_tap(40);  // Button Prompts
    for (int expected_style : {1, 4, 5, 7, 6, 2, 8, 3, 0}) {
      kb_tap(13);
      CHECK(m_prompts == expected_style);
    }
    kb_tap(13);
    CHECK(m_prompts == 1);

    // Voice Language selector: when alt voices are unavailable, keeps base region + shows missing
    // ISO toast with no restart popup; when available, cycles 0<->1 and opens Restart Required.
    while (dwg2::recomp_menu::Snapshot(act).focus != dwg2::recomp_menu::kVoiceLanguage) kb_tap(40);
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
    while (dwg2::recomp_menu::Snapshot(act).focus != dwg2::recomp_menu::kLanguage) kb_tap(40);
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

    // Inline Quit Yes/No (default No): Up reaches Row 1 (Pause), Left wraps to Quit Game.
    while (dwg2::recomp_menu::Snapshot(act).focus != dwg2::recomp_menu::kPause) kb_tap(38);
    kb_tap(37);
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

    // Controls Wizard: profile switch, capture, cancel, clear, deadzone, defaults, cancel-back, save.
    dwg2::recomp_menu::SetOpen(true, false);
    while (dwg2::recomp_menu::Snapshot(act).focus != dwg2::recomp_menu::kConfigureControls) kb_tap(40);
    kb_tap(13);
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kControlsWizard);
    kb_tap(39);  // Switch profile 0 -> 1
    CHECK(dwg2::recomp_menu::Snapshot(act).wiz_profile == 1);
    kb_tap(37);  // Back to 0
    CHECK(dwg2::recomp_menu::Snapshot(act).wiz_profile == 0);

    // Capture keyboard action 0 (A) -> 'J', then cancel capture on action 1 with Esc.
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

    // Deadzone + Restore Defaults + Esc cancel (no save).
    kb_tap(27);  // Esc from wizard -> kMain without saving
    CHECK(m_save_calls == 0);
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);

    // Re-enter wizard naturally from kConfigureControls, adjust deadzone, restore defaults, save.
    kb_tap(13);
    while (dwg2::recomp_menu::Snapshot(act).wiz_cursor != dwg2::recomp_menu::kWizDeadzone) kb_tap(38);
    kb_tap(39);  // deadzone 0 -> 5
    CHECK(dwg2::recomp_menu::Snapshot(act).working_profiles[0].deadzone == 5);
    kb_tap(40);  // kWizDefaults
    kb_tap(13);
    CHECK(dwg2::recomp_menu::Snapshot(act).working_profiles[0].deadzone == 0);
    kb_tap(39);  // kWizSave
    kb_tap(13);
    CHECK(m_save_calls == 1);

    // Mouse hit-testing & virtual coordinate mapping.
    float vx = 0, vy = 0;
    CHECK(dwg2::recomp_menu::ScreenToVirtual(960.0f, 540.0f, 1920.0f, 1080.0f, vx, vy));
    CHECK(vx > 639.0f && vx < 641.0f && vy > 359.0f && vy < 361.0f);
    CHECK(dwg2::recomp_menu::ScreenToVirtual(800.0f, 10.0f, 1600.0f, 1200.0f, vx, vy));
    CHECK(!dwg2::recomp_menu::ScreenToVirtual(400.0f, 10.0f, 800.0f, 1000.0f, vx, vy));

    // Returning via kHitWizBack when main_scroll is 0 scrolls kConfigureControls into view.
    {
      auto& st = dwg2::recomp_menu::detail::GetState();
      std::lock_guard lock(st.mutex);
      st.main_scroll = 0;
    }
    dwg2::recomp_menu::UpdateHitRects({
        {50, 100, 90, 120, dwg2::recomp_menu::kHitWizBack, 0},
    }, dwg2::recomp_menu::View::kControlsWizard, 0, dwg2::recomp_menu::Snapshot(act).wiz_scroll);
    CHECK(dwg2::recomp_menu::HandleMouseDown(70.0f, 110.0f, act, now));
    {
      const auto s_back = dwg2::recomp_menu::Snapshot(act);
      CHECK(s_back.view == dwg2::recomp_menu::View::kMain);
      CHECK(s_back.focus == dwg2::recomp_menu::kConfigureControls);
      const int cfg_row = dwg2::recomp_menu::FocusToMainRow(dwg2::recomp_menu::kConfigureControls);
      CHECK(cfg_row >= s_back.main_scroll &&
            cfg_row <= dwg2::recomp_menu::LastVisibleMainRow(s_back.main_scroll));
    }
    // Reset to top scroll and verify mouse hits + wheel + scroll-arrow clicks + focus clamping.
    while (dwg2::recomp_menu::Snapshot(act).focus != dwg2::recomp_menu::kPause) kb_tap(38);
    CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == 0);
    dwg2::recomp_menu::UpdateHitRects({
        {100, 100, 300, 120, dwg2::recomp_menu::kHitFovSlider, 0},
        {320, 100, 360, 120, dwg2::recomp_menu::kHitResStop, 1},
        {400, 100, 440, 120, dwg2::recomp_menu::kHitClose, 0},
        {460, 100, 500, 120, dwg2::recomp_menu::kHitToggleOn, dwg2::recomp_menu::kFullscreen},
        {520, 100, 560, 120, dwg2::recomp_menu::kHitToggleOff, dwg2::recomp_menu::kFullscreen},
        {650, 100, 690, 120, dwg2::recomp_menu::kHitToggleOn, dwg2::recomp_menu::kTurbo},
        {700, 100, 740, 120, dwg2::recomp_menu::kHitToggleOff, dwg2::recomp_menu::kTurbo},
        {750, 100, 790, 120, dwg2::recomp_menu::kHitToggleOn, dwg2::recomp_menu::kAutosave},
        {800, 100, 840, 120, dwg2::recomp_menu::kHitToggleOff, dwg2::recomp_menu::kAutosave},
        {580, 100, 640, 120, dwg2::recomp_menu::kHitMainRow, dwg2::recomp_menu::kPause},
    }, dwg2::recomp_menu::View::kMain, 0, 0);
    CHECK(dwg2::recomp_menu::HandleMouseDown(200.0f, 110.0f, act, now));
    CHECK(m_fov == 50);
    dwg2::recomp_menu::HandleMouseMove(250.0f, 110.0f, act);
    CHECK(m_fov == 75);
    dwg2::recomp_menu::HandleMouseUp();
    CHECK(dwg2::recomp_menu::HandleMouseDown(340.0f, 110.0f, act, now));
    CHECK(m_res == 1);
    // Wheel scrolling in View::kMain steps main_scroll, clamps off-screen focus into view,
    // and invalidates stale hit rects until updated.
    dwg2::recomp_menu::HandleMouseWheel(-1.0f);
    {
      const auto sw1 = dwg2::recomp_menu::Snapshot(act);
      CHECK(sw1.main_scroll == 1);
      CHECK(sw1.focus == dwg2::recomp_menu::kResolution);  // Row 2 stays in [1..9]
    }
    CHECK(!dwg2::recomp_menu::HandleMouseDown(480.0f, 110.0f, act, now));  // Stale hit_main_scroll!
    for (int s = 0; s < dwg2::recomp_menu::MaxMainScroll() + 2; ++s) {
      dwg2::recomp_menu::HandleMouseWheel(-1.0f);
    }
    CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == dwg2::recomp_menu::MaxMainScroll());
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kReciprocalFriendship);  // Clamped 2 -> 8
    while (dwg2::recomp_menu::Snapshot(act).focus != dwg2::recomp_menu::kCheckUpdates) kb_tap(40);
    dwg2::recomp_menu::HandleMouseWheel(1.0f);  // Scroll up 1 -> clamps kCheckUpdates to kLanguage
    {
      const auto sw_up = dwg2::recomp_menu::Snapshot(act);
      CHECK(sw_up.main_scroll == dwg2::recomp_menu::MaxMainScroll() - 1);
      CHECK(sw_up.focus == dwg2::recomp_menu::kLanguage);
    }
    for (int s = 0; s < dwg2::recomp_menu::MaxMainScroll() + 2; ++s) {
      dwg2::recomp_menu::HandleMouseWheel(1.0f);
    }
    CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == 0);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kTurbo);
    CHECK(dwg2::recomp_menu::HandleMouseDown(480.0f, 110.0f, act, now) && m_full);
    CHECK(dwg2::recomp_menu::HandleMouseDown(480.0f, 110.0f, act, now) && m_full);
    CHECK(dwg2::recomp_menu::HandleMouseDown(540.0f, 110.0f, act, now) && !m_full);
    {
      CHECK(m_turbo);
      const int calls_before = m_turbo_set_calls;
      CHECK(dwg2::recomp_menu::HandleMouseDown(670.0f, 110.0f, act, now) && m_turbo);
      CHECK(m_turbo_set_calls == calls_before);  // Already On -> no-op
      CHECK(dwg2::recomp_menu::HandleMouseDown(720.0f, 110.0f, act, now) && !m_turbo);
      CHECK(dwg2::recomp_menu::HandleMouseDown(720.0f, 110.0f, act, now) && !m_turbo);
      CHECK(m_turbo_set_calls == calls_before + 1);  // Second Off -> no-op
      CHECK(dwg2::recomp_menu::HandleMouseDown(670.0f, 110.0f, act, now) && m_turbo);
      CHECK(dwg2::recomp_menu::HandleMouseDown(720.0f, 110.0f, act, now) && !m_turbo);
      CHECK(m_turbo_set_calls == calls_before + 3);
    }
    {
      CHECK(m_autosave);
      const int calls_before = m_autosave_set_calls;
      CHECK(dwg2::recomp_menu::HandleMouseDown(770.0f, 110.0f, act, now) && m_autosave);
      CHECK(m_autosave_set_calls == calls_before);  // Already On -> no-op
      CHECK(dwg2::recomp_menu::HandleMouseDown(820.0f, 110.0f, act, now) && !m_autosave);
      CHECK(dwg2::recomp_menu::HandleMouseDown(820.0f, 110.0f, act, now) && !m_autosave);
      CHECK(m_autosave_set_calls == calls_before + 1);  // Second Off -> no-op
      CHECK(dwg2::recomp_menu::HandleMouseDown(770.0f, 110.0f, act, now) && m_autosave);
      CHECK(m_autosave_set_calls == calls_before + 2);
    }
    CHECK(dwg2::recomp_menu::HandleMouseDown(600.0f, 110.0f, act, now) && m_paused);
    CHECK(dwg2::recomp_menu::HandleMouseDown(600.0f, 110.0f, act, now) && !m_paused);
    // Re-select kRestart cleanly for Restart confirm modal test below.
    kb_tap(39);
    CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kRestart);
    kb_tap(13);
    CHECK(!dwg2::recomp_menu::HandleMouseDown(420.0f, 110.0f, act, now)); // Stale main hit.
    // Wheel is ignored while a confirm modal is active.
    {
      const int modal_scroll = dwg2::recomp_menu::Snapshot(act).main_scroll;
      dwg2::recomp_menu::HandleMouseWheel(-1.0f);
      CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmRestart);
      CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == modal_scroll);
    }

    std::vector<dwg2::recomp_menu::HitRect> modal_hits;
    restart = dwg2::recomp_menu::Snapshot(act);
    const auto viewport = dwg2::recomp_menu::ComputeViewport(1280, 800);
    dwg2::recomp_menu::DrawMenuLayout(restart, viewport.virt_w, "",
        [](dwg2::recomp_menu::Box, uint32_t) {}, [](auto...) {}, [](auto...) {},
        [&](auto box, int id, int sub) {
          modal_hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
        });
    CHECK(modal_hits.size() == 2 && modal_hits.front().id == dwg2::recomp_menu::kHitQuitYes);
    dwg2::recomp_menu::UpdateHitRects(modal_hits, restart.view, restart.main_scroll, 0);
    const auto yes = modal_hits.front();
    CHECK(dwg2::recomp_menu::ScreenToVirtual(
        viewport.ox + (yes.x0 + yes.x1) / 2 * viewport.scale,
        viewport.oy + (yes.y0 + yes.y1) / 2 * viewport.scale, 1280, 800, vx, vy));
    CHECK(dwg2::recomp_menu::HandleMouseDown(vx, vy, act, now) && m_restarts == 2);
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);

    // Scroll indicator hit rects & clicks: top scroll shows only Down arrow; scrolling to bottom
    // shows only Up arrow; clicking arrows steps main_scroll cleanly.
    // Also verify Button Prompts center click & Language center/arrow clicks at scrolled bottom!
    {
      auto find_hit_in = [](const std::vector<dwg2::recomp_menu::HitRect>& hits, int id,
                            int sub) -> dwg2::recomp_menu::HitRect {
        for (const auto& h : hits) {
          if (h.id == id && h.sub == sub) return h;
        }
        return {};
      };
      std::vector<dwg2::recomp_menu::HitRect> main_hits;
      auto main_snap = dwg2::recomp_menu::Snapshot(act);
      CHECK(main_snap.main_scroll == 0);
      dwg2::recomp_menu::DrawMenuLayout(main_snap, viewport.virt_w, "",
          [](dwg2::recomp_menu::Box, uint32_t) {}, [](auto...) {}, [](auto...) {},
          [&](auto box, int id, int sub) {
            main_hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
          });
      CHECK(find_hit_in(main_hits, dwg2::recomp_menu::kHitMainScrollUp, 0).id ==
            dwg2::recomp_menu::kHitNone);
      const auto down_hit = find_hit_in(main_hits, dwg2::recomp_menu::kHitMainScrollDown, 0);
      CHECK(down_hit.id == dwg2::recomp_menu::kHitMainScrollDown);
      dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0);
      CHECK(dwg2::recomp_menu::HandleMouseDown(
          (down_hit.x0 + down_hit.x1) / 2, (down_hit.y0 + down_hit.y1) / 2, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == 1);
      CHECK(dwg2::recomp_menu::Snapshot(act).focus == dwg2::recomp_menu::kFullscreen);

      // Scroll to MaxMainScroll() via mouse wheel, redraw, check Up arrow present and Down absent.
      for (int s = 0; s < dwg2::recomp_menu::MaxMainScroll(); ++s) {
        dwg2::recomp_menu::HandleMouseWheel(-1.0f);
      }
      main_snap = dwg2::recomp_menu::Snapshot(act);
      CHECK(main_snap.main_scroll == dwg2::recomp_menu::MaxMainScroll());
      main_hits.clear();
      dwg2::recomp_menu::DrawMenuLayout(main_snap, viewport.virt_w, "",
          [](dwg2::recomp_menu::Box, uint32_t) {}, [](auto...) {}, [](auto...) {},
          [&](auto box, int id, int sub) {
            main_hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
          });
      CHECK(find_hit_in(main_hits, dwg2::recomp_menu::kHitMainScrollDown, 0).id ==
            dwg2::recomp_menu::kHitNone);
      const auto up_hit = find_hit_in(main_hits, dwg2::recomp_menu::kHitMainScrollUp, 0);
      CHECK(up_hit.id == dwg2::recomp_menu::kHitMainScrollUp);
      dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0);

      // Button Prompts center click cycles forward (no reset to Auto),
      // Language center click is a no-op when unchanged and opens modal when changed.
      CHECK(find_hit_in(main_hits, dwg2::recomp_menu::kHitPromptChoice, 0).id ==
            dwg2::recomp_menu::kHitNone);
      const auto prompt_row =
          find_hit_in(main_hits, dwg2::recomp_menu::kHitMainRow, dwg2::recomp_menu::kButtonPrompts);
      const auto prompt_left = find_hit_in(main_hits, dwg2::recomp_menu::kHitPromptChoice, -1);
      const auto prompt_right = find_hit_in(main_hits, dwg2::recomp_menu::kHitPromptChoice, -2);
      CHECK(prompt_row.id == dwg2::recomp_menu::kHitMainRow &&
            prompt_left.id == dwg2::recomp_menu::kHitPromptChoice &&
            prompt_right.id == dwg2::recomp_menu::kHitPromptChoice);
      const float prompt_cx = (prompt_left.x1 + prompt_right.x0) / 2;
      const float prompt_cy = (prompt_row.y0 + prompt_row.y1) / 2;
      CHECK(m_prompts == 1);
      CHECK(dwg2::recomp_menu::HandleMouseDown(prompt_cx, prompt_cy, act, now));
      CHECK(m_prompts == 4);  // Cycled forward 1 -> 4, did not reset to 0

      // Clicking Up arrow steps main_scroll back by 1 (from MaxMainScroll() to MaxMainScroll()-1).
      CHECK(dwg2::recomp_menu::HandleMouseDown(
          (up_hit.x0 + up_hit.x1) / 2, (up_hit.y0 + up_hit.y1) / 2, act, now));
      CHECK(dwg2::recomp_menu::Snapshot(act).main_scroll == dwg2::recomp_menu::MaxMainScroll() - 1);
      // Scroll back to bottom and refresh hits for Language clicks.
      dwg2::recomp_menu::HandleMouseWheel(-1.0f);
      main_snap = dwg2::recomp_menu::Snapshot(act);
      main_hits.clear();
      dwg2::recomp_menu::DrawMenuLayout(main_snap, viewport.virt_w, "",
          [](dwg2::recomp_menu::Box, uint32_t) {}, [](auto...) {}, [](auto...) {},
          [&](auto box, int id, int sub) {
            main_hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
          });
      dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0);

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
      dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0);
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
        dwg2::recomp_menu::UpdateHitRects(v_hits, v_modal.view, v_modal.main_scroll, 0);
        CHECK(dwg2::recomp_menu::HandleMouseDown(
            (v_hits[1].x0 + v_hits[1].x1) / 2, (v_hits[1].y0 + v_hits[1].y1) / 2, act, now));
        CHECK(m_voice_restarts == 1 && dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
        CHECK(dwg2::recomp_menu::Snapshot(act).pending_voice_language == 0);
        dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0);
        CHECK(dwg2::recomp_menu::HandleMouseDown((voice_right.x0 + voice_right.x1) / 2, vc_y, act, now));
        CHECK(dwg2::recomp_menu::HandleMouseDown(vc_x, vc_y, act, now));
        CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kConfirmVoiceRestart);
        dwg2::recomp_menu::UpdateHitRects(v_hits, dwg2::recomp_menu::View::kConfirmVoiceRestart,
                                          main_snap.main_scroll, 0);
        CHECK(dwg2::recomp_menu::HandleMouseDown(
            (v_hits[0].x0 + v_hits[0].x1) / 2, (v_hits[0].y0 + v_hits[0].y1) / 2, act, now));
        CHECK(m_voice == 1 && m_voice_restarts == 2);
        CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);
        m_voice = 0;
        dwg2::recomp_menu::UpdateHitRects(main_hits, main_snap.view, main_snap.main_scroll, 0);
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
    dwg2::recomp_menu::UpdateHitRects(modal_hits, lang_modal.view, lang_modal.main_scroll, 0);
    const auto lang_yes = modal_hits.front();
    CHECK(dwg2::recomp_menu::HandleMouseDown(
        (lang_yes.x0 + lang_yes.x1) / 2, (lang_yes.y0 + lang_yes.y1) / 2, act, now));
    CHECK(m_lang == 4 && m_lang_restarts == 4);
    CHECK(dwg2::recomp_menu::Snapshot(act).view == dwg2::recomp_menu::View::kMain);

    dwg2::recomp_menu::SetOpen(false);
    for (int i = 0; i < 3; ++i) dwg2::input::Set(i, saved_profiles[i]);
  }

  // Layout and hit bounds for small, 16:10, 4:3, 4K, ultrawide and portrait windows across all 6
  // languages and main scroll offsets (top, middle, bottom).
  {
    using namespace dwg2::recomp_menu;
    const auto pack = dwg2::ui_assets::detail::BuildFallbackPack();
    MenuSnapshot snap{};
    snap.open = true;
    snap.fov = 100;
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
        std::pair{640, 360}, std::pair{1024, 576}, std::pair{1280, 800},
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
      snap.toast = t.toast_jp_voices_missing;
      for (auto [width, height] : sizes) {
        auto vp = ComputeViewport(float(width), float(height));
        for (const auto view : {View::kMain, View::kControlsWizard, View::kConfirmRestart,
                                View::kConfirmQuit, View::kConfirmLanguageRestart,
                                View::kConfirmRegionSwitch, View::kConfirmVoiceRestart,
                                View::kConfirmFmvExtract, View::kExtractingFmv}) {
          snap.base_region =
              ((view == View::kConfirmFmvExtract || view == View::kConfirmRegionSwitch) &&
               (width % 3 == 0))
                  ? 1
                  : 0;
          snap.view = view;
          const int max_scroll = (view == View::kMain) ? MaxMainScroll() : 0;
          for (int sc = 0; sc <= max_scroll; ++sc) {
            snap.main_scroll = sc;
            const bool expect_about =
                (view != View::kMain) ||
                (LastVisibleMainRow(snap.main_scroll) == kMainRowCount - 1);
            const bool is_modal =
                view == View::kConfirmRestart || view == View::kConfirmQuit ||
                view == View::kConfirmLanguageRestart || view == View::kConfirmRegionSwitch ||
                view == View::kConfirmVoiceRestart || view == View::kConfirmFmvExtract ||
                view == View::kExtractingFmv;
            const char* expected_modal_body =
                (view == View::kExtractingFmv)
                    ? t.fmv_extracting_body
                    : ((view == View::kConfirmRegionSwitch)
                           ? (snap.base_region == 1 ? t.region_switch_to_en_body
                                                    : t.region_switch_to_jp_body)
                           : ((view == View::kConfirmFmvExtract)
                                  ? (snap.base_region == 1 ? t.fmv_extract_en_body
                                                           : t.fmv_extract_jp_body)
                                  : (view == View::kConfirmVoiceRestart
                                         ? t.voice_restart_body
                                         : (view == View::kConfirmLanguageRestart
                                                ? t.lang_restart_body
                                                : t.unsaved_lost))));
            std::vector<Box> text_slots;
            std::vector<HitRect> hits;
            std::string modal_body_joined;
            int scrim_count = 0;
            bool saw_progress_label = false;
            size_t tri_count = 0;
            bool expected_title_visible = false;
            bool expected_blurb_visible = (view != View::kMain);
            bool expected_version_visible = (view != View::kMain);
            bool geometry_ok = true;
            const auto require = [&](bool condition) { geometry_ok &= condition; };
            const auto check_box = [&](Box box) {
              require(box.x0 >= 0 && box.y0 >= 0 && box.x1 <= vp.virt_w && box.y1 <= vp.virt_h);
              require(box.Width() > 0 && box.Height() > 0);
            };
            DrawMenuLayout(snap, vp.virt_w, "120 FPS / 120 SWAP", [&](Box box, uint32_t) {
              check_box(box);
              if (box.x0 == 0 && box.y0 == 0 && box.x1 == vp.virt_w && box.y1 == vp.virt_h) {
                ++scrim_count;
                text_slots.clear(); // The confirmation scrim starts a new visual layer.
                modal_body_joined.clear();
              }
            }, [&](float x0, float y0, float x1, float y1, float x2, float y2, uint32_t) {
              for (float px : {x0, x1, x2}) require(px >= 0.0f && px <= vp.virt_w);
              for (float py : {y0, y1, y2}) {
                require(py >= 0.0f && py <= vp.virt_h);
                require(py < kMainViewTop || py > kMainViewBottom);
              }
              ++tri_count;
            }, [&](Box box, std::string_view label, float size, uint32_t, Align align) {
              check_box(box);
              if (view == View::kMain) {
                require(box.y1 <= 100.0f || box.y0 >= 624.0f ||
                        (box.y0 >= kMainViewTop && box.y1 <= kMainViewBottom));
              }
              if (label.empty()) return;
              float advance = 0;
              for (size_t i = 0; i < label.size();) {
                const uint32_t cp = dwg2::ui_assets::NextUtf8Codepoint(label, i);
                if (lang != kLangJapanese) require(pack.HasGlyph(cp));
                advance += pack.GlyphForCodepoint(cp).advance;
              }
              const auto place = PlaceText(box, advance, size, align);
              if (is_modal && scrim_count >= 2 && box.y0 >= 298.0f && box.y1 <= 402.0f) {
                require(place.scale >= 0.65f);  // Fallback 5x7 font is monospace (~18px/char).
                if (!modal_body_joined.empty()) modal_body_joined.push_back(' ');
                modal_body_joined.append(label);
              }
              if (view == View::kExtractingFmv && label == "50% (3/6)") {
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
                  (view == View::kControlsWizard && label == t.title_wizard) ||
                  (view == View::kConfirmRestart && label == t.restart_title) ||
                  (view == View::kConfirmQuit && label == t.quit_title) ||
                  ((view == View::kConfirmLanguageRestart || view == View::kConfirmVoiceRestart) &&
                   label == t.lang_restart_title) ||
                  (view == View::kConfirmRegionSwitch && label == t.region_switch_title) ||
                  (view == View::kConfirmFmvExtract && label == t.fmv_extract_title) ||
                  (view == View::kExtractingFmv && label == t.fmv_extracting_title);
              if (view == View::kMain && label == t.made_by) expected_blurb_visible = true;
              if (view == View::kMain &&
                  label == l10n::FormatVersion(snap.language, snap.version_text)) {
                expected_version_visible = true;
              }
            }, [&](Box box, int id, int sub) {
              check_box(box);
              float x = (box.x0 + box.x1) / 2, y = (box.y0 + box.y1) / 2, vx = 0, vy = 0;
              require(ScreenToVirtual(vp.ox + x * vp.scale, vp.oy + y * vp.scale,
                                      float(width), float(height), vx, vy));
              require(std::abs(vx - x) < 0.001f && std::abs(vy - y) < 0.001f);
              hits.push_back({box.x0, box.y0, box.x1, box.y1, id, sub});
            });
            CHECK(geometry_ok);
            CHECK(expected_title_visible);
            CHECK(expected_blurb_visible == expect_about);
            CHECK(expected_version_visible == expect_about);
            if (is_modal) {
              if (lang == kLangJapanese) CHECK(strip_spaces(modal_body_joined) == strip_spaces(expected_modal_body));
              else CHECK(modal_body_joined == expected_modal_body);
            }
            if (view == View::kExtractingFmv) {
              CHECK(saw_progress_label);
              CHECK(hits.empty());
            }
            if (view == View::kMain) {
              const size_t expected_tris =
                  ((snap.main_scroll > 0) ? 2u : 0u) +
                  ((LastVisibleMainRow(snap.main_scroll) < kMainRowCount - 1) ? 2u : 0u);
              CHECK(tri_count == expected_tris);
              if (snap.main_scroll == 0) {
                auto find_row = [&](int item) -> HitRect {
                  for (const auto& h : hits) {
                    if (h.id == kHitMainRow && h.sub == item) return h;
                  }
                  return {};
                };
                const auto p_hit = find_row(kPause);
                const auto r_hit = find_row(kRestart);
                const auto q_hit = find_row(kQuitGame);
                CHECK(p_hit.id == kHitMainRow && r_hit.id == kHitMainRow &&
                      q_hit.id == kHitMainRow);
                CHECK(p_hit.x0 < r_hit.x0 && r_hit.x0 < q_hit.x0);
              }
            }
            if (view == View::kConfirmRestart || view == View::kConfirmQuit ||
                view == View::kConfirmLanguageRestart || view == View::kConfirmRegionSwitch ||
                view == View::kConfirmVoiceRestart || view == View::kConfirmFmvExtract) {
              CHECK(hits.size() == 2 && hits[0].id == kHitQuitYes && hits[1].id == kHitQuitNo);
            }
          }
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
    auto verify_all_6_languages = [&](const dwg2::ui_assets::AssetPack& pack) -> bool {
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
        if (!check_sv(dwg2::recomp_menu::l10n::FormatFov(lang, 50))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::FormatDeadzone(lang, 15))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::FormatVersion(lang, "0.8.8-alpha"))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::VoiceLanguageName(lang, 0))) return false;
        if (!check_sv(dwg2::recomp_menu::l10n::VoiceLanguageName(lang, 1))) return false;
        const auto& s = dwg2::recomp_menu::l10n::Get(lang);
        for (const char* field : {
                 s.title_main, s.title_wizard, s.close_word, s.back, s.grp_file, s.grp_display,
                 s.grp_performance, s.grp_controls, s.grp_language, s.grp_about, s.restart,
                 s.pause, s.resume, s.quit_game, s.fullscreen, s.off, s.on, s.resolution,
                 s.applying_res, s.fov_default, s.fov_prefix, s.fov_mark_default, s.fov_mark_rec,
                 s.frame_rate, s.uncapped, s.fps_note, s.fps_counter, s.vsync, s.turbo_mode,
                 s.reciprocal_friendship, s.on_recommended, s.reciprocal_note,
                 s.autosave, s.autosave_note,
                 s.button_prompts, s.prompt_auto, s.prompt_keyboard, s.configure_controls,
                 s.voice_language_label, s.fmv_language_label, s.voice_english, s.voice_japanese,
                 s.language_label, s.version_prefix, s.unknown, s.made_by, s.check_updates,
                 s.footer_hint, s.restart_title, s.quit_title, s.lang_restart_title,
                 s.fmv_extract_title, s.fmv_extracting_title, s.region_switch_title,
                 s.unsaved_lost, s.lang_restart_body, s.voice_restart_body,
                 s.fmv_extract_jp_body, s.fmv_extract_en_body, s.fmv_extracting_body,
                 s.region_switch_to_jp_body, s.region_switch_to_en_body, s.yes, s.no,
                 s.switch_and_restart, s.cancel, s.wiz_keyboard, s.wiz_press_input, s.wiz_hint,
                 s.wiz_waiting, s.wiz_deadzone_prefix, s.wiz_defaults, s.wiz_save,
                 s.toast_capture_kb, s.toast_capture_gp, s.toast_save_err, s.toast_saved_controls,
                 s.toast_cleared, s.toast_defaults, s.toast_cancelled, s.toast_updated,
                 s.toast_restart_launcher, s.toast_restart_err, s.toast_lang_saved_no_launcher,
                 s.toast_voice_saved_no_launcher, s.toast_update_launcher, s.toast_update_err,
                 s.toast_update_checking, s.toast_res_pending, s.toast_save_fullscreen_err,
                 s.toast_save_fov_err, s.toast_save_fps_err, s.toast_save_fps_counter_err,
                 s.toast_save_vsync_err, s.toast_save_turbo_err, s.toast_save_reciprocal_err, s.toast_save_autosave_err, s.toast_save_prompts_err,
                 s.toast_save_language_err, s.toast_save_voice_err, s.toast_save_fmv_err,
                 s.toast_jp_voices_missing, s.toast_en_voices_missing, s.toast_fmv_jp_iso_missing,
                 s.toast_fmv_usa_iso_missing, s.toast_fmv_extract_ok, s.toast_fmv_extract_err,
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
      CHECK(verify_all_6_languages(usa_pack));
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
      CHECK(verify_all_6_languages(jp_pack));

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
  return 0;
}
