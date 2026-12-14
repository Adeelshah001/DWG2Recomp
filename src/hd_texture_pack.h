// HD 2D texture pack index, thread-safe reader, and WinHTTP downloader.
// Contains no game pixels or external dependencies.
#pragma once

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace dwg2::hd_pack {

inline constexpr char kMagic[8] = {'D', 'W', 'G', '2', 'H', 'D', 'P', 'K'};
inline constexpr uint32_t kVersion = 1;

inline constexpr uint8_t kXenosFormatRGBA8 = 6;
inline constexpr uint8_t kXenosFormatDXT1 = 18;
inline constexpr uint8_t kXenosFormatDXT4_5 = 20;

inline constexpr uint8_t kDxgiFormatRGBA8 = 28;
inline constexpr uint8_t kDxgiFormatBC1 = 71;
inline constexpr uint8_t kDxgiFormatBC7 = 98;

inline constexpr uint8_t kCompressionRaw = 0;
inline constexpr uint8_t kCompressionZstd = 1;

inline constexpr uint8_t kFlagPromptAtlas = 1u << 0;
inline constexpr uint8_t kFlagSharpUiOrFont = 1u << 1;
inline constexpr uint8_t kFlagControllerDiagram = 1u << 2;

inline constexpr wchar_t kDefaultPackFilename[] = L"DWG2-HD-2D-USA-EU.hdpack";
inline constexpr wchar_t kDefaultDownloadUrl[] =
    L"https://github.com/Adeelshah001/DWG2Recomp-HD-Textures/releases/latest/download/"
    L"DWG2-HD-2D-USA-EU.hdpack";

#pragma pack(push, 1)
struct PackHeader {
  char magic[8];
  uint32_t version;
  uint32_t entry_count;
  uint64_t index_offset;
  uint64_t data_offset;
  uint32_t flags;
  uint32_t reserved[7];
};
static_assert(sizeof(PackHeader) == 64);

struct PackEntry {
  uint64_t fnv1a_a;
  uint64_t fnv1a_b;
  uint16_t native_width;
  uint16_t native_height;
  uint16_t hd_width;
  uint16_t hd_height;
  uint8_t xenos_format;
  uint8_t dxgi_format;
  uint8_t compression;
  uint8_t flags;
  uint32_t row_pitch;
  uint64_t data_offset;
  uint32_t compressed_size;
  uint32_t uncompressed_size;
  uint32_t reserved[4];
};
#pragma pack(pop)
static_assert(sizeof(PackEntry) == 64);

namespace detail {

inline uint64_t ExpectedSurfaceSize(const PackEntry& e) {
  if (e.hd_width == 0 || e.hd_height == 0) return 0;
  if (e.dxgi_format == kDxgiFormatRGBA8) {
    if (e.row_pitch < uint32_t(e.hd_width) * 4u) return 0;
    return uint64_t(e.row_pitch) * e.hd_height;
  }
  if (e.dxgi_format == kDxgiFormatBC1) {
    const uint32_t blocks_x = (uint32_t(e.hd_width) + 3u) / 4u;
    const uint32_t blocks_y = (uint32_t(e.hd_height) + 3u) / 4u;
    if (e.row_pitch < blocks_x * 8u) return 0;
    return uint64_t(e.row_pitch) * blocks_y;
  }
  if (e.dxgi_format == kDxgiFormatBC7) {
    const uint32_t blocks_x = (uint32_t(e.hd_width) + 3u) / 4u;
    const uint32_t blocks_y = (uint32_t(e.hd_height) + 3u) / 4u;
    if (e.row_pitch < blocks_x * 16u) return 0;
    return uint64_t(e.row_pitch) * blocks_y;
  }
  return 0;
}

inline bool ReadHeaderAndEntries(const std::filesystem::path& path, PackHeader& hdr,
                                 std::vector<PackEntry>& entries) {
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec)) return false;
  const uint64_t file_size = std::filesystem::file_size(path, ec);
  if (ec || file_size < sizeof(PackHeader)) return false;

  std::ifstream in(path, std::ios::binary);
  if (!in || !in.read(reinterpret_cast<char*>(&hdr), sizeof(PackHeader))) return false;
  if (std::memcmp(hdr.magic, kMagic, sizeof(kMagic)) != 0 || hdr.version != kVersion ||
      hdr.entry_count == 0) {
    return false;
  }
  if (hdr.index_offset < sizeof(PackHeader) || hdr.index_offset > file_size) return false;
  if (hdr.entry_count > (file_size - hdr.index_offset) / sizeof(PackEntry)) return false;
  const uint64_t index_end = hdr.index_offset + uint64_t(hdr.entry_count) * sizeof(PackEntry);
  if (hdr.data_offset < index_end || hdr.data_offset > file_size) return false;

  entries.resize(hdr.entry_count);
  in.seekg(static_cast<std::streamoff>(hdr.index_offset), std::ios::beg);
  if (!in.read(reinterpret_cast<char*>(entries.data()),
               static_cast<std::streamsize>(uint64_t(hdr.entry_count) * sizeof(PackEntry)))) {
    entries.clear();
    return false;
  }

  for (const PackEntry& e : entries) {
    if (e.native_width == 0 || e.native_height == 0 || e.hd_width == 0 || e.hd_height == 0) {
      return false;
    }
    if (e.xenos_format != kXenosFormatRGBA8 && e.xenos_format != kXenosFormatDXT1 &&
        e.xenos_format != kXenosFormatDXT4_5) {
      return false;
    }
    if (e.compression != kCompressionRaw && e.compression != kCompressionZstd) return false;
    const uint64_t expected_sz = ExpectedSurfaceSize(e);
    if (expected_sz == 0 || expected_sz > (std::numeric_limits<uint32_t>::max)() ||
        e.uncompressed_size != expected_sz || e.compressed_size == 0) {
      return false;
    }
    if (e.compression == kCompressionRaw && e.compressed_size != e.uncompressed_size) {
      return false;
    }
    if (e.data_offset < hdr.data_offset || e.data_offset > file_size ||
        e.compressed_size > file_size - e.data_offset) {
      return false;
    }
  }
  return true;
}

