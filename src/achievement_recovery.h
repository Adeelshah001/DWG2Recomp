#pragma once
#include "startup_load.h"

namespace dwg2::recovery {
// Only the load arm of state 7 applies the career and sets result bit 1.
inline bool Loading(uint32_t mode, uint32_t state, uint32_t alternate, uint32_t result) {
  return (mode == 1 || mode == 2) && state == 7 && !alternate && !(result & 2);
}
inline bool Applied(uint32_t state, uint32_t result) {
  return state == 8 && (result & 2);
}

// The original checker expects populated tables and dereferences indexed rows.
// Reject incomplete state before calling it, and ignore empty gallery categories.
template<class Read32, class Read16>
uint32_t EligibleMask(Read32 word, Read16 half) {
  const auto& a = addrs::kCareerTables;
  const auto pilots = word(a.counts), metadata = word(a.counts+4), suits = word(a.counts+8);
  const auto missions = word(a.counts+24), active = word(a.counts+28);
  if (pilots < 40 || pilots > 80 || suits < 66 || suits > 128 ||
      missions < 383 || missions > 560 || active < 40 || active > 80) return 0;
  for (unsigned i = 0; i < 40; ++i)
    if (word(a.story_indices+4*i) >= missions) return 0;
  uint32_t mask = (1u << addrs::kLocalAwardCount) - 1;
  // The 128 metadata rows are loaded separately from the career. Only the
  // friendship check needs their contents. Its signed indices must stay in bounds.
  for (unsigned i = 0; i < active; ++i) {
    const auto index = half(a.records+1696*i);
    if (index >= 128) return 0;
    if (index >= metadata || metadata > 128) mask &= ~(1u << 23);
  }
  constexpr unsigned limits[] = {128,128,16,128};
  for (unsigned i = 0; i < 4; ++i) {
    const auto count = half(a.gallery+2*i);
    if (count > limits[i]) return 0;
    if (!count) mask &= ~(1u << (14+i));
  }
  return mask;
}
}  // namespace dwg2::recovery
