#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <windows.h>

#include "reciprocal_friendship.h"

REXCVAR_DEFINE_BOOL(dwg2_affinity_trace, false, "DWG2", "Log verbose affinity writer diagnostics");

extern "C" {
void DWG2_IMP_AFF_POS_A(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_POS_B(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_NEG(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_EOM(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_DRIFT(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_BATCH(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_SCRIPT_ONE(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_SCRIPT_ALL(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_SCRIPT_PLAYABLE(PPCContext&, uint8_t*);
void DWG2_IMP_AFF_ACTIVE(PPCContext&, uint8_t*);
}

namespace dwg2::affinity_hooks {

inline bool SettingEnabled() {
  using QueryFn = int (*)(int);
  static QueryFn fn = []() -> QueryFn {
    HMODULE mod = GetModuleHandleW(L"rexruntime.dll");
    return mod ? reinterpret_cast<QueryFn>(GetProcAddress(mod, "Dwg2GraphicsValue")) : nullptr;
  }();
  return fn ? (fn(16) != 0) : false;
}

inline uint16_t LoadU16(uint8_t* base, uint32_t addr) {
  if (!addr || uint64_t(addr) + 2ull > 0x100000000ULL) return 0;
  return __builtin_bswap16(*(volatile uint16_t*)(base + addr + DWG2_PHYS_OFFSET(addr)));
}

inline void StoreU16(uint8_t* base, uint32_t addr, uint16_t value) {
  if (!addr || uint64_t(addr) + 2ull > 0x100000000ULL) return;
  *(volatile uint16_t*)(base + addr + DWG2_PHYS_OFFSET(addr)) = __builtin_bswap16(value);
}

inline uint8_t LoadU8(uint8_t* base, uint32_t addr) {
  if (!addr || uint64_t(addr) + 1ull > 0x100000000ULL) return 0;
  return REX_LOAD_U8(addr);
}

inline void StoreU8(uint8_t* base, uint32_t addr, uint8_t value) {
  if (!addr || uint64_t(addr) + 1ull > 0x100000000ULL) return;
  REX_STORE_U8(addr, value);
}

inline uint32_t ActiveCount(uint8_t* base) {
  return std::min<uint32_t>(REX_LOAD_U32(dwg2::addrs::kActivePilotCount),
                            static_cast<uint32_t>(dwg2::reciprocal_friendship::kMaxPilots));
}

inline int32_t ActivePilot(uint8_t* base) {
  const uint32_t count = ActiveCount(base);
  const int16_t idx = static_cast<int16_t>(LoadU16(base, dwg2::addrs::kActiveWorkingStruct));
  return (idx >= 0 && static_cast<uint32_t>(idx) < count) ? int32_t(idx) : -1;
}

inline uint32_t PilotRecordAddr(int32_t subj) {
  return dwg2::addrs::kPilotRecords + static_cast<uint32_t>(subj) * 1696u;
}

inline bool WorkingAffinityMatchesSaved(uint8_t* base, int32_t active) {
  const uint32_t count = ActiveCount(base);
  if (active < 0 || static_cast<uint32_t>(active) >= count) return false;
  const uint32_t saved_addr = PilotRecordAddr(active) + 0x60u;
  const uint32_t work_addr = dwg2::addrs::kActiveWorkingStruct + 352u;
  return std::memcmp(base + saved_addr + DWG2_PHYS_OFFSET(saved_addr),
                     base + work_addr + DWG2_PHYS_OFFSET(work_addr),
                     static_cast<size_t>(count) * 2u) == 0;
}

inline bool MirrorToSavedRow(uint8_t* base, int32_t subj, int32_t targ, int32_t delta,
                             bool is_set = false, int32_t raw_set_val = 0) {
  const uint32_t count = ActiveCount(base);
  if (!dwg2::reciprocal_friendship::CanMirrorPair(subj, targ, count)) return false;
  const uint32_t rev_rec = PilotRecordAddr(targ);
  const uint32_t aff_addr = rev_rec + 0x60u + static_cast<uint32_t>(subj) * 2u;
  const uint32_t flg_addr = rev_rec + 0x10u + static_cast<uint32_t>(subj);
  const uint16_t rev_before = LoadU16(base, aff_addr);
  const uint8_t flg_before = LoadU8(base, flg_addr);
  uint16_t rev_after = rev_before;
  uint8_t flg_after = flg_before;
  const bool changed = is_set
      ? dwg2::reciprocal_friendship::ApplyReverseSet(rev_before, flg_before, raw_set_val, rev_after, flg_after)
      : dwg2::reciprocal_friendship::ApplyReverseDelta(rev_before, flg_before, delta, rev_after, flg_after);
  if (!changed) return false;
  StoreU16(base, aff_addr, rev_after);
  StoreU8(base, flg_addr, flg_after);
  return true;
}

inline std::mutex g_tracker_mutex;
inline dwg2::reciprocal_friendship::MissionTracker g_tracker;
inline std::atomic<bool> g_tracker_active_hint{false};
inline thread_local bool g_in_hook = false;

inline void ResetTracker() {
  if (!g_tracker_active_hint.load(std::memory_order_acquire)) return;
  bool was_active = false;
  {
    std::lock_guard lock(g_tracker_mutex);
    was_active = g_tracker.active || g_tracker.has_last_mission;
    g_tracker.ResetAll();
    g_tracker_active_hint.store(false, std::memory_order_release);
  }
  if (was_active) {
    REXLOG_INFO("DWG2 reciprocal friendship: tracker reset");
  }
}

struct ReentryGuard {
  bool entered = false;
  ReentryGuard() {
    if (!g_in_hook) {
      g_in_hook = true;
      entered = true;
    }
  }
  ~ReentryGuard() {
    if (entered) g_in_hook = false;
  }
};

inline void HandleSingleBattleWriter(const char* name, void (*orig)(PPCContext&, uint8_t*),
                                     PPCContext& ctx, uint8_t* base, bool is_pos_a) {
  ReentryGuard guard;
  if (!guard.entered) {
    orig(ctx, base);
    return;
  }
  const int32_t active = ActivePilot(base);
  const bool setting = SettingEnabled();
  bool mirror_on = false;
  bool started_new = false;
  {
    std::lock_guard lock(g_tracker_mutex);
    const bool matches_saved = WorkingAffinityMatchesSaved(base, active);
    if (is_pos_a) {
      started_new = g_tracker.BeginOrResume(active, setting, matches_saved);
    } else if (!g_tracker.active && active >= 0) {
      started_new = g_tracker.BeginOrResume(active, setting, matches_saved);
    }
    g_tracker_active_hint.store(g_tracker.active || g_tracker.has_last_mission,
                                std::memory_order_release);
    mirror_on = g_tracker.active && g_tracker.enabled_snapshot;
  }
  if (started_new) {
    REXLOG_INFO("DWG2 reciprocal friendship: mission start active={} enabled={}", active, mirror_on);
  }

  const bool trace = REXCVAR_GET(dwg2_affinity_trace);
  if (!mirror_on && !trace) {
    orig(ctx, base);
    return;
  }

  const uint32_t rec = ctx.r3.u32;
  const uint32_t targ = ctx.r4.u32;
  const uint32_t work_rec = dwg2::addrs::kActiveWorkingStruct + 256u;
  const bool valid_entry = (rec == work_rec) && (targ < dwg2::reciprocal_friendship::kMaxPilots);
  if (!valid_entry) {
    orig(ctx, base);
    return;
  }

  const uint32_t aff_addr = rec + 0x60u + targ * 2u;
  const uint16_t before = LoadU16(base, aff_addr);
  uint16_t temp = before;
  const bool probed = mirror_on && dwg2::reciprocal_friendship::NeedsProbe(before, false, temp);
  if (probed) StoreU16(base, aff_addr, temp);

  orig(ctx, base);

  const uint16_t raw_after = LoadU16(base, aff_addr);
  const int32_t delta = static_cast<int32_t>(raw_after) - static_cast<int32_t>(temp);
  uint16_t final_fwd = raw_after;
  if (probed) {
    final_fwd = dwg2::reciprocal_friendship::ClampAffinity(static_cast<int32_t>(before) + delta);
    StoreU16(base, aff_addr, final_fwd);
    ctx.r3.s32 = dwg2::reciprocal_friendship::AffinityTier(final_fwd) -
                 dwg2::reciprocal_friendship::AffinityTier(before);
  }
  if (mirror_on && delta != 0) {
    std::lock_guard lock(g_tracker_mutex);
    g_tracker.Accumulate(static_cast<int32_t>(targ), delta);
  }
  if (trace) {
    REXLOG_INFO("DWG2 affinity trace: fn={} active={} target={} fwd={}->{} delta={:+d} probed={}",
                name, active, targ, before, final_fwd, delta, probed);
  }
}

inline void HandleDrift(PPCContext& ctx, uint8_t* base) {
  ReentryGuard guard;
  if (!guard.entered) {
    DWG2_IMP_AFF_DRIFT(ctx, base);
    return;
  }
  const int32_t active = ActivePilot(base);
  const uint32_t count = ActiveCount(base);
  const uint32_t rec = ctx.r3.u32;
  bool mirror_on = false;
  std::array<int32_t, dwg2::reciprocal_friendship::kMaxPilots> mission_deltas{};
  {
    std::lock_guard lock(g_tracker_mutex);
    if (g_tracker.active) {
      mission_deltas = g_tracker.FinishVictory(mirror_on);
    } else {
      mirror_on = SettingEnabled();
      g_tracker.has_last_mission = (active >= 0);
      g_tracker.last_mission_enabled = mirror_on;
    }
    g_tracker_active_hint.store(g_tracker.active || g_tracker.has_last_mission,
                                std::memory_order_release);
  }

  const bool trace = REXCVAR_GET(dwg2_affinity_trace);
  if (!mirror_on && !trace) {
    DWG2_IMP_AFF_DRIFT(ctx, base);
    return;
  }

  const bool valid_rec = (rec != 0 && uint64_t(rec) + 0x6A0ull <= 0x100000000ULL);
  std::array<uint16_t, dwg2::reciprocal_friendship::kMaxPilots> before{};
  std::array<uint16_t, dwg2::reciprocal_friendship::kMaxPilots> temp{};
  std::array<bool, dwg2::reciprocal_friendship::kMaxPilots> probed{};
  if (valid_rec) {
    for (uint32_t t = 0; t < count; ++t) {
      const uint32_t addr = rec + 0x60u + t * 2u;
      before[t] = LoadU16(base, addr);
      temp[t] = before[t];
      if (mirror_on && dwg2::reciprocal_friendship::NeedsProbe(before[t], true, temp[t])) {
        probed[t] = true;
        StoreU16(base, addr, temp[t]);
      }
    }
  }

  DWG2_IMP_AFF_DRIFT(ctx, base);

  int mirrored = 0;
  if (valid_rec && mirror_on && active >= 0) {
    for (uint32_t t = 0; t < count; ++t) {
      const uint32_t addr = rec + 0x60u + t * 2u;
      const uint16_t raw_after = LoadU16(base, addr);
      const int32_t drift_delta = static_cast<int32_t>(raw_after) - static_cast<int32_t>(temp[t]);
      if (probed[t]) {
        StoreU16(base, addr,
                 dwg2::reciprocal_friendship::ClampAffinity(static_cast<int32_t>(before[t]) + drift_delta));
      }
      const int32_t total_delta = mission_deltas[t] + drift_delta;
      if (total_delta != 0 && MirrorToSavedRow(base, active, static_cast<int32_t>(t), total_delta)) {
        ++mirrored;
      }
    }
    REXLOG_INFO("DWG2 reciprocal friendship: mission commit active={} mirrored_pairs={}", active, mirrored);
  }
}

inline void HandleBatch(PPCContext& ctx, uint8_t* base) {
  ReentryGuard guard;
  if (!guard.entered) {
    DWG2_IMP_AFF_BATCH(ctx, base);
    return;
  }
  bool mirror_on = false;
  {
    std::lock_guard lock(g_tracker_mutex);
    mirror_on = g_tracker.has_last_mission ? g_tracker.last_mission_enabled : SettingEnabled();
    g_tracker.has_last_mission = false;
    g_tracker_active_hint.store(g_tracker.active || g_tracker.has_last_mission,
                                std::memory_order_release);
  }
  const bool trace = REXCVAR_GET(dwg2_affinity_trace);
  if (!mirror_on && !trace) {
    DWG2_IMP_AFF_BATCH(ctx, base);
    return;
  }

  const uint32_t entries = ctx.r4.u32;
  const int32_t subj = ctx.r5.s32;
  struct Slot {
    uint16_t target = 9999;
    int16_t val = 0;
    uint16_t op_mode = 0;
  };
  std::array<Slot, 3> slots{};
  if (entries && uint64_t(entries) + 344ull <= 0x100000000ULL) {
    for (uint32_t i = 0; i < 3u; ++i) {
      const uint32_t slot_addr = entries + 320u + i * 8u;
      const uint16_t t = LoadU16(base, slot_addr + 0u);
      slots[i].target = t;
      if (t == 9999u) break;
      slots[i].val = static_cast<int16_t>(LoadU16(base, slot_addr + 2u));
      slots[i].op_mode = LoadU16(base, slot_addr + 4u);
    }
  }

  DWG2_IMP_AFF_BATCH(ctx, base);

  if (mirror_on) {
    int mirrored = 0;
    for (const auto& s : slots) {
      if (s.target == 9999u) break;
      const bool is_set = (s.op_mode == 1u);
      if (MirrorToSavedRow(base, subj, static_cast<int32_t>(s.target), static_cast<int32_t>(s.val),
                           is_set, static_cast<int32_t>(s.val))) {
        ++mirrored;
      }
    }
    if (mirrored > 0) {
      REXLOG_INFO("DWG2 reciprocal friendship: results commit subj={} mirrored_slots={}", subj, mirrored);
    }
  }
}

inline void HandleMatrixWriter(const char* name, void (*orig)(PPCContext&, uint8_t*),
                               PPCContext& ctx, uint8_t* base, bool allow_probe) {
  ReentryGuard guard;
  if (!guard.entered) {
    orig(ctx, base);
    return;
  }
  const int32_t active = ActivePilot(base);
  const uint32_t count = ActiveCount(base);
  const bool in_battle = [&] {
    std::lock_guard lock(g_tracker_mutex);
    return g_tracker.active;
  }();
  const bool mirror_on = in_battle
      ? ([&] { std::lock_guard lock(g_tracker_mutex); return g_tracker.enabled_snapshot; }())
      : SettingEnabled();
  const bool trace = REXCVAR_GET(dwg2_affinity_trace);
  if (!mirror_on && !trace) {
    orig(ctx, base);
    return;
  }

  std::array<uint16_t, dwg2::reciprocal_friendship::kMaxPilots> saved_before{};
  std::array<uint16_t, dwg2::reciprocal_friendship::kMaxPilots> work_before{};
  std::array<uint16_t, dwg2::reciprocal_friendship::kMaxPilots> saved_temp{};
  std::array<bool, dwg2::reciprocal_friendship::kMaxPilots> saved_probed{};
  const uint32_t work_base = dwg2::addrs::kActiveWorkingStruct + 352u;
  const uint32_t saved_base = (active >= 0) ? (PilotRecordAddr(active) + 0x60u) : 0u;
  for (uint32_t t = 0; t < count; ++t) {
    work_before[t] = LoadU16(base, work_base + t * 2u);
    if (saved_base) {
      saved_before[t] = LoadU16(base, saved_base + t * 2u);
      saved_temp[t] = saved_before[t];
      if (mirror_on && allow_probe && !in_battle &&
          dwg2::reciprocal_friendship::NeedsProbe(saved_before[t], false, saved_temp[t])) {
        saved_probed[t] = true;
        StoreU16(base, saved_base + t * 2u, saved_temp[t]);
      }
    }
  }

  orig(ctx, base);

  if (mirror_on && active >= 0) {
    int mirrored = 0;
    for (uint32_t t = 0; t < count; ++t) {
      const uint16_t work_after = LoadU16(base, work_base + t * 2u);
      const int32_t work_delta = static_cast<int32_t>(work_after) - static_cast<int32_t>(work_before[t]);
      if (in_battle && work_delta != 0) {
        std::lock_guard lock(g_tracker_mutex);
        g_tracker.Accumulate(static_cast<int32_t>(t), work_delta);
      }
      if (saved_base) {
        const uint16_t raw_sa = LoadU16(base, saved_base + t * 2u);
        const int32_t saved_delta = static_cast<int32_t>(raw_sa) - static_cast<int32_t>(saved_temp[t]);
        if (saved_probed[t]) {
          StoreU16(base, saved_base + t * 2u,
                   dwg2::reciprocal_friendship::ClampAffinity(static_cast<int32_t>(saved_before[t]) + saved_delta));
        }
        if (saved_delta != 0 && MirrorToSavedRow(base, active, static_cast<int32_t>(t), saved_delta)) {
          ++mirrored;
        }
      }
    }
    if (mirrored > 0) {
      REXLOG_INFO("DWG2 reciprocal friendship: {} active={} mirrored_pairs={}", name, active, mirrored);
    }
  }
}

}  // namespace dwg2::affinity_hooks

extern "C" void DWG2_SUB_AFF_POS_A(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleSingleBattleWriter("WriterPosA", DWG2_IMP_AFF_POS_A, ctx, base, true);
}
extern "C" void DWG2_SUB_AFF_POS_B(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleSingleBattleWriter("WriterPosB", DWG2_IMP_AFF_POS_B, ctx, base, false);
}
extern "C" void DWG2_SUB_AFF_NEG(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleSingleBattleWriter("WriterNeg", DWG2_IMP_AFF_NEG, ctx, base, false);
}
extern "C" void DWG2_SUB_AFF_EOM(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleSingleBattleWriter("WriterEOM", DWG2_IMP_AFF_EOM, ctx, base, false);
}
extern "C" void DWG2_SUB_AFF_DRIFT(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleDrift(ctx, base);
}
extern "C" void DWG2_SUB_AFF_BATCH(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleBatch(ctx, base);
}
extern "C" void DWG2_SUB_AFF_SCRIPT_ONE(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleMatrixWriter("ScriptOne", DWG2_IMP_AFF_SCRIPT_ONE, ctx, base, false);
}
extern "C" void DWG2_SUB_AFF_SCRIPT_ALL(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleMatrixWriter("ScriptAll", DWG2_IMP_AFF_SCRIPT_ALL, ctx, base, true);
}
extern "C" void DWG2_SUB_AFF_SCRIPT_PLAYABLE(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleMatrixWriter("ScriptPlayable", DWG2_IMP_AFF_SCRIPT_PLAYABLE, ctx, base, true);
}
extern "C" void DWG2_SUB_AFF_ACTIVE(PPCContext& ctx, uint8_t* base) {
  dwg2::affinity_hooks::HandleMatrixWriter("ActiveWriter", DWG2_IMP_AFF_ACTIVE, ctx, base, false);
}