inline bool HasHdpackExtension(const std::filesystem::path& path) {
  const std::wstring ext = path.extension().wstring();
  if (ext.size() != 7) return false;
  constexpr wchar_t kExt[] = L".hdpack";
  for (size_t i = 0; i < 7; ++i) {
    wchar_t c = ext[i];
    if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    if (c != kExt[i]) return false;
  }
  return true;
}

inline uint64_t MakeCandidateKey(uint16_t w, uint16_t h, uint8_t xenos_fmt) {
  return (uint64_t(w) << 24) | (uint64_t(h) << 8) | uint64_t(xenos_fmt);
}

struct EntryLookupKey {
  uint64_t a;
  uint64_t b;
  uint16_t w;
  uint16_t h;
  uint8_t fmt;

  bool operator==(const EntryLookupKey& o) const {
    return a == o.a && b == o.b && w == o.w && h == o.h && fmt == o.fmt;
  }
};

struct EntryLookupHash {
  size_t operator()(const EntryLookupKey& k) const {
    uint64_t h = k.a ^ (k.b * 0x9E3779B97F4A7C15ULL);
    h ^= MakeCandidateKey(k.w, k.h, k.fmt) * 0xBF58476D1CE4E5B9ULL;
    return static_cast<size_t>(h ^ (h >> 32));
  }
};

#ifdef _WIN32
inline bool ReadAt(HANDLE file, uint64_t offset, void* dst, uint32_t size) {
  auto* out = static_cast<uint8_t*>(dst);
  uint32_t done = 0;
  while (done < size) {
    const uint64_t cur = offset + done;
    OVERLAPPED ov{};
    ov.Offset = static_cast<DWORD>(cur & 0xFFFFFFFFULL);
    ov.OffsetHigh = static_cast<DWORD>(cur >> 32);
    DWORD got = 0;
    if (!ReadFile(file, out + done, size - done, &got, &ov) || got == 0) return false;
    done += got;
  }
  return true;
}
#endif

}  // namespace detail

inline bool ValidatePackFile(const std::filesystem::path& path) {
  PackHeader hdr{};
  std::vector<PackEntry> entries;
  return detail::ReadHeaderAndEntries(path, hdr, entries);
}

inline std::filesystem::path FindPackInDirectory(const std::filesystem::path& dir) {
  if (dir.empty()) return {};
  std::error_code ec;
  if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) return {};

  const std::filesystem::path preferred = dir / kDefaultPackFilename;
  if (ValidatePackFile(preferred)) return preferred;

  std::filesystem::path fallback;
  for (const auto& it : std::filesystem::directory_iterator(dir, ec)) {
    if (ec) break;
    if (!it.is_regular_file(ec)) continue;
    const std::filesystem::path& p = it.path();
    if (!detail::HasHdpackExtension(p)) continue;
    if (!ValidatePackFile(p)) continue;
    if (fallback.empty() || p.filename().wstring() < fallback.filename().wstring()) {
      fallback = p;
    }
  }
  return fallback;
}

