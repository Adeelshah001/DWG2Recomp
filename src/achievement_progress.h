#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include "region_addrs.h"

namespace dwg2::recomp_menu {
struct Goal { int current = 0, target = 0; };
using Goals = std::array<Goal, 31>;

// Read a snapshot of the loaded career. These counts never grant an award.
// The game can defer its actual unlock until the next save.
template<class ReadBlock>
Goals SampleGoals(uint32_t title, ReadBlock read) {
  Goals goals{};
  const bool jp = title == 0x4E4D07FB;
  if (!jp && title != 0x4E4D0800) return goals;
  const auto& a = jp ? addrs::kJapaneseGoals : addrs::kWesternGoals;
  auto u16 = [](const auto& b, int i) { return (int(b[i]) << 8) | b[i+1]; };
  auto u32 = [&](const auto& b, int i) { return (uint32_t(u16(b,i)) << 16) | u16(b,i+2); };
  auto counts = read(a.counts, 32);
  if (counts.empty()) return goals;
  const auto pilots = u32(counts,0), suits = u32(counts,8), missions = u32(counts,24);
  if (pilots < 40 || pilots > 80 || suits < 66 || suits > 128 ||
      missions < 383 || missions > 560) return goals;
  auto set = [&](int id, uint64_t current, int target) {
    goals[id] = {int(std::min<uint64_t>(current, target)),target};
  };
  if (auto b = read(a.official, 6*32); !b.empty()) {
    int cleared = 0;
    for (int i = 0; i < 6; ++i) cleared += (b[i*32+6] & 4) != 0;
    set(1,cleared,1);
    set(2,cleared,6);
  }
  if (auto b = read(a.missions, missions*84); !b.empty()) {
    int complete = 0;
    for (int i = 32; i < 380; ++i) complete += (u32(b,i*84+80) & 4) != 0;
    set(8,complete,348);
    if (auto indices = read(a.story_indices,40*4); !indices.empty()) {
      int stories = 0;
      for (int i = 0; i < 40; ++i) {
        auto index = u32(indices,4*i);
        if (index >= missions) { stories = -1; break; }
        stories += (b[index*84+i] & 4) != 0;
      }
      constexpr int targets[] = {1,5,10,15,40};
      if (stories >= 0)
        for (int i = 0; i < 5; ++i) set(3+i,stories,targets[i]);
    }
  }
  if (auto b = read(a.story_flags,4); !b.empty())
    set(9,std::popcount(u32(b,0) & 0x0FC00000u),6);
  if (auto b = read(a.pilots,40*80); !b.empty()) {
    int level = 0, skills = 0, licenses = 0, flags = 0, newtypes = 0;
    for (int i = 0; i < 40*80; i += 80) {
      if (b[i+35] <= 49) level = std::max(level,1 + b[i+35]);
      const uint64_t mask = (uint64_t(u32(b,i+56)) << 32) | u32(b,i+60);
      skills = std::max(skills,std::popcount(mask & ((1ULL << 37)-1) & ~(1ULL << 29)));
      licenses = std::max(licenses,std::popcount(u32(b,i+24) & 0xffffffu));
      flags += (u32(b,i+28) & 2) != 0;
      newtypes += b[i+34] != 0;
    }
    set(10,level,50);
    set(19,skills,36);
    set(20,licenses,24);
    set(21,flags,40);
    if (jp) set(25,newtypes,40);
  }
  if (auto b = read(a.totals,2880+80*4); !b.empty()) {
    uint64_t kills = 0, runs = 0;
    for (int i = 0; i < 80*4; i += 4) {
      kills += u32(b,i);
      runs += u32(b,i+2880);
    }
    set(11,kills,10000);
    set(12,kills,100000);
    set(13,runs,100);
    set(14,runs,200);
  }
  if (auto b = read(a.gallery,3277+128*4); !b.empty()) {
    constexpr int offsets[] = {16,1552,3088,3277};
    constexpr int limits[] = {128,128,16,128};
    for (int k = 0; k < 4; ++k) {
      const int n = u16(b,k*2);
      if (!n || n > limits[k]) continue;
      int seen = 0;
      for (int i = 0; i < n; ++i) seen += b[offsets[k]+i*(k==3 ? 4 : 12)] != 0;
      set(15+k,seen,n);
    }
  }
  if (auto b = read(a.suits,66*144); !b.empty()) {
    int owned = 0, upgraded = 0;
    for (int i = 0; i < 66*144; i += 144) {
      const int bits = u16(b,i+38);
      owned += (bits & 1) != 0;
      upgraded += (bits & 128) != 0;
    }
    set(22,owned,66);
    set(23,upgraded,66);
  }
  const auto active = u32(counts,28), metadata = u32(counts,4);
  if (active >= 40 && active <= 80 && metadata && metadata <= 128) {
    auto records = read(a.records,active*1696);
    auto meta = read(a.metadata,metadata*48);
    if (records.empty() || meta.empty()) return goals;
    std::array<bool,80> available{};
    for (unsigned j = 0; j < active; ++j) {
      const auto index = unsigned(u16(records,j*1696));
      if (index >= metadata) return goals;
      available[j] = u16(meta,index*48+14) != 999;
    }
    // Friendship must be achieved with a single pilot, never across pilots.
    for (unsigned i = 0; i < 40; ++i) {
      int friends = 0, total = 0;
      for (unsigned j = 0; j < active; ++j) {
        if (i == j || !available[j]) continue;
        ++total;
        friends += int16_t(u16(records,i*1696+96+j*2)) >= 800;
      }
      const auto best = goals[24];
      if (total && (!best.target || friends*best.target > best.current*total))
        set(24,friends,total);
    }
  }
  return goals;
}
}  // namespace dwg2::recomp_menu
