// Original DWG2 voice/FMV language detection, XDVDFS ISO probe/extraction, and VFS redirect policy.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#ifdef _WIN32
#ifndef _WINDOWS_
extern "C" __declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableW(
    const wchar_t* lpName, wchar_t* lpBuffer, unsigned long nSize);
#endif
#else
#include <cstdlib>
#endif

namespace dwg2::voice {

inline constexpr int kEnglish = 0;
inline constexpr int kJapanese = 1;
inline constexpr int kFmvAuto = -1;

inline std::atomic<int> base_region{kEnglish};
inline std::atomic<int> requested_language{kEnglish};
inline std::atomic<int> active_language{kEnglish};
inline std::atomic<int> active_fmv_language{kEnglish};
inline std::atomic<bool> alt_voice_available{false};
inline std::atomic<bool> alt_fmv_extracted{false};
inline std::atomic<bool> jp_game_available{false};
inline std::atomic<bool> en_game_available{true};
inline std::mutex path_mutex;
inline std::filesystem::path jp_audio_root;
inline std::filesystem::path alt_voice_iso_path;
inline std::filesystem::path alt_fmv_iso_path;
inline std::filesystem::path alt_movies_root;

namespace detail {

inline constexpr uint32_t kAnsMagic = 0x1EDEu;
inline constexpr uint32_t kAnsCount = 776u;
inline constexpr uint32_t kAnsAlign = 2048u;
inline constexpr size_t kAnsHeaderSize = 16u + kAnsCount * 8u;
inline constexpr uint32_t kJpSlot56Tag = 0x0a03131du;
inline constexpr uint32_t kEnSlot56Tag = 0x0c110a23u;
inline constexpr uint32_t kJpBnsCount = 2490u;
inline constexpr uint64_t kSectorSize = 2048ULL;

inline uint32_t ReadBe32(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
         (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

inline uint32_t ReadLe32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
         (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

inline uint16_t ReadLe16(const uint8_t* p) {
  return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}

inline char ToLowerAscii(char ch) {
  return (ch >= 'A' && ch <= 'Z') ? char(ch + 32) : ch;
}

inline bool EqualsIgnoreCase(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (size_t i = 0; i < a.size(); ++i) {
    if (ToLowerAscii(a[i]) != ToLowerAscii(b[i])) {
      return false;
    }
  }
  return true;
}

inline bool EndsWithIgnoreCase(std::string_view s, std::string_view suffix) {
  return s.size() >= suffix.size() &&
         EqualsIgnoreCase(s.substr(s.size() - suffix.size()), suffix);
}

inline bool ValidateLinkdataAnsStream(std::istream& in, uint64_t base_offset, uint64_t file_size,
                                      uint32_t* out_slot56_tag) {
  if (file_size < kAnsHeaderSize) {
    return false;
  }
  in.clear();
  in.seekg(static_cast<std::streamoff>(base_offset), std::ios::beg);
  if (!in) {
    return false;
  }
  std::array<uint8_t, kAnsHeaderSize> buf{};
  if (!in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()))) {
    return false;
  }
  if (ReadBe32(&buf[0]) != kAnsMagic || ReadBe32(&buf[4]) != kAnsCount ||
      ReadBe32(&buf[8]) != kAnsAlign || ReadBe32(&buf[12]) != 0u) {
    return false;
  }
  for (uint32_t i = 0; i < kAnsCount; ++i) {
    const uint32_t sector = ReadBe32(&buf[16u + size_t(i) * 8u]);
    const uint32_t byte_size = ReadBe32(&buf[16u + size_t(i) * 8u + 4u]);
    const uint64_t offset = uint64_t(sector) * uint64_t(kAnsAlign);
    if (byte_size == 0u || offset < kAnsHeaderSize || offset > file_size ||
        uint64_t(byte_size) > file_size - offset) {
      return false;
    }
  }
  if (out_slot56_tag != nullptr) {
    const uint32_t s56_sec = ReadBe32(&buf[16u + 56u * 8u]);
    const uint32_t s56_size = ReadBe32(&buf[16u + 56u * 8u + 4u]);
    const uint64_t s56_off = uint64_t(s56_sec) * uint64_t(kAnsAlign);
    if (s56_size < 8u || s56_off > file_size - 8ULL) {
      return false;
    }
    in.clear();
    in.seekg(static_cast<std::streamoff>(base_offset + s56_off), std::ios::beg);
    std::array<uint8_t, 8> s56_hdr{};
    if (!in || !in.read(reinterpret_cast<char*>(s56_hdr.data()), 8)) {
      return false;
    }
    *out_slot56_tag = ReadBe32(&s56_hdr[4]);
  }
  return true;
}

struct XdvdfsEntry {
  uint32_t sector = 0;
  uint32_t size = 0;
  bool is_dir = false;
  std::string name;
};

struct XdvdfsVolume {
  uint64_t game_offset = 0;
  uint64_t iso_size = 0;
  uint32_t root_sector = 0;
  uint32_t root_size = 0;
};

inline bool OpenXdvdfs(std::istream& in, uint64_t iso_size, XdvdfsVolume& out) {
  static constexpr uint64_t kOffsets[] = {
      0ULL, 0xFB20ULL, 0x20600ULL, 0x2080000ULL, 0xFD90000ULL,
  };
  static constexpr char kMagic[21] = "MICROSOFT*XBOX*MEDIA";
  for (uint64_t off : kOffsets) {
    if (iso_size < off + 0x10000ULL + 28ULL) {
      continue;
    }
    in.clear();
    in.seekg(static_cast<std::streamoff>(off + 0x10000ULL), std::ios::beg);
    std::array<uint8_t, 28> hdr{};
    if (!in || !in.read(reinterpret_cast<char*>(hdr.data()), 28)) {
      continue;
    }
    if (std::memcmp(hdr.data(), kMagic, 20) != 0) {
      continue;
    }
    const uint32_t root_sec = ReadLe32(&hdr[20]);
    const uint32_t root_sz = ReadLe32(&hdr[24]);
    if (root_sz < 13u || root_sz > 32u * 1024u * 1024u) {
      continue;
    }
    const uint64_t root_off = uint64_t(root_sec) * kSectorSize;
    if (root_off > iso_size - off || uint64_t(root_sz) > (iso_size - off) - root_off) {
      continue;
    }
    out = {off, iso_size, root_sec, root_sz};
    return true;
  }
  return false;
}

inline bool ReadXdvdfsDir(std::istream& in, const XdvdfsVolume& vol, uint32_t dir_sector,
                          uint32_t dir_size, std::vector<XdvdfsEntry>& out) {
  out.clear();
  if (dir_size == 0u || dir_size > 32u * 1024u * 1024u) {
    return false;
  }
  const uint64_t rel_off = uint64_t(dir_sector) * kSectorSize;
  const uint64_t part_size = vol.iso_size - vol.game_offset;
  if (rel_off > part_size || uint64_t(dir_size) > part_size - rel_off) {
    return false;
  }
  in.clear();
  in.seekg(static_cast<std::streamoff>(vol.game_offset + rel_off), std::ios::beg);
  std::vector<uint8_t> tbl(dir_size);
  if (!in || !in.read(reinterpret_cast<char*>(tbl.data()), static_cast<std::streamsize>(dir_size))) {
    return false;
  }
  std::vector<uint8_t> visited(dir_size, 0u);
  std::vector<uint32_t> stack{0u};
  while (!stack.empty()) {
    const uint32_t pos = stack.back();
    stack.pop_back();
    if (pos + 14u > dir_size) {
      return false;
    }
    if (visited[pos]) {
      continue;
    }
    visited[pos] = 1u;
    const uint32_t left = uint32_t(ReadLe16(&tbl[pos])) * 4u;
    const uint32_t right = uint32_t(ReadLe16(&tbl[pos + 2u])) * 4u;
    const uint32_t sector = ReadLe32(&tbl[pos + 4u]);
    const uint32_t size = ReadLe32(&tbl[pos + 8u]);
    const uint8_t attr = tbl[pos + 12u];
    const uint8_t name_len = tbl[pos + 13u];
    if (pos + 14u + uint32_t(name_len) > dir_size) {
      return false;
    }
    if (left != 0u) {
      stack.push_back(left);
    }
    if (right != 0u) {
      stack.push_back(right);
    }
    if (name_len > 0u) {
      XdvdfsEntry entry;
      entry.sector = sector;
      entry.size = size;
      entry.is_dir = (attr & 0x10u) != 0u;
      entry.name.assign(reinterpret_cast<const char*>(&tbl[pos + 14u]), name_len);
      out.push_back(std::move(entry));
    }
  }
  return true;
}

inline bool FindXdvdfsPath(std::istream& in, const XdvdfsVolume& vol,
                           std::initializer_list<std::string_view> parts, XdvdfsEntry& out) {
  uint32_t cur_sec = vol.root_sector;
  uint32_t cur_size = vol.root_size;
  std::vector<XdvdfsEntry> entries;
  size_t idx = 0;
  for (std::string_view part : parts) {
    if (!ReadXdvdfsDir(in, vol, cur_sec, cur_size, entries)) {
      return false;
    }
    const auto it = std::find_if(entries.begin(), entries.end(), [&](const XdvdfsEntry& e) {
      return EqualsIgnoreCase(e.name, part);
    });
    if (it == entries.end()) {
      return false;
    }
    if (idx + 1 == parts.size()) {
      out = *it;
      return true;
    }
    if (!it->is_dir || it->size == 0u) {
      return false;
    }
    cur_sec = it->sector;
    cur_size = it->size;
    ++idx;
  }
  return false;
}

inline std::string NormalizeRelPath(std::string_view rel) {
  std::string norm;
  norm.reserve(rel.size());
  for (char ch : rel) {
    if (ch == '/') {
      ch = '\\';
    }
    if (ch == '\\' && norm.empty()) {
      continue;
    }
    norm.push_back(ToLowerAscii(ch));
  }
  if (norm.empty() || norm.find("..") != std::string::npos) {
    return {};
  }
  return norm;
}

inline bool ValidateAnyDwg2Iso(std::istream& in, uint64_t iso_size, XdvdfsVolume& vol,
                               uint32_t* out_tag) {
  if (!OpenXdvdfs(in, iso_size, vol)) {
    return false;
  }
  XdvdfsEntry ans_entry;
  if (!FindXdvdfsPath(in, vol, {"data", "LINKDATA.ANS"}, ans_entry) || ans_entry.is_dir) {
    return false;
  }
  const uint64_t part_size = vol.iso_size - vol.game_offset;
  const uint64_t ans_rel = uint64_t(ans_entry.sector) * kSectorSize;
  if (ans_rel > part_size || uint64_t(ans_entry.size) > part_size - ans_rel) {
    return false;
  }
  uint32_t tag = 0;
  if (!ValidateLinkdataAnsStream(in, vol.game_offset + ans_rel, ans_entry.size, &tag)) {
    return false;
  }
  if (tag != kJpSlot56Tag && tag != kEnSlot56Tag) {
    return false;
  }
  if (out_tag != nullptr) {
    *out_tag = tag;
  }
  return true;
}

inline bool IsIsoFilename(const std::filesystem::path& p) {
  return EqualsIgnoreCase(p.extension().string(), ".iso");
}

inline std::vector<std::filesystem::path> ListSortedEntries(const std::filesystem::path& dir,
                                                            bool dirs_only) {
  std::vector<std::filesystem::path> out;
  std::error_code ec;
  if (dir.empty() || !std::filesystem::is_directory(dir, ec) || ec) {
    return out;
  }
  std::filesystem::directory_iterator it(
      dir, std::filesystem::directory_options::skip_permission_denied, ec);
  if (ec) {
    return out;
  }
  for (const auto& entry : it) {
    std::error_code entry_ec;
    if (dirs_only) {
      if (entry.is_directory(entry_ec) && !entry_ec) {
        out.push_back(entry.path());
      }
    } else if (entry.is_regular_file(entry_ec) && !entry_ec && IsIsoFilename(entry.path())) {
      out.push_back(entry.path());
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

inline std::filesystem::path AltRegionDir(const std::filesystem::path& app_root, int target_region) {
  if (app_root.empty()) {
    return {};
  }
  return app_root / (target_region == kJapanese ? "jp-audio" : "en-audio");
}

inline std::filesystem::path DualSlotDir(const std::filesystem::path& app_root, int target_region) {
  if (app_root.empty()) {
    return {};
  }
  return app_root / (target_region == kJapanese ? "game-data-jp" : "game-data");
}

inline std::filesystem::path EnvGameDataRoot() {
#ifdef _WIN32
  wchar_t buf[32768]{};
  const unsigned long n = GetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", buf, 32768);
  if (n > 0 && n < 32768) {
    return std::filesystem::path(buf);
  }
#else
  if (const char* v = std::getenv("DWG2_GAME_DATA_ROOT"); v && v[0] != '\0') {
    return std::filesystem::path(v);
  }
#endif
  return {};
}

inline bool DetectDataDirRegion(const std::filesystem::path& data_dir, int& out_region) {
  std::error_code ec;
  const auto ans_path = data_dir / "LINKDATA.ANS";
  if (std::filesystem::is_regular_file(ans_path, ec) && !ec) {
    const uint64_t sz = std::filesystem::file_size(ans_path, ec);
    if (!ec) {
      std::ifstream in(ans_path, std::ios::binary);
      uint32_t tag = 0;
      if (in && ValidateLinkdataAnsStream(in, 0ULL, sz, &tag)) {
        if (tag == kJpSlot56Tag) {
          out_region = kJapanese;
          return true;
        }
        if (tag == kEnSlot56Tag) {
          out_region = kEnglish;
          return true;
        }
      }
    }
  }
  const auto bns_path = data_dir / "LINKDATA.BNS";
  if (std::filesystem::is_regular_file(bns_path, ec) && !ec) {
    std::ifstream in(bns_path, std::ios::binary);
    std::array<uint8_t, 16> hdr{};
    if (in && in.read(reinterpret_cast<char*>(hdr.data()), 16)) {
      if (ReadBe32(&hdr[0]) == kAnsMagic && ReadBe32(&hdr[8]) == kAnsAlign &&
          ReadBe32(&hdr[12]) == 0u) {
        const uint32_t count = ReadBe32(&hdr[4]);
        if (count == kJpBnsCount) {
          out_region = kJapanese;
          return true;
        }
        if (count > 1249u) {
          out_region = kEnglish;
          return true;
        }
      }
    }
  }
  return false;
}

inline bool DirHasWmvMovies(const std::filesystem::path& movie_dir) {
  std::error_code ec;
  if (!std::filesystem::is_directory(movie_dir, ec) || ec) {
    return false;
  }
  std::filesystem::directory_iterator it(
      movie_dir, std::filesystem::directory_options::skip_permission_denied, ec);
  if (ec) {
    return false;
  }
  for (const auto& entry : it) {
    std::error_code entry_ec;
    if (entry.is_regular_file(entry_ec) && !entry_ec &&
        EndsWithIgnoreCase(entry.path().filename().string(), ".wmv") &&
        entry.file_size(entry_ec) > 0 && !entry_ec) {
      return true;
    }
  }
  return false;
}

inline std::filesystem::path DetectMoviesRoot(const std::filesystem::path& app_root,
                                              int target_region) {
  if (app_root.empty() || (target_region != kEnglish && target_region != kJapanese)) {
    return {};
  }
  const auto alt_dir = AltRegionDir(app_root, target_region);
  if (!alt_dir.empty() && DirHasWmvMovies(alt_dir / "Res" / "Movie")) {
    return alt_dir;
  }
  const auto slot_dir = DualSlotDir(app_root, target_region);
  if (!slot_dir.empty() && DirHasWmvMovies(slot_dir / "Res" / "Movie")) {
    int slot_region = -1;
    if (!DetectDataDirRegion(slot_dir / "data", slot_region) || slot_region == target_region) {
      return slot_dir;
    }
  }
  return {};
}

}  // namespace detail

inline bool ValidateJpLinkdataAns(const std::filesystem::path& ans_path) {
  std::error_code ec;
  if (ans_path.empty() || !std::filesystem::is_regular_file(ans_path, ec) || ec) {
    return false;
  }
  const uint64_t file_size = std::filesystem::file_size(ans_path, ec);
  if (ec || file_size < 8192ULL) {
    return false;
  }
  std::ifstream in(ans_path, std::ios::binary);
  return in && detail::ValidateLinkdataAnsStream(in, 0ULL, file_size, nullptr);
}

inline bool ValidateRegionLinkdataAns(const std::filesystem::path& ans_path, int expected_region,
                                      bool allow_untagged = false) {
  std::error_code ec;
  if (ans_path.empty() || !std::filesystem::is_regular_file(ans_path, ec) || ec) {
    return false;
  }
  const uint64_t file_size = std::filesystem::file_size(ans_path, ec);
  if (ec || file_size < 8192ULL) {
    return false;
  }
  std::ifstream in(ans_path, std::ios::binary);
  uint32_t tag = 0;
  if (!in || !detail::ValidateLinkdataAnsStream(in, 0ULL, file_size, &tag)) {
    return false;
  }
  const uint32_t expected_tag =
      (expected_region == kJapanese) ? detail::kJpSlot56Tag : detail::kEnSlot56Tag;
  return tag == expected_tag || (allow_untagged && tag == 0u);
}

inline int DetectBaseRegion(const std::filesystem::path& app_root) {
  int region = kEnglish;
  if (const auto env_root = detail::EnvGameDataRoot(); !env_root.empty()) {
    if (detail::DetectDataDirRegion(env_root / "data", region)) {
      return region;
    }
  }
  if (!app_root.empty()) {
    for (const auto& slot : {app_root / "game-data", app_root / "game-data-jp"}) {
      if (detail::DetectDataDirRegion(slot / "data", region)) {
        return region;
      }
    }
  }
  return kEnglish;
}

inline bool ValidateRegionIso(const std::filesystem::path& iso_path, int target_region) {
  if (target_region != kEnglish && target_region != kJapanese) {
    return false;
  }
  std::error_code ec;
  if (iso_path.empty() || !std::filesystem::is_regular_file(iso_path, ec) || ec) {
    return false;
  }
  const uint64_t iso_size = std::filesystem::file_size(iso_path, ec);
  if (ec || iso_size < 0x10000ULL + 28ULL) {
    return false;
  }
  std::ifstream in(iso_path, std::ios::binary);
  if (!in) {
    return false;
  }
  detail::XdvdfsVolume vol;
  uint32_t tag = 0;
  if (!detail::ValidateAnyDwg2Iso(in, iso_size, vol, &tag)) {
    return false;
  }
  const uint32_t expected =
      (target_region == kJapanese) ? detail::kJpSlot56Tag : detail::kEnSlot56Tag;
  return tag == expected;
}

inline std::filesystem::path FindRegionIso(const std::filesystem::path& app_root, int target_region,
                                           const std::filesystem::path& configured_iso_path = {}) {
  if (!configured_iso_path.empty()) {
    if (ValidateRegionIso(configured_iso_path, target_region)) {
      return configured_iso_path;
    }
    if (configured_iso_path.is_relative() && !app_root.empty()) {
      const auto joined = app_root / configured_iso_path;
      if (ValidateRegionIso(joined, target_region)) {
        return joined;
      }
    }
  }
  if (app_root.empty()) {
    return {};
  }
  for (const auto& dir :
       {app_root / "game", detail::AltRegionDir(app_root, target_region), app_root}) {
    for (const auto& iso : detail::ListSortedEntries(dir, false)) {
      if (ValidateRegionIso(iso, target_region)) {
        return iso;
      }
    }
  }
  return {};
}

inline std::filesystem::path DetectAltVoiceRoot(const std::filesystem::path& app_root,
                                                 int target_region) {
  if (app_root.empty() || (target_region != kEnglish && target_region != kJapanese)) {
    return {};
  }
  const auto alt_dir = detail::AltRegionDir(app_root, target_region);
  if (!alt_dir.empty() &&
      ValidateRegionLinkdataAns(alt_dir / "data" / "LINKDATA.ANS", target_region, true)) {
    return alt_dir;
  }
  const auto slot_dir = detail::DualSlotDir(app_root, target_region);
  if (!slot_dir.empty() &&
      ValidateRegionLinkdataAns(slot_dir / "data" / "LINKDATA.ANS", target_region, false)) {
    return slot_dir;
  }
  return {};
}

inline std::filesystem::path DetectJpAudioRoot(const std::filesystem::path& app_root) {
  return DetectAltVoiceRoot(app_root, kJapanese);
}

inline bool HasExtractedMovies(const std::filesystem::path& app_root, int target_region) {
  return !detail::DetectMoviesRoot(app_root, target_region).empty();
}

inline bool JpGameAvailable(const std::filesystem::path& app_root,
                            const std::filesystem::path& configured_jp_iso = {}) {
  std::error_code ec;
  if (!app_root.empty() &&
      std::filesystem::is_regular_file(app_root / "game-data-jp" / "default.xex", ec) && !ec) {
    return true;
  }
  return !FindRegionIso(app_root, kJapanese, configured_jp_iso).empty();
}

inline bool EnGameAvailable(const std::filesystem::path& app_root,
                            const std::filesystem::path& configured_usa_iso = {}) {
  std::error_code ec;
  if (!app_root.empty() &&
      std::filesystem::is_regular_file(app_root / "game-data" / "default.xex", ec) && !ec) {
    return true;
  }
  return !FindRegionIso(app_root, kEnglish, configured_usa_iso).empty();
}

using ExtractProgressFn = std::function<void(uint64_t bytes_done, uint64_t bytes_total,
                                             int files_done, int files_total)>;

inline int ExtractMoviesFromIso(const std::filesystem::path& iso_path,
                                const std::filesystem::path& dest_movie_dir,
                                const ExtractProgressFn& on_progress = nullptr,
                                const std::atomic<bool>* cancel = nullptr) {
  std::error_code ec;
  if (iso_path.empty() || dest_movie_dir.empty() ||
      !std::filesystem::is_regular_file(iso_path, ec) || ec) {
    return 0;
  }
  const uint64_t iso_size = std::filesystem::file_size(iso_path, ec);
  if (ec || iso_size < 0x10000ULL + 28ULL) {
    return 0;
  }
  std::ifstream in(iso_path, std::ios::binary);
  if (!in) {
    return 0;
  }
  detail::XdvdfsVolume vol;
  if (!detail::ValidateAnyDwg2Iso(in, iso_size, vol, nullptr)) {
    return 0;
  }
  detail::XdvdfsEntry movie_dir;
  if (!detail::FindXdvdfsPath(in, vol, {"Res", "Movie"}, movie_dir) || !movie_dir.is_dir ||
      movie_dir.size == 0u) {
    return 0;
  }
  std::vector<detail::XdvdfsEntry> entries;
  if (!detail::ReadXdvdfsDir(in, vol, movie_dir.sector, movie_dir.size, entries)) {
    return 0;
  }

  const uint64_t part_size = vol.iso_size - vol.game_offset;
  std::vector<detail::XdvdfsEntry> wmv_entries;
  uint64_t bytes_total = 0;
  for (const auto& entry : entries) {
    if (entry.is_dir || entry.size == 0u || !detail::EndsWithIgnoreCase(entry.name, ".wmv")) {
      continue;
    }
    if (entry.name.find('/') != std::string::npos || entry.name.find('\\') != std::string::npos ||
        entry.name.find("..") != std::string::npos) {
      continue;
    }
    const uint64_t rel_off = uint64_t(entry.sector) * detail::kSectorSize;
    if (rel_off > part_size || uint64_t(entry.size) > part_size - rel_off) {
      return 0;
    }
    bytes_total += uint64_t(entry.size);
    wmv_entries.push_back(entry);
  }
  const int files_total = static_cast<int>(wmv_entries.size());

  std::filesystem::create_directories(dest_movie_dir, ec);
  if (ec) {
    return 0;
  }
  if (cancel && cancel->load(std::memory_order_acquire)) {
    return 0;
  }
  if (on_progress) {
    on_progress(0ULL, bytes_total, 0, files_total);
  }

  std::vector<char> copy_buf(1024u * 1024u);
  uint64_t bytes_done = 0;
  int count = 0;

  for (const auto& entry : wmv_entries) {
    if (cancel && cancel->load(std::memory_order_acquire)) {
      return 0;
    }
    const uint64_t rel_off = uint64_t(entry.sector) * detail::kSectorSize;
    const auto dest_file = dest_movie_dir / entry.name;
    if (std::filesystem::is_regular_file(dest_file, ec) && !ec &&
        std::filesystem::file_size(dest_file, ec) == uint64_t(entry.size) && !ec) {
      bytes_done += uint64_t(entry.size);
      ++count;
      if (on_progress) {
        on_progress(bytes_done, bytes_total, count, files_total);
      }
      continue;
    }

    const auto tmp_file = dest_movie_dir / (entry.name + ".tmp");
    {
      std::ofstream out(tmp_file, std::ios::binary | std::ios::trunc);
      if (!out) {
        return 0;
      }
      in.clear();
      in.seekg(static_cast<std::streamoff>(vol.game_offset + rel_off), std::ios::beg);
      if (!in) {
        out.close();
        std::filesystem::remove(tmp_file, ec);
        return 0;
      }
      uint64_t remaining = entry.size;
      while (remaining > 0ULL) {
        if (cancel && cancel->load(std::memory_order_acquire)) {
          out.close();
          std::filesystem::remove(tmp_file, ec);
          return 0;
        }
        const size_t chunk = static_cast<size_t>(
            std::min<uint64_t>(remaining, static_cast<uint64_t>(copy_buf.size())));
        if (!in.read(copy_buf.data(), static_cast<std::streamsize>(chunk)) ||
            !out.write(copy_buf.data(), static_cast<std::streamsize>(chunk))) {
          out.close();
          std::filesystem::remove(tmp_file, ec);
          return 0;
        }
        remaining -= chunk;
        bytes_done += chunk;
        if (on_progress && remaining > 0ULL) {
          on_progress(bytes_done, bytes_total, count, files_total);
        }
      }
      if (cancel && cancel->load(std::memory_order_acquire)) {
        out.close();
        std::filesystem::remove(tmp_file, ec);
        return 0;
      }
      out.flush();
      if (!out) {
        out.close();
        std::filesystem::remove(tmp_file, ec);
        return 0;
      }
    }
    std::filesystem::rename(tmp_file, dest_file, ec);
    if (ec) {
      std::error_code rm_ec;
      std::filesystem::remove(dest_file, rm_ec);
      ec.clear();
      std::filesystem::rename(tmp_file, dest_file, ec);
      if (ec) {
        std::filesystem::remove(tmp_file, rm_ec);
        return 0;
      }
    }
    ++count;
    if (on_progress) {
      on_progress(bytes_done, bytes_total, count, files_total);
    }
  }
  if (on_progress && files_total == 0) {
    on_progress(0ULL, 0ULL, 0, 0);
  }
  return count;
}

inline bool IsVoiceArchiveRelPath(std::string_view rel) {
  return detail::NormalizeRelPath(rel) == "data\\linkdata.ans";
}

inline bool IsMovieRelPath(std::string_view rel) {
  const std::string norm = detail::NormalizeRelPath(rel);
  constexpr std::string_view kMoviePrefix = "res\\movie\\";
  constexpr std::string_view kMovieExt = ".wmv";
  return norm.size() > kMoviePrefix.size() + kMovieExt.size() &&
         norm.starts_with(kMoviePrefix) && norm.ends_with(kMovieExt);
}

inline bool IsJpAudioRedirectRelPath(std::string_view rel) {
  return IsVoiceArchiveRelPath(rel) || IsMovieRelPath(rel);
}

inline void Configure(int configured_voice, const std::filesystem::path& app_root,
                      int configured_fmv = kFmvAuto,
                      const std::filesystem::path& configured_jp_iso = {},
                      const std::filesystem::path& configured_usa_iso = {}) {
  const int base = DetectBaseRegion(app_root);
  const int alt = (base == kEnglish) ? kJapanese : kEnglish;
  const auto& alt_iso_cfg = (alt == kJapanese) ? configured_jp_iso : configured_usa_iso;
  std::filesystem::path found_iso = FindRegionIso(app_root, alt, alt_iso_cfg);

  std::filesystem::path extracted_voice_root;
  if (found_iso.empty()) {
    extracted_voice_root = DetectAltVoiceRoot(app_root, alt);
  }

  const bool voice_avail = !found_iso.empty() || !extracted_voice_root.empty();
  const int req_voice =
      (configured_voice == kEnglish || configured_voice == kJapanese) ? configured_voice : base;
  const int eff_voice = (req_voice != base && voice_avail) ? req_voice : base;

  const auto existing_movies_root = detail::DetectMoviesRoot(app_root, alt);
  const bool fmv_extracted = !existing_movies_root.empty();
  const int req_fmv =
      (configured_fmv == kEnglish || configured_fmv == kJapanese) ? configured_fmv : base;
  const int eff_fmv = (req_fmv != base && fmv_extracted) ? req_fmv : base;
  const auto movies_root =
      fmv_extracted ? existing_movies_root : detail::AltRegionDir(app_root, alt);

  std::error_code ec;
  const bool has_jp_slot =
      !app_root.empty() &&
      std::filesystem::is_regular_file(app_root / "game-data-jp" / "default.xex", ec) && !ec;
  const bool has_en_slot =
      !app_root.empty() &&
      std::filesystem::is_regular_file(app_root / "game-data" / "default.xex", ec) && !ec;
  const bool jp_game = (base == kJapanese) || has_jp_slot ||
                       (alt == kJapanese && !found_iso.empty());
  const bool en_game = (base == kEnglish) || has_en_slot ||
                       (alt == kEnglish && !found_iso.empty());

  {
    std::lock_guard<std::mutex> lock(path_mutex);
    jp_audio_root = std::move(extracted_voice_root);
    alt_voice_iso_path = found_iso;
    alt_fmv_iso_path = std::move(found_iso);
    alt_movies_root = movies_root;
  }

  base_region.store(base, std::memory_order_release);
  requested_language.store(req_voice, std::memory_order_release);
  alt_voice_available.store(voice_avail, std::memory_order_release);
  active_language.store(eff_voice, std::memory_order_release);
  alt_fmv_extracted.store(fmv_extracted, std::memory_order_release);
  active_fmv_language.store(eff_fmv, std::memory_order_release);
  jp_game_available.store(jp_game, std::memory_order_release);
  en_game_available.store(en_game, std::memory_order_release);
}

inline int BaseRegion() {
  return base_region.load(std::memory_order_acquire);
}

inline int ActiveLanguage() {
  return active_language.load(std::memory_order_acquire);
}

inline int RequestedLanguage() {
  return requested_language.load(std::memory_order_acquire);
}

inline bool AltVoiceAvailable() {
  return alt_voice_available.load(std::memory_order_acquire);
}

inline bool JpAvailable() {
  return AltVoiceAvailable();
}

inline bool JpGameAvailable() {
  return jp_game_available.load(std::memory_order_acquire);
}

inline bool EnGameAvailable() {
  return en_game_available.load(std::memory_order_acquire);
}

inline std::filesystem::path AltVoiceRoot() {
  std::lock_guard<std::mutex> lock(path_mutex);
  return jp_audio_root;
}

inline std::filesystem::path JpAudioRoot() {
  return AltVoiceRoot();
}

inline std::filesystem::path AltVoiceIsoPath() {
  std::lock_guard<std::mutex> lock(path_mutex);
  return alt_voice_iso_path;
}

inline std::filesystem::path AltFmvIsoPath() {
  std::lock_guard<std::mutex> lock(path_mutex);
  return alt_fmv_iso_path;
}

inline std::filesystem::path AltMoviesRoot() {
  std::lock_guard<std::mutex> lock(path_mutex);
  return alt_movies_root;
}

inline bool AltFmvExtracted() {
  return alt_fmv_extracted.load(std::memory_order_acquire);
}

inline int ActiveFmvLanguage() {
  const int base = base_region.load(std::memory_order_acquire);
  if (!alt_fmv_extracted.load(std::memory_order_acquire)) {
    return base;
  }
  return active_fmv_language.load(std::memory_order_acquire);
}

inline void SetActiveFmvLanguage(int fmv_lang) {
  const int base = base_region.load(std::memory_order_acquire);
  if (fmv_lang == base) {
    active_fmv_language.store(base, std::memory_order_release);
  } else if ((fmv_lang == kEnglish || fmv_lang == kJapanese) &&
             alt_fmv_extracted.load(std::memory_order_acquire)) {
    active_fmv_language.store(fmv_lang, std::memory_order_release);
  } else {
    active_fmv_language.store(base, std::memory_order_release);
  }
}

inline bool ShouldRedirectVoice() {
  return active_language.load(std::memory_order_acquire) !=
             base_region.load(std::memory_order_acquire) &&
         alt_voice_available.load(std::memory_order_acquire);
}

inline bool ShouldRedirectToJp() {
  return ShouldRedirectVoice();
}

inline bool ShouldRedirectFmv() {
  return ActiveFmvLanguage() != base_region.load(std::memory_order_acquire) &&
         alt_fmv_extracted.load(std::memory_order_acquire);
}

}  // namespace dwg2::voice