inline bool HasInstalledPack(const std::filesystem::path& install_root) {
  if (install_root.empty()) return false;
  return !FindPackInDirectory(install_root / L"hd-textures").empty();
}

class PackIndex {
 public:
  using ZstdDecompressFn = size_t (*)(void* dst, size_t dst_capacity, const void* src,
                                      size_t compressed_size);

  PackIndex() = default;
  PackIndex(const PackIndex&) = delete;
  PackIndex& operator=(const PackIndex&) = delete;
  ~PackIndex() { Clear(); }

  bool LoadFromDirectory(const std::filesystem::path& dir) {
    Clear();
    const std::filesystem::path pack_path = FindPackInDirectory(dir);
    if (pack_path.empty()) return false;

    PackHeader hdr{};
    std::vector<PackEntry> parsed;
    if (!detail::ReadHeaderAndEntries(pack_path, hdr, parsed)) return false;

#ifdef _WIN32
    HANDLE handle = CreateFileW(pack_path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS,
                                nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    file_handle_ = handle;
#else
    file_path_ = pack_path;
#endif

    entries_ = std::move(parsed);
    candidates_.reserve(entries_.size());
    lookup_.reserve(entries_.size());
    for (uint32_t i = 0; i < uint32_t(entries_.size()); ++i) {
      const PackEntry& e = entries_[i];
      candidates_.insert(detail::MakeCandidateKey(e.native_width, e.native_height, e.xenos_format));
      lookup_.try_emplace(
          detail::EntryLookupKey{e.fnv1a_a, e.fnv1a_b, e.native_width, e.native_height,
                                 e.xenos_format},
          i);
    }
    return true;
  }

  void Clear() {
#ifdef _WIN32
    if (file_handle_ != INVALID_HANDLE_VALUE) {
      CloseHandle(file_handle_);
      file_handle_ = INVALID_HANDLE_VALUE;
    }
#else
    file_path_.clear();
#endif
    entries_.clear();
    candidates_.clear();
    lookup_.clear();
  }

  bool Empty() const { return entries_.empty(); }
  size_t EntryCount() const { return entries_.size(); }

  bool HasCandidate(uint16_t width, uint16_t height, uint8_t xenos_format) const {
    return candidates_.find(detail::MakeCandidateKey(width, height, xenos_format)) !=
           candidates_.end();
  }

  uint32_t Find(uint16_t width, uint16_t height, uint8_t xenos_format, uint64_t fnv1a_a,
                uint64_t fnv1a_b) const {
    auto it = lookup_.find(detail::EntryLookupKey{fnv1a_a, fnv1a_b, width, height, xenos_format});
    return it != lookup_.end() ? it->second : UINT32_MAX;
  }

  const PackEntry& Entry(uint32_t idx) const { return entries_[idx]; }

  bool ReadDecompressed(uint32_t idx, std::vector<uint8_t>& out,
                        ZstdDecompressFn zstd_decompress) const {
    if (idx >= entries_.size()) return false;
    const PackEntry& e = entries_[idx];

#ifdef _WIN32
    if (file_handle_ == INVALID_HANDLE_VALUE) return false;
    if (e.compression == kCompressionRaw) {
      if (e.compressed_size != e.uncompressed_size) return false;
      out.resize(e.uncompressed_size);
      if (!detail::ReadAt(file_handle_, e.data_offset, out.data(), e.uncompressed_size)) {
        out.clear();
        return false;
      }
      return true;
    }
    if (e.compression == kCompressionZstd) {
      if (!zstd_decompress) return false;
      std::vector<uint8_t> compressed(e.compressed_size);
      if (!detail::ReadAt(file_handle_, e.data_offset, compressed.data(), e.compressed_size)) {
        return false;
      }
      out.resize(e.uncompressed_size);
      const size_t decoded =
          zstd_decompress(out.data(), out.size(), compressed.data(), compressed.size());
      if (decoded != e.uncompressed_size) {
        out.clear();
        return false;
      }
      return true;
    }
    return false;
#else
    std::ifstream in(file_path_, std::ios::binary);
    if (!in) return false;
    in.seekg(static_cast<std::streamoff>(e.data_offset), std::ios::beg);
    if (e.compression == kCompressionRaw) {
      if (e.compressed_size != e.uncompressed_size) return false;
      out.resize(e.uncompressed_size);
      if (!in.read(reinterpret_cast<char*>(out.data()), e.uncompressed_size)) {
        out.clear();
        return false;
      }
      return true;
    }
    if (e.compression == kCompressionZstd) {
      if (!zstd_decompress) return false;
      std::vector<uint8_t> compressed(e.compressed_size);
      if (!in.read(reinterpret_cast<char*>(compressed.data()), e.compressed_size)) return false;
      out.resize(e.uncompressed_size);
      const size_t decoded =
          zstd_decompress(out.data(), out.size(), compressed.data(), compressed.size());
      if (decoded != e.uncompressed_size) {
        out.clear();
        return false;
      }
      return true;
    }
    return false;
#endif
  }

 private:
#ifdef _WIN32
  HANDLE file_handle_ = INVALID_HANDLE_VALUE;
#else
  std::filesystem::path file_path_;
#endif
  std::vector<PackEntry> entries_;
  std::unordered_set<uint64_t> candidates_;
  std::unordered_map<detail::EntryLookupKey, uint32_t, detail::EntryLookupHash> lookup_;
};

#ifdef _WIN32
using DownloadProgressFn = std::function<void(uint64_t, uint64_t)>;

inline bool DownloadPack(const std::filesystem::path& install_root,
                         const DownloadProgressFn& progress_cb, std::atomic<bool>* cancel) {
  if (install_root.empty() || (cancel && cancel->load(std::memory_order_acquire))) return false;

  std::wstring url = kDefaultDownloadUrl;
  {
    const DWORD env_len = GetEnvironmentVariableW(L"DWG2_HD_PACK_URL", nullptr, 0);
    if (env_len > 1) {
      std::wstring env_url(env_len, L'\0');
      const DWORD got = GetEnvironmentVariableW(L"DWG2_HD_PACK_URL", env_url.data(), env_len);
      if (got > 0 && got < env_len) {
        env_url.resize(got);
        url = std::move(env_url);
      }
    }
  }

  std::error_code ec;
  const std::filesystem::path dest_dir = install_root / L"hd-textures";
  std::filesystem::create_directories(dest_dir, ec);
  if (ec) return false;

  const std::filesystem::path final_path = dest_dir / kDefaultPackFilename;
  const std::filesystem::path tmp_path = dest_dir / (std::wstring(kDefaultPackFilename) + L".tmp");
  std::filesystem::remove(tmp_path, ec);

  HMODULE winhttp = LoadLibraryW(L"winhttp.dll");
  if (!winhttp) return false;
  struct ModuleGuard {
    HMODULE mod;
    ~ModuleGuard() {
      if (mod) FreeLibrary(mod);
    }
  } mod_guard{winhttp};

  using FnOpen = HINTERNET(WINAPI*)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
  using FnCrackUrl = BOOL(WINAPI*)(LPCWSTR, DWORD, DWORD, LPURL_COMPONENTS);
  using FnConnect = HINTERNET(WINAPI*)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
  using FnOpenRequest = HINTERNET(WINAPI*)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR*,
                                           DWORD);
  using FnSetOption = BOOL(WINAPI*)(HINTERNET, DWORD, LPVOID, DWORD);
  using FnSendRequest = BOOL(WINAPI*)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
  using FnReceiveResponse = BOOL(WINAPI*)(HINTERNET, LPVOID);
  using FnQueryHeaders = BOOL(WINAPI*)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
  using FnReadData = BOOL(WINAPI*)(HINTERNET, LPVOID, DWORD, LPDWORD);
  using FnCloseHandle = BOOL(WINAPI*)(HINTERNET);

