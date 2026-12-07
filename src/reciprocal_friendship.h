#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace dwg2::reciprocal_friendship {

inline constexpr int32_t kMaxPilots = 80;
inline constexpr int32_t kPlayablePilotCount = 40;
inline constexpr int32_t kMinAffinity = 0;
inline constexpr int32_t kMaxAffinity = 1000;
inline constexpr uint8_t kFlagMet = 0x08u;

inline constexpr uint16_t ClampAffinity(int32_t value) {
  return static_cast<uint16_t>(std::clamp(value, kMinAffinity, kMaxAffinity));
}

inline constexpr int32_t AffinityTier(uint16_t value) {
  if (value >= 800u) return 6;
  if (value >= 650u) return 5;
  if (value >= 550u) return 4;
  if (value >= 450u) return 3;
  if (value >= 350u) return 2;
  if (value >= 200u) return 1;
  return 0;
}

inline constexpr bool CanMirrorPair(int32_t subject, int32_t target, uint32_t active_count) {
  if (subject < 0 || target < 0 || subject == target) return false;
  if (subject >= kPlayablePilotCount || target >= kPlayablePilotCount) return false;
  return static_cast<uint32_t>(subject) < active_count &&
         static_cast<uint32_t>(target) < active_count;
}

inline bool ApplyReverseDelta(uint16_t rev_before, uint8_t rev_flag_before, int32_t delta,
                              uint16_t& rev_after, uint8_t& rev_flag_after) {
  if (delta == 0) return false;
  rev_after = ClampAffinity(static_cast<int32_t>(rev_before) + delta);
  rev_flag_after = static_cast<uint8_t>(rev_flag_before | kFlagMet);
  return true;
}

inline bool ApplyReverseSet(uint16_t rev_before, uint8_t rev_flag_before, int32_t raw_val,
                            uint16_t& rev_after, uint8_t& rev_flag_after) {
  const uint16_t clamped = ClampAffinity(raw_val);
  // Promotion-safe when assigning Neutral/Friendship upward so higher bonds are never demoted.
  rev_after = (raw_val >= 500) ? std::max(rev_before, clamped) : clamped;
  rev_flag_after = static_cast<uint8_t>(rev_flag_before | kFlagMet);
  return true;
}

inline bool NeedsProbe(uint16_t before, bool is_drift, uint16_t& temp_out) {
  if (is_drift) {
    if (before < 50u) {
      temp_out = 100u;
      return true;
    }
    if (before > 950u) {
      temp_out = 900u;
      return true;
    }
    return false;
  }
  if (before < 200u || before > 800u) {
    temp_out = 500u;
    return true;
  }
  return false;
}

struct MissionTracker {
  bool active = false;
  int32_t pilot = -1;
  bool enabled_snapshot = false;
  bool has_last_mission = false;
  bool last_mission_enabled = false;
  std::array<int32_t, kMaxPilots> pending_delta{};
  std::array<bool, kMaxPilots> touched{};

  bool BeginOrResume(int32_t current_pilot, bool current_setting, bool working_matches_saved) {
    const bool had_active = active;
    const int32_t prev_pilot = pilot;
    const bool prev_enabled = enabled_snapshot;
    bool had_pending = false;
    for (int32_t d : pending_delta) {
      if (d != 0) {
        had_pending = true;
        break;
      }
    }
    if (!active || current_pilot != pilot || working_matches_saved) {
      pending_delta.fill(0);
      touched.fill(false);
      active = (current_pilot >= 0);
      pilot = current_pilot;
      enabled_snapshot = current_setting;
      return active &&
             (!had_active || prev_pilot != pilot || prev_enabled != enabled_snapshot || had_pending);
    }
    return false;
  }

  void Accumulate(int32_t target, int32_t delta) {
    if (!active || target < 0 || target >= kMaxPilots) return;
    touched[target] = true;
    pending_delta[target] += delta;
  }

  std::array<int32_t, kMaxPilots> FinishVictory(bool& out_enabled) {
    out_enabled = active && enabled_snapshot;
    has_last_mission = active;
    last_mission_enabled = out_enabled;
    active = false;
    auto copy = pending_delta;
    pending_delta.fill(0);
    touched.fill(false);
    return copy;
  }

  void ResetAll() {
    active = false;
    pilot = -1;
    enabled_snapshot = false;
    has_last_mission = false;
    last_mission_enabled = false;
    pending_delta.fill(0);
    touched.fill(false);
  }
};

}  // namespace dwg2::reciprocal_friendship