  auto pOpen = reinterpret_cast<FnOpen>(GetProcAddress(winhttp, "WinHttpOpen"));
  auto pCrackUrl = reinterpret_cast<FnCrackUrl>(GetProcAddress(winhttp, "WinHttpCrackUrl"));
  auto pConnect = reinterpret_cast<FnConnect>(GetProcAddress(winhttp, "WinHttpConnect"));
  auto pOpenRequest =
      reinterpret_cast<FnOpenRequest>(GetProcAddress(winhttp, "WinHttpOpenRequest"));
  auto pSetOption = reinterpret_cast<FnSetOption>(GetProcAddress(winhttp, "WinHttpSetOption"));
  auto pSendRequest =
      reinterpret_cast<FnSendRequest>(GetProcAddress(winhttp, "WinHttpSendRequest"));
  auto pReceiveResponse =
      reinterpret_cast<FnReceiveResponse>(GetProcAddress(winhttp, "WinHttpReceiveResponse"));
  auto pQueryHeaders =
      reinterpret_cast<FnQueryHeaders>(GetProcAddress(winhttp, "WinHttpQueryHeaders"));
  auto pReadData = reinterpret_cast<FnReadData>(GetProcAddress(winhttp, "WinHttpReadData"));
  auto pCloseHandle =
      reinterpret_cast<FnCloseHandle>(GetProcAddress(winhttp, "WinHttpCloseHandle"));

  if (!pOpen || !pCrackUrl || !pConnect || !pOpenRequest || !pSetOption || !pSendRequest ||
      !pReceiveResponse || !pQueryHeaders || !pReadData || !pCloseHandle) {
    return false;
  }

  struct HandleGuard {
    HINTERNET h = nullptr;
    FnCloseHandle close_fn = nullptr;
    ~HandleGuard() {
      if (h && close_fn) close_fn(h);
    }
  };

  std::vector<wchar_t> host_buf(url.size() + 1, L'\0');
  std::vector<wchar_t> path_buf(url.size() + 1, L'\0');
  std::vector<wchar_t> extra_buf(url.size() + 1, L'\0');
  URL_COMPONENTSW uc{};
  uc.dwStructSize = sizeof(uc);
  uc.lpszHostName = host_buf.data();
  uc.dwHostNameLength = static_cast<DWORD>(host_buf.size());
  uc.lpszUrlPath = path_buf.data();
  uc.dwUrlPathLength = static_cast<DWORD>(path_buf.size());
  uc.lpszExtraInfo = extra_buf.data();
  uc.dwExtraInfoLength = static_cast<DWORD>(extra_buf.size());
  if (!pCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &uc)) return false;
  if (uc.nScheme != INTERNET_SCHEME_HTTPS && uc.nScheme != INTERNET_SCHEME_HTTP) return false;

  std::wstring target_path(path_buf.data());
  if (extra_buf[0] != L'\0') target_path.append(extra_buf.data());
  if (target_path.empty()) target_path = L"/";

  HandleGuard session{
      pOpen(L"DWG2Recomp/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS, 0),
      pCloseHandle};
  if (!session.h) return false;

  HandleGuard conn{pConnect(session.h, host_buf.data(), uc.nPort, 0), pCloseHandle};
  if (!conn.h) return false;

  const DWORD req_flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
  HandleGuard req{pOpenRequest(conn.h, L"GET", target_path.c_str(), nullptr, WINHTTP_NO_REFERER,
                               WINHTTP_DEFAULT_ACCEPT_TYPES, req_flags),
                  pCloseHandle};
  if (!req.h) return false;

  DWORD redirect_policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
  pSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirect_policy, sizeof(redirect_policy));

  if (!pSendRequest(req.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      !pReceiveResponse(req.h, nullptr)) {
    return false;
  }

  DWORD status = 0;
  DWORD status_len = sizeof(status);
  if (!pQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                     WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_len, WINHTTP_NO_HEADER_INDEX) ||
      status < 200 || status >= 300) {
    return false;
  }

  uint64_t total_bytes = 0;
  {
    wchar_t len_buf[64]{};
    DWORD len_bytes = sizeof(len_buf);
    if (pQueryHeaders(req.h, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, len_buf,
                      &len_bytes, WINHTTP_NO_HEADER_INDEX)) {
      total_bytes = std::wcstoull(len_buf, nullptr, 10);
    }
  }

  auto cleanup_tmp = [&] {
    std::error_code rm_ec;
    std::filesystem::remove(tmp_path, rm_ec);
  };

  {
    std::ofstream out(tmp_path, std::ios::binary | std::ios::trunc);
    if (!out) {
      cleanup_tmp();
      return false;
    }

    std::vector<uint8_t> chunk(65536);
    uint64_t done = 0;
    if (progress_cb) progress_cb(0, total_bytes);

    for (;;) {
      if (cancel && cancel->load(std::memory_order_acquire)) {
        out.close();
        cleanup_tmp();
        return false;
      }
      DWORD read_bytes = 0;
      if (!pReadData(req.h, chunk.data(), static_cast<DWORD>(chunk.size()), &read_bytes)) {
        out.close();
        cleanup_tmp();
        return false;
      }
      if (read_bytes == 0) break;
      out.write(reinterpret_cast<const char*>(chunk.data()), read_bytes);
      if (!out) {
        out.close();
        cleanup_tmp();
        return false;
      }
      done += read_bytes;
      if (progress_cb) progress_cb(done, total_bytes);
    }
    out.flush();
    if (!out) {
      out.close();
      cleanup_tmp();
      return false;
    }
  }

  if ((cancel && cancel->load(std::memory_order_acquire)) || !ValidatePackFile(tmp_path)) {
    cleanup_tmp();
    return false;
  }

  if (!MoveFileExW(tmp_path.c_str(), final_path.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    cleanup_tmp();
    return false;
  }
  return true;
}
#endif

}  // namespace dwg2::hd_pack
