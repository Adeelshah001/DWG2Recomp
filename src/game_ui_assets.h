#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <vector>
#include "player_settings.h"

namespace dwg2::ui_assets {

enum TexId : int {
  kTexFont = 0,
  kTexFontJis0,
  kTexFontJis1,
  kTexGlowBeam,
  kTexScrollBar,
  kTexDivider,
  kTexBackdrop,
  kTexFocusRing,
  kTexInnerCell,
  kTexOuterPanel,
  kTexWhite,
  kTexGaugeSlot,
  kTexGaugeFill,
  kTexOnActive,
  kTexOnIdle,
  kTexOffActive,
  kTexOffIdle,
  kTexMenuField,
  kTexCount
};

struct Image {
  uint32_t width = 0, height = 0;
  std::vector<uint8_t> rgba;
};

struct GlyphMetric {
  uint16_t cell_x = 0, cell_y = 0;
  uint8_t min_x = 0, max_x = 0, advance = 10;
  TexId tex_id = kTexFont;
  bool valid = false;
};

namespace detail {

struct JisGlyph {
  uint16_t cp;
  uint16_t idx;
};

// Exact Unicode -> (tex_id, cell_idx) mapping from the game's 1,951-entry Shift-JIS font table.
inline constexpr JisGlyph kJisGlyphs[] = {
    {0x00D7u, 42u}, {0x2026u, 19u}, {0x25A1u, 61u}, {0x25B3u, 63u}, {0x25CBu, 59u}, {0x3001u, 1u},
    {0x3002u, 2u}, {0x300Cu, 33u}, {0x300Du, 34u}, {0x300Eu, 35u}, {0x300Fu, 36u}, {0x3010u, 37u},
    {0x3011u, 38u}, {0x3041u, 135u}, {0x3042u, 136u}, {0x3043u, 137u}, {0x3044u, 138u}, {0x3045u, 139u},
    {0x3046u, 140u}, {0x3047u, 141u}, {0x3048u, 142u}, {0x3049u, 143u}, {0x304Au, 144u}, {0x304Bu, 145u},
    {0x304Cu, 146u}, {0x304Du, 147u}, {0x304Eu, 148u}, {0x304Fu, 149u}, {0x3050u, 150u}, {0x3051u, 151u},
    {0x3052u, 152u}, {0x3053u, 153u}, {0x3054u, 154u}, {0x3055u, 155u}, {0x3056u, 156u}, {0x3057u, 157u},
    {0x3058u, 158u}, {0x3059u, 159u}, {0x305Au, 160u}, {0x305Bu, 161u}, {0x305Cu, 162u}, {0x305Du, 163u},
    {0x305Eu, 164u}, {0x305Fu, 165u}, {0x3060u, 166u}, {0x3061u, 167u}, {0x3062u, 168u}, {0x3063u, 169u},
    {0x3064u, 170u}, {0x3065u, 171u}, {0x3066u, 172u}, {0x3067u, 173u}, {0x3068u, 174u}, {0x3069u, 175u},
    {0x306Au, 176u}, {0x306Bu, 177u}, {0x306Cu, 178u}, {0x306Du, 179u}, {0x306Eu, 180u}, {0x306Fu, 181u},
    {0x3070u, 182u}, {0x3071u, 183u}, {0x3072u, 184u}, {0x3073u, 185u}, {0x3074u, 186u}, {0x3075u, 187u},
    {0x3076u, 188u}, {0x3077u, 189u}, {0x3078u, 190u}, {0x3079u, 191u}, {0x307Au, 192u}, {0x307Bu, 193u},
    {0x307Cu, 194u}, {0x307Du, 195u}, {0x307Eu, 196u}, {0x307Fu, 197u}, {0x3080u, 198u}, {0x3081u, 199u},
    {0x3082u, 200u}, {0x3083u, 201u}, {0x3084u, 202u}, {0x3085u, 203u}, {0x3086u, 204u}, {0x3087u, 205u},
    {0x3088u, 206u}, {0x3089u, 207u}, {0x308Au, 208u}, {0x308Bu, 209u}, {0x308Cu, 210u}, {0x308Du, 211u},
    {0x308Eu, 212u}, {0x308Fu, 213u}, {0x3090u, 214u}, {0x3091u, 215u}, {0x3092u, 216u}, {0x3093u, 217u},
    {0x309Bu, 9u}, {0x309Cu, 10u}, {0x30A1u, 218u}, {0x30A2u, 219u}, {0x30A3u, 220u}, {0x30A4u, 221u},
    {0x30A5u, 222u}, {0x30A6u, 223u}, {0x30A7u, 224u}, {0x30A8u, 225u}, {0x30A9u, 226u}, {0x30AAu, 227u},
    {0x30ABu, 228u}, {0x30ACu, 229u}, {0x30ADu, 230u}, {0x30AEu, 231u}, {0x30AFu, 232u}, {0x30B0u, 233u},
    {0x30B1u, 234u}, {0x30B2u, 235u}, {0x30B3u, 236u}, {0x30B4u, 237u}, {0x30B5u, 238u}, {0x30B6u, 239u},
    {0x30B7u, 240u}, {0x30B8u, 241u}, {0x30B9u, 242u}, {0x30BAu, 243u}, {0x30BBu, 244u}, {0x30BCu, 245u},
    {0x30BDu, 246u}, {0x30BEu, 247u}, {0x30BFu, 248u}, {0x30C0u, 249u}, {0x30C1u, 250u}, {0x30C2u, 251u},
    {0x30C3u, 252u}, {0x30C4u, 253u}, {0x30C5u, 254u}, {0x30C6u, 255u}, {0x30C7u, 256u}, {0x30C8u, 257u},
    {0x30C9u, 258u}, {0x30CAu, 259u}, {0x30CBu, 260u}, {0x30CCu, 261u}, {0x30CDu, 262u}, {0x30CEu, 263u},
    {0x30CFu, 264u}, {0x30D0u, 265u}, {0x30D1u, 266u}, {0x30D2u, 267u}, {0x30D3u, 268u}, {0x30D4u, 269u},
    {0x30D5u, 270u}, {0x30D6u, 271u}, {0x30D7u, 272u}, {0x30D8u, 273u}, {0x30D9u, 274u}, {0x30DAu, 275u},
    {0x30DBu, 276u}, {0x30DCu, 277u}, {0x30DDu, 278u}, {0x30DEu, 279u}, {0x30DFu, 280u}, {0x30E0u, 281u},
    {0x30E1u, 282u}, {0x30E2u, 283u}, {0x30E3u, 284u}, {0x30E4u, 285u}, {0x30E5u, 286u}, {0x30E6u, 287u},
    {0x30E7u, 288u}, {0x30E8u, 289u}, {0x30E9u, 290u}, {0x30EAu, 291u}, {0x30EBu, 292u}, {0x30ECu, 293u},
    {0x30EDu, 294u}, {0x30EEu, 295u}, {0x30EFu, 296u}, {0x30F0u, 297u}, {0x30F1u, 298u}, {0x30F2u, 299u},
    {0x30F3u, 300u}, {0x30F4u, 301u}, {0x30F5u, 302u}, {0x30F6u, 303u}, {0x30FBu, 5u}, {0x30FCu, 13u},
    {0x4E00u, 352u}, {0x4E0Au, 1057u}, {0x4E0Bu, 417u}, {0x4E0Du, 1591u}, {0x4E26u, 1634u}, {0x4E2Du, 1341u},
    {0x4E86u, 1836u}, {0x4EBAu, 1101u}, {0x4F5Cu, 863u}, {0x4F7Fu, 887u}, {0x4FC2u, 674u}, {0x4FDDu, 1650u},
    {0x4FE1u, 1083u}, {0x505Cu, 1384u}, {0x50CFu, 1239u}, {0x5165u, 1481u}, {0x5168u, 1201u}, {0x518Du, 839u},
    {0x5207u, 1168u}, {0x521Du, 1012u}, {0x5225u, 1640u}, {0x5230u, 1442u}, {0x5236u, 1129u}, {0x5272u, 492u},
    {0x529Bu, 1847u}, {0x52D5u, 1452u}, {0x5341u, 988u}, {0x53CBu, 1773u}, {0x53CCu, 1213u}, {0x53D6u, 957u},
    {0x53EFu, 423u}, {0x53F3u, 363u}, {0x5408u, 808u}, {0x540Cu, 1453u}, {0x5411u, 773u}, {0x54E1u, 356u},
    {0x554Fu, 1753u}, {0x56DEu, 448u}, {0x5782u, 1111u}, {0x5831u, 1662u}, {0x589Cu, 1372u}, {0x58F0u, 1145u},
    {0x5909u, 1641u}, {0x5927u, 1293u}, {0x5931u, 934u}, {0x597Du, 774u}, {0x5B57u, 918u}, {0x5B58u, 1262u},
    {0x5B87u, 364u}, {0x5B8Cu, 504u}, {0x5B99u, 1343u}, {0x5B9Au, 1386u}, {0x5B9Fu, 938u}, {0x5BC6u, 1721u},
    {0x5C55u, 1408u}, {0x5DE6u, 832u}, {0x5DE8u, 606u}, {0x5EA6u, 1424u}, {0x5F53u, 1438u}, {0x5F85u, 1280u},
    {0x5F97u, 1460u}, {0x5FC5u, 1574u}, {0x6027u, 1131u}, {0x60C5u, 1066u}, {0x611Bu, 319u}, {0x614Bu, 1282u},
    {0x623Bu, 1752u}, {0x629Eu, 1297u}, {0x62BCu, 401u}, {0x6483u, 696u}, {0x64CDu, 1223u}, {0x6557u, 1508u},
    {0x65B0u, 1089u}, {0x65B9u, 1668u}, {0x65E5u, 1480u}, {0x660Eu, 1733u}, {0x661Fu, 1135u}, {0x6642u, 921u},
    {0x66F4u, 787u}, {0x66FFu, 1283u}, {0x6700u, 840u}, {0x671Fu, 555u}, {0x672Au, 1719u}, {0x672Cu, 1700u},
    {0x6A19u, 1578u}, {0x6A5Fu, 557u}, {0x6B21u, 922u}, {0x6B62u, 904u}, {0x6B63u, 1138u}, {0x6C42u, 596u},
    {0x6C7Au, 701u}, {0x6D88u, 1039u}, {0x6E08u, 848u}, {0x6E96u, 1006u}, {0x7121u, 1727u}, {0x72B6u, 1069u},
    {0x738Bu, 405u}, {0x7406u, 1820u}, {0x7528u, 1797u}, {0x753Bu, 443u}, {0x7684u, 1399u}, {0x76F4u, 1368u},
    {0x7834u, 1503u}, {0x78BAu, 481u}, {0x793Au, 925u}, {0x7981u, 644u}, {0x79FBu, 344u}, {0x7A81u, 1465u},
    {0x7BA1u, 521u}, {0x7D04u, 1761u}, {0x7D1Au, 601u}, {0x7D42u, 977u}, {0x7D44u, 1207u}, {0x7DE8u, 1643u},
    {0x7E3Eu, 1164u}, {0x8005u, 946u}, {0x80FDu, 1494u}, {0x81EAu, 927u}, {0x82F1u, 379u}, {0x884Cu, 798u},
    {0x8868u, 1581u}, {0x8981u, 1799u}, {0x898Bu, 725u}, {0x8996u, 910u}, {0x89AAu, 1096u}, {0x89D2u, 483u},
    {0x89E3u, 447u}, {0x8A00u, 740u}, {0x8A2Du, 1171u}, {0x8A8Du, 1485u}, {0x8A9Eu, 762u}, {0x8D77u, 565u},
    {0x8D85u, 1363u}, {0x8FBCu, 822u}, {0x8FD1u, 647u}, {0x9001u, 1236u}, {0x9032u, 1099u}, {0x9054u, 1303u},
    {0x9069u, 1400u}, {0x9078u, 1194u}, {0x91CEu, 1757u}, {0x9589u, 1635u}, {0x958Bu, 462u}, {0x95A2u, 530u},
    {0x9650u, 741u}, {0x9664u, 1022u}, {0x9678u, 1823u}, {0x9762u, 1740u}, {0x97F3u, 416u}, {0x9806u, 1010u},
    {0x9A13u, 730u}, {0x9F13u, 756u}, {0xFF01u, 8u}, {0xFF08u, 23u}, {0xFF09u, 24u}, {0xFF0Fu, 16u},
    {0xFF1Au, 6u}, {0xFF1Fu, 7u}, {0xFF21u, 83u}, {0xFF2Du, 95u}, {0xFF38u, 106u}, {0xFF5Eu, 18u},
};
inline constexpr size_t kJisGlyphCount = sizeof(kJisGlyphs) / sizeof(kJisGlyphs[0]);

}  // namespace detail

struct AssetPack {
  std::array<Image, kTexCount> textures;
  std::array<GlyphMetric, 128> ascii_glyphs{};
  std::array<GlyphMetric, 128> latin1_glyphs{};
  GlyphMetric oe_upper{};
  GlyphMetric oe_lower{};
  GlyphMetric space_wide{};
  std::array<GlyphMetric, detail::kJisGlyphCount> jis_glyphs{};
  bool from_game_data = false;

  const GlyphMetric* FindGlyph(uint32_t cp) const {
    if (cp < 128u) return ascii_glyphs[cp].valid ? &ascii_glyphs[cp] : nullptr;
    if (cp >= 0x80u && cp <= 0xFFu && latin1_glyphs[cp - 0x80u].valid) {
      return &latin1_glyphs[cp - 0x80u];
    }
    if (cp == 0x0152u) return oe_upper.valid ? &oe_upper : nullptr;
    if (cp == 0x0153u) return oe_lower.valid ? &oe_lower : nullptr;
    if (cp == 0x3000u) return space_wide.valid ? &space_wide : nullptr;
    if (cp <= 0xFFFFu) {
      const uint16_t target = static_cast<uint16_t>(cp);
      const auto* begin = detail::kJisGlyphs;
      const auto* end = begin + detail::kJisGlyphCount;
      const auto* it = std::lower_bound(
          begin, end, target,
          [](const detail::JisGlyph& entry, uint16_t key) { return entry.cp < key; });
      if (it != end && it->cp == target) {
        const auto& g = jis_glyphs[size_t(it - begin)];
        return g.valid ? &g : nullptr;
      }
    }
    return nullptr;
  }

  bool HasGlyph(uint32_t cp) const { return FindGlyph(cp) != nullptr; }

  const GlyphMetric& GlyphForCodepoint(uint32_t cp) const {
    if (const auto* g = FindGlyph(cp)) return *g;
    return ascii_glyphs['?'];
  }
};

inline uint32_t NextUtf8Codepoint(std::string_view text, size_t& index) {
  if (index >= text.size()) return 0;
  const unsigned char b0 = static_cast<unsigned char>(text[index++]);
  if (b0 < 0x80u) return b0;
  auto cont = [&](uint32_t& out) -> bool {
    if (index >= text.size()) return false;
    const unsigned char bx = static_cast<unsigned char>(text[index]);
    if ((bx & 0xC0u) != 0x80u) return false;
    out = (out << 6) | (bx & 0x3Fu);
    ++index;
    return true;
  };
  uint32_t cp = 0xFFFDu;
  if ((b0 & 0xE0u) == 0xC0u && b0 >= 0xC2u) {
    cp = b0 & 0x1Fu;
    if (!cont(cp)) return 0xFFFDu;
  } else if ((b0 & 0xF0u) == 0xE0u) {
    cp = b0 & 0x0Fu;
    if (!cont(cp) || !cont(cp)) return 0xFFFDu;
    if (cp < 0x800u || (cp >= 0xD800u && cp <= 0xDFFFu)) return 0xFFFDu;
  } else if ((b0 & 0xF8u) == 0xF0u && b0 <= 0xF4u) {
    cp = b0 & 0x07u;
    if (!cont(cp) || !cont(cp) || !cont(cp)) return 0xFFFDu;
    if (cp < 0x10000u || cp > 0x10FFFFu) return 0xFFFDu;
  }
  return cp;
}

namespace detail {

inline uint32_t ReadBE32(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
         (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

struct FontCell { uint32_t cp; uint8_t row, col; };

template <typename Fn>
inline void ForEachFontCell(Fn&& fn) {
  // Texture 2 / 3 in Font.g1t (512x512): 16x10 grid of 28x28 cells.
  for (uint32_t cp = 0x21u; cp <= 0x7Eu; ++cp) {
    fn(cp, uint8_t((cp - 0x20u) / 16u), uint8_t((cp - 0x20u) % 16u));
  }
  static constexpr FontCell kExtended[] = {
      {0x00C4u, 6, 0},  {0x00D6u, 6, 1},  {0x00DCu, 6, 2},  {0x00E4u, 6, 3},
      {0x00F6u, 6, 4},  {0x00FCu, 6, 5},  {0x00DFu, 6, 6},  {0x00C7u, 6, 7},
      {0x00C9u, 6, 8},  {0x00E7u, 6, 9},  {0x00E0u, 6, 10}, {0x00E2u, 6, 11},
      {0x00E8u, 6, 12}, {0x00E9u, 6, 13}, {0x00EAu, 6, 14}, {0x00EBu, 6, 15},
      {0x00EEu, 7, 0},  {0x00EFu, 7, 1},  {0x00F4u, 7, 2},  {0x00FBu, 7, 3},
      {0x00F9u, 7, 4},  {0x0153u, 7, 5},  {0x00B0u, 7, 6},  {0x00C0u, 7, 7},
      {0x00C2u, 7, 8},  {0x0152u, 7, 9},  {0x00C8u, 7, 10}, {0x00CAu, 7, 11},
      {0x00CBu, 7, 12}, {0x00CEu, 7, 13}, {0x00CFu, 7, 14}, {0x00D4u, 7, 15},
      {0x00D9u, 8, 0},  {0x00DBu, 8, 1},  {0x00CCu, 8, 2},  {0x00ECu, 8, 3},
      {0x00D2u, 8, 4},  {0x00F2u, 8, 5},  {0x00D1u, 8, 6},  {0x00F1u, 8, 7},
      {0x00C1u, 8, 8},  {0x00E1u, 8, 9},  {0x00CDu, 8, 10}, {0x00EDu, 8, 11},
      {0x00D3u, 8, 12}, {0x00F3u, 8, 13}, {0x00DAu, 8, 14}, {0x00FAu, 8, 15},
      {0x00BFu, 9, 0},  {0x00A1u, 9, 1},  {0x00AEu, 9, 5},
  };
  for (const auto& e : kExtended) fn(e.cp, e.row, e.col);
}

inline GlyphMetric* MutGlyphSlot(AssetPack& pack, uint32_t cp) {
  if (cp < 128u) return &pack.ascii_glyphs[cp];
  if (cp >= 0x80u && cp <= 0xFFu) return &pack.latin1_glyphs[cp - 0x80u];
  if (cp == 0x0152u) return &pack.oe_upper;
  if (cp == 0x0153u) return &pack.oe_lower;
  return nullptr;
}

inline bool MeasureCell28(const Image& tex, TexId tex_id, uint16_t cx, uint16_t cy,
                          GlyphMetric& out) {
  out = {};
  if (tex.width == 0 || tex.height == 0 || tex.rgba.size() < size_t(tex.width) * tex.height * 4u)
    return false;
  int min_x = 28, max_x = -1;
  for (int y = 0; y < 28; ++y) {
    if (uint32_t(cy + y) >= tex.height) break;
    for (int x = 0; x < 28; ++x) {
      if (uint32_t(cx + x) >= tex.width) break;
      uint8_t a = tex.rgba[(size_t(cy + y) * tex.width + (cx + x)) * 4u + 3u];
      if (a > 24) {
        if (x < min_x) min_x = x;
        if (x > max_x) max_x = x;
      }
    }
  }
  if (max_x < min_x) return false;
  out.cell_x = cx;
  out.cell_y = cy;
  out.min_x = uint8_t(min_x);
  out.max_x = uint8_t(max_x);
  int adv = (max_x - min_x + 1) + 2;
  if (adv < 6) adv = 6;
  if (adv > 28) adv = 28;
  out.advance = uint8_t(adv);
  out.tex_id = tex_id;
  out.valid = true;
  return true;
}

inline void MeasureFontGlyphs(const Image& font, AssetPack& pack) {
  pack.ascii_glyphs = {};
  pack.latin1_glyphs = {};
  pack.oe_upper = {};
  pack.oe_lower = {};
  pack.space_wide = {};
  pack.ascii_glyphs[' '].advance = 10;
  pack.ascii_glyphs[' '].valid = true;
  pack.space_wide.advance = 24;
  pack.space_wide.tex_id = kTexFontJis0;
  pack.space_wide.valid = true;
  if (font.width == 0 || font.height == 0 || font.rgba.size() < size_t(font.width) * font.height * 4u)
    return;
  ForEachFontCell([&](uint32_t cp, uint8_t row, uint8_t col) {
    GlyphMetric metric{};
    if (MeasureCell28(font, kTexFont, uint16_t(col) * 28u, uint16_t(row) * 28u, metric)) {
      if (auto* g = MutGlyphSlot(pack, cp)) *g = metric;
    }
  });
}

inline void MeasureJisGlyphs(AssetPack& pack) {
  pack.jis_glyphs = {};
  for (size_t i = 0; i < kJisGlyphCount; ++i) {
    const uint16_t idx = kJisGlyphs[i].idx;
    const TexId tid = (idx < 1296u) ? kTexFontJis0 : kTexFontJis1;
    const uint16_t local = (idx < 1296u) ? idx : uint16_t(idx - 1296u);
    const uint16_t cx = uint16_t(local % 36u) * 28u;
    const uint16_t cy = uint16_t(local / 36u) * 28u;
    MeasureCell28(pack.textures[tid], tid, cx, cy, pack.jis_glyphs[i]);
  }
}

inline Image MakeSolid(uint32_t w, uint32_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  Image img{w, h, std::vector<uint8_t>(size_t(w) * h * 4u)};
  for (size_t i = 0; i < size_t(w) * h; ++i) {
    img.rgba[i * 4 + 0] = r;
    img.rgba[i * 4 + 1] = g;
    img.rgba[i * 4 + 2] = b;
    img.rgba[i * 4 + 3] = a;
  }
  return img;
}

inline const uint8_t* FallbackGlyph5x7(uint32_t cp) {
  // 5-bit rows (bit 4 = left .. bit 0 = right), 7 rows high.
  struct Entry { uint32_t cp; uint8_t r[7]; };
  static constexpr Entry kFont[] = {
      {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}}, {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
      {'2', {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}}, {'3', {0x1F,0x02,0x04,0x06,0x01,0x11,0x0E}},
      {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}}, {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
      {'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}}, {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
      {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}}, {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
      {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}}, {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
      {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}}, {'D', {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}},
      {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}}, {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
      {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}}, {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
      {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}}, {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
      {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}}, {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
      {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}}, {'N', {0x11,0x19,0x15,0x13,0x11,0x11,0x11}},
      {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
      {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}}, {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
      {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}}, {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
      {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}}, {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
      {'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}}, {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
      {'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}}, {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
      {'a', {0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F}}, {'b', {0x10,0x10,0x16,0x19,0x11,0x11,0x1E}},
      {'c', {0x00,0x00,0x0E,0x10,0x10,0x11,0x0E}}, {'d', {0x01,0x01,0x0D,0x13,0x11,0x11,0x0F}},
      {'e', {0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E}}, {'f', {0x06,0x09,0x08,0x1C,0x08,0x08,0x08}},
      {'g', {0x00,0x0F,0x11,0x11,0x0F,0x01,0x0E}}, {'h', {0x10,0x10,0x16,0x19,0x11,0x11,0x11}},
      {'i', {0x04,0x00,0x0C,0x04,0x04,0x04,0x0E}}, {'j', {0x02,0x00,0x06,0x02,0x02,0x12,0x0C}},
      {'k', {0x10,0x10,0x12,0x14,0x18,0x14,0x12}}, {'l', {0x0C,0x04,0x04,0x04,0x04,0x04,0x0E}},
      {'m', {0x00,0x00,0x1A,0x15,0x15,0x11,0x11}}, {'n', {0x00,0x00,0x16,0x19,0x11,0x11,0x11}},
      {'o', {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E}}, {'p', {0x00,0x00,0x1E,0x11,0x1E,0x10,0x10}},
      {'q', {0x00,0x00,0x0F,0x11,0x0F,0x01,0x01}}, {'r', {0x00,0x00,0x16,0x19,0x10,0x10,0x10}},
      {'s', {0x00,0x00,0x0E,0x10,0x0E,0x01,0x1E}}, {'t', {0x08,0x08,0x1C,0x08,0x08,0x09,0x06}},
      {'u', {0x00,0x00,0x11,0x11,0x11,0x13,0x0D}}, {'v', {0x00,0x00,0x11,0x11,0x11,0x0A,0x04}},
      {'w', {0x00,0x00,0x11,0x11,0x15,0x15,0x0A}}, {'x', {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11}},
      {'y', {0x00,0x00,0x11,0x11,0x0F,0x01,0x0E}}, {'z', {0x00,0x00,0x1F,0x02,0x04,0x08,0x1F}},
      {'_', {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}}, {',', {0x00,0x00,0x00,0x00,0x06,0x04,0x08}},
      {'.', {0x00,0x00,0x00,0x00,0x00,0x06,0x06}}, {':', {0x00,0x06,0x06,0x00,0x06,0x06,0x00}},
      {';', {0x00,0x06,0x06,0x00,0x06,0x04,0x08}}, {'$', {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}},
      {'^', {0x04,0x0A,0x11,0x00,0x00,0x00,0x00}}, {'`', {0x08,0x04,0x02,0x00,0x00,0x00,0x00}},
      {'|', {0x04,0x04,0x04,0x00,0x04,0x04,0x04}}, {'?', {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}},
      {'!', {0x04,0x04,0x04,0x04,0x04,0x00,0x04}}, {'/', {0x01,0x01,0x02,0x04,0x08,0x10,0x10}},
      {'\\',{0x10,0x10,0x08,0x04,0x02,0x01,0x01}}, {'~', {0x00,0x00,0x08,0x15,0x02,0x00,0x00}},
      {'\'',{0x04,0x04,0x08,0x00,0x00,0x00,0x00}}, {'"', {0x0A,0x0A,0x14,0x00,0x00,0x00,0x00}},
      {'(', {0x02,0x04,0x08,0x08,0x08,0x04,0x02}}, {')', {0x08,0x04,0x02,0x02,0x02,0x04,0x08}},
      {'[', {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}}, {']', {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}},
      {'{', {0x02,0x04,0x04,0x08,0x04,0x04,0x02}}, {'}', {0x08,0x04,0x04,0x02,0x04,0x04,0x08}},
      {'+', {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}}, {'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
      {'=', {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}}, {'<', {0x02,0x04,0x08,0x10,0x08,0x04,0x02}},
      {'>', {0x08,0x04,0x02,0x01,0x02,0x04,0x08}}, {'%', {0x19,0x19,0x02,0x04,0x08,0x13,0x13}},
      {'#', {0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A}}, {'&', {0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}},
      {'*', {0x00,0x15,0x0E,0x1F,0x0E,0x15,0x00}}, {'@', {0x0E,0x11,0x17,0x15,0x17,0x10,0x0E}},
      {0x00C4u, {0x0A,0x04,0x0A,0x11,0x1F,0x11,0x11}}, {0x00D6u, {0x0A,0x00,0x0E,0x11,0x11,0x11,0x0E}},
      {0x00DCu, {0x0A,0x00,0x11,0x11,0x11,0x11,0x0E}}, {0x00E4u, {0x0A,0x00,0x0E,0x01,0x0F,0x11,0x0F}},
      {0x00F6u, {0x0A,0x00,0x0E,0x11,0x11,0x11,0x0E}}, {0x00FCu, {0x0A,0x00,0x11,0x11,0x11,0x13,0x0D}},
      {0x00DFu, {0x0E,0x11,0x11,0x1E,0x11,0x1E,0x10}}, {0x00C7u, {0x0E,0x11,0x10,0x10,0x11,0x0E,0x04}},
      {0x00C9u, {0x02,0x04,0x1F,0x10,0x1E,0x10,0x1F}}, {0x00E7u, {0x00,0x0E,0x10,0x10,0x11,0x0E,0x04}},
      {0x00E0u, {0x08,0x04,0x0E,0x01,0x0F,0x11,0x0F}}, {0x00E2u, {0x04,0x0A,0x0E,0x01,0x0F,0x11,0x0F}},
      {0x00E8u, {0x08,0x04,0x0E,0x11,0x1F,0x10,0x0E}}, {0x00E9u, {0x02,0x04,0x0E,0x11,0x1F,0x10,0x0E}},
      {0x00EAu, {0x04,0x0A,0x0E,0x11,0x1F,0x10,0x0E}}, {0x00EBu, {0x0A,0x00,0x0E,0x11,0x1F,0x10,0x0E}},
      {0x00EEu, {0x04,0x0A,0x0C,0x04,0x04,0x04,0x0E}}, {0x00EFu, {0x0A,0x00,0x0C,0x04,0x04,0x04,0x0E}},
      {0x00F4u, {0x04,0x0A,0x0E,0x11,0x11,0x11,0x0E}}, {0x00FBu, {0x04,0x0A,0x11,0x11,0x11,0x13,0x0D}},
      {0x00F9u, {0x08,0x04,0x11,0x11,0x11,0x13,0x0D}}, {0x0153u, {0x00,0x00,0x1A,0x15,0x1F,0x14,0x0E}},
      {0x00B0u, {0x06,0x09,0x09,0x06,0x00,0x00,0x00}}, {0x00C0u, {0x08,0x04,0x0E,0x11,0x1F,0x11,0x11}},
      {0x00C2u, {0x04,0x0A,0x0E,0x11,0x1F,0x11,0x11}}, {0x0152u, {0x0F,0x15,0x14,0x17,0x14,0x14,0x0F}},
      {0x00C8u, {0x08,0x04,0x1F,0x10,0x1E,0x10,0x1F}}, {0x00CAu, {0x04,0x0A,0x1F,0x10,0x1E,0x10,0x1F}},
      {0x00CBu, {0x0A,0x00,0x1F,0x10,0x1E,0x10,0x1F}}, {0x00CEu, {0x04,0x0A,0x0E,0x04,0x04,0x04,0x0E}},
      {0x00CFu, {0x0A,0x00,0x0E,0x04,0x04,0x04,0x0E}}, {0x00D4u, {0x04,0x0A,0x0E,0x11,0x11,0x11,0x0E}},
      {0x00D9u, {0x08,0x04,0x11,0x11,0x11,0x11,0x0E}}, {0x00DBu, {0x04,0x0A,0x11,0x11,0x11,0x11,0x0E}},
      {0x00CCu, {0x08,0x04,0x0E,0x04,0x04,0x04,0x0E}}, {0x00ECu, {0x08,0x04,0x0C,0x04,0x04,0x04,0x0E}},
      {0x00D2u, {0x08,0x04,0x0E,0x11,0x11,0x11,0x0E}}, {0x00F2u, {0x08,0x04,0x0E,0x11,0x11,0x11,0x0E}},
      {0x00D1u, {0x0D,0x12,0x11,0x19,0x15,0x13,0x11}}, {0x00F1u, {0x0D,0x12,0x00,0x16,0x19,0x11,0x11}},
      {0x00C1u, {0x02,0x04,0x0E,0x11,0x1F,0x11,0x11}}, {0x00E1u, {0x02,0x04,0x0E,0x01,0x0F,0x11,0x0F}},
      {0x00CDu, {0x02,0x04,0x0E,0x04,0x04,0x04,0x0E}}, {0x00EDu, {0x02,0x04,0x0C,0x04,0x04,0x04,0x0E}},
      {0x00D3u, {0x02,0x04,0x0E,0x11,0x11,0x11,0x0E}}, {0x00F3u, {0x02,0x04,0x0E,0x11,0x11,0x11,0x0E}},
      {0x00DAu, {0x02,0x04,0x11,0x11,0x11,0x11,0x0E}}, {0x00FAu, {0x02,0x04,0x11,0x11,0x11,0x13,0x0D}},
      {0x00BFu, {0x04,0x00,0x04,0x08,0x10,0x11,0x0E}}, {0x00A1u, {0x04,0x00,0x04,0x04,0x04,0x04,0x04}},
      {0x00AEu, {0x0E,0x11,0x1D,0x15,0x1D,0x11,0x0E}},
  };
  for (const auto& e : kFont) {
    if (e.cp == cp) return e.r;
  }
  return nullptr;
}

inline void RasterizeFallbackGlyph(Image& font, uint32_t cp, uint8_t row, uint8_t col) {
  const uint8_t* bits = FallbackGlyph5x7(cp);
  if (!bits || font.width < 512u || font.height < 512u || font.rgba.size() < 512u * 512u * 4u)
    return;
  uint32_t cx = uint32_t(col) * 28u + 3u;
  uint32_t cy = uint32_t(row) * 28u + 4u;
  for (int gy = 0; gy < 7; ++gy) {
    for (int gx = 0; gx < 5; ++gx) {
      if ((bits[gy] >> (4 - gx)) & 1u) {
        for (int sy = 0; sy < 3; ++sy) {
          for (int sx = 0; sx < 3; ++sx) {
            size_t p = (size_t(cy + gy * 3 + sy) * font.width + (cx + gx * 3 + sx)) * 4u;
            font.rgba[p + 0] = 255;
            font.rgba[p + 1] = 255;
            font.rgba[p + 2] = 255;
            font.rgba[p + 3] = 255;
          }
        }
      }
    }
  }
}

inline void SetFontRgbWhite(Image& img) {
  for (size_t i = 0; i + 3 < img.rgba.size(); i += 4) {
    img.rgba[i + 0] = 255;
    img.rgba[i + 1] = 255;
    img.rgba[i + 2] = 255;
  }
}

inline void NormalizeAndBackfillFontSheet(Image& font) {
  if (font.width == 256u && font.height == 512u && font.rgba.size() >= 256u * 512u * 4u) {
    // JP tex[2] packs half-width ASCII (rows 0..5) in 14x28 cells; expand into 512x512 28x28 cells.
    Image expanded{512u, 512u, std::vector<uint8_t>(512u * 512u * 4u, 0u)};
    for (uint32_t cp = 0x21u; cp <= 0x7Eu; ++cp) {
      const uint32_t row = (cp - 0x20u) / 16u;
      const uint32_t col = (cp - 0x20u) % 16u;
      const uint32_t sx0 = col * 14u, sy0 = row * 28u;
      const uint32_t dx0 = col * 28u, dy0 = row * 28u;
      for (uint32_t y = 0; y < 28u; ++y) {
        for (uint32_t x = 0; x < 14u; ++x) {
          const size_t sp = (size_t(sy0 + y) * 256u + (sx0 + x)) * 4u;
          const size_t dp = (size_t(dy0 + y) * 512u + (dx0 + x)) * 4u;
          expanded.rgba[dp + 0] = font.rgba[sp + 0];
          expanded.rgba[dp + 1] = font.rgba[sp + 1];
          expanded.rgba[dp + 2] = font.rgba[sp + 2];
          expanded.rgba[dp + 3] = font.rgba[sp + 3];
        }
      }
    }
    font = std::move(expanded);
  }
  SetFontRgbWhite(font);
  if (font.width < 512u || font.height < 512u || font.rgba.size() < size_t(font.width) * font.height * 4u)
    return;
  ForEachFontCell([&](uint32_t cp, uint8_t row, uint8_t col) {
    const uint32_t cx = uint32_t(col) * 28u;
    const uint32_t cy = uint32_t(row) * 28u;
    bool has_ink = false;
    for (uint32_t y = 0; y < 28u && !has_ink; ++y) {
      for (uint32_t x = 0; x < 28u; ++x) {
        if (font.rgba[(size_t(cy + y) * font.width + (cx + x)) * 4u + 3u] > 24u) {
          has_ink = true;
          break;
        }
      }
    }
    if (!has_ink) RasterizeFallbackGlyph(font, cp, row, col);
  });
}

inline AssetPack BuildFallbackPack() {
  AssetPack pack;
  pack.from_game_data = false;
  pack.textures[kTexWhite] = MakeSolid(4, 4, 255, 255, 255, 255);
  pack.textures[kTexFontJis0] = MakeSolid(4, 4, 255, 255, 255, 0);
  pack.textures[kTexFontJis1] = MakeSolid(4, 4, 255, 255, 255, 0);

  // 512x512 fallback font sheet using the 16x10 28x28 cell layout of Font.g1t tex 2.
  Image font{512, 512, std::vector<uint8_t>(512u * 512u * 4u, 0)};
  ForEachFontCell([&](uint32_t cp, uint8_t row, uint8_t col) {
    RasterizeFallbackGlyph(font, cp, row, col);
  });
  pack.textures[kTexFont] = std::move(font);
  MeasureFontGlyphs(pack.textures[kTexFont], pack);

  auto make_box = [](uint32_t w, uint32_t h, uint32_t border,
                     uint8_t br, uint8_t bg, uint8_t bb, uint8_t ba,
                     uint8_t fr, uint8_t fg, uint8_t fb, uint8_t fa) {
    Image img{w, h, std::vector<uint8_t>(size_t(w) * h * 4u)};
    for (uint32_t y = 0; y < h; ++y) {
      for (uint32_t x = 0; x < w; ++x) {
        bool edge = x < border || y < border || x + border >= w || y + border >= h;
        size_t p = (size_t(y) * w + x) * 4u;
        img.rgba[p + 0] = edge ? br : fr;
        img.rgba[p + 1] = edge ? bg : fg;
        img.rgba[p + 2] = edge ? bb : fb;
        img.rgba[p + 3] = edge ? ba : fa;
      }
    }
    return img;
  };

  // Procedural UI chrome fallbacks matching game asset dimensions.
  {
    Image beam{128, 256, std::vector<uint8_t>(128u * 256u * 4u)};
    for (uint32_t y = 0; y < 256; ++y) {
      float fy = 1.0f - (float(y >= 128 ? y - 128 : 127 - y) / 128.0f);
      for (uint32_t x = 0; x < 128; ++x) {
        float fx = 1.0f - (float(x >= 64 ? x - 64 : 63 - x) / 64.0f);
        uint8_t a = uint8_t(fx * fy * 200.0f);
        size_t p = (size_t(y) * 128u + x) * 4u;
        beam.rgba[p + 0] = 246;
        beam.rgba[p + 1] = 234;
        beam.rgba[p + 2] = 211;
        beam.rgba[p + 3] = a;
      }
    }
    pack.textures[kTexGlowBeam] = std::move(beam);
  }
  pack.textures[kTexScrollBar] = make_box(32, 256, 4, 228, 202, 166, 220, 120, 96, 80, 180);
  {
    Image div{64, 4, std::vector<uint8_t>(64u * 4u * 4u)};
    for (uint32_t y = 0; y < 4; ++y) {
      for (uint32_t x = 0; x < 64; ++x) {
        float fx = 1.0f - (float(x >= 32 ? x - 32 : 31 - x) / 32.0f);
        size_t p = (size_t(y) * 64u + x) * 4u;
        div.rgba[p + 0] = 228;
        div.rgba[p + 1] = 202;
        div.rgba[p + 2] = 166;
        div.rgba[p + 3] = (y == 1 || y == 2) ? uint8_t(fx * 220.0f) : 0;
      }
    }
    pack.textures[kTexDivider] = std::move(div);
  }
  pack.textures[kTexBackdrop] = MakeSolid(128, 64, 20, 12, 14, 180);
  pack.textures[kTexFocusRing] = make_box(64, 64, 4, 246, 234, 211, 240, 0, 0, 0, 0);
  pack.textures[kTexInnerCell] = make_box(32, 32, 2, 110, 88, 82, 220, 32, 20, 22, 180);
  pack.textures[kTexOuterPanel] = make_box(64, 64, 3, 228, 202, 166, 220, 24, 14, 16, 200);
  return pack;
}

}  // namespace detail

inline bool DecodeXboxBc3ToRgba(const uint8_t* src, size_t src_bytes, uint32_t w, uint32_t h,
                                std::vector<uint8_t>& out_rgba) {
  if (!src || w == 0 || h == 0) return false;
  uint64_t bx_count = (uint64_t(w) + 3u) / 4u;
  uint64_t by_count = (uint64_t(h) + 3u) / 4u;
  if (bx_count * by_count * 16ull > src_bytes) return false;
  out_rgba.assign(size_t(w) * size_t(h) * 4u, 0);

  auto rgb565 = [](uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
    uint8_t r5 = uint8_t((c >> 11) & 31u);
    uint8_t g6 = uint8_t((c >> 5) & 63u);
    uint8_t b5 = uint8_t(c & 31u);
    r = uint8_t((r5 << 3) | (r5 >> 2));
    g = uint8_t((g6 << 2) | (g6 >> 4));
    b = uint8_t((b5 << 3) | (b5 >> 2));
  };

  for (uint32_t by = 0; by < by_count; ++by) {
    for (uint32_t bx = 0; bx < bx_count; ++bx) {
      const uint8_t* p = src + (size_t(by) * bx_count + bx) * 16u;
      uint8_t blk[16];
      for (int i = 0; i < 16; i += 2) {
        blk[i] = p[i + 1];
        blk[i + 1] = p[i];
      }

      uint8_t a[8];
      a[0] = blk[0];
      a[1] = blk[1];
      if (a[0] > a[1]) {
        for (int i = 1; i <= 6; ++i) a[i + 1] = uint8_t(((7 - i) * a[0] + i * a[1]) / 7);
      } else {
        for (int i = 1; i <= 4; ++i) a[i + 1] = uint8_t(((5 - i) * a[0] + i * a[1]) / 5);
        a[6] = 0;
        a[7] = 255;
      }
      uint64_t abits = 0;
      for (int i = 0; i < 6; ++i) abits |= uint64_t(blk[2 + i]) << (8 * i);

      uint16_t c0 = uint16_t(blk[8]) | (uint16_t(blk[9]) << 8);
      uint16_t c1 = uint16_t(blk[10]) | (uint16_t(blk[11]) << 8);
      uint8_t col[4][3]{};
      rgb565(c0, col[0][0], col[0][1], col[0][2]);
      rgb565(c1, col[1][0], col[1][1], col[1][2]);
      for (int k = 0; k < 3; ++k) {
        col[2][k] = uint8_t((2 * col[0][k] + col[1][k]) / 3);
        col[3][k] = uint8_t((col[0][k] + 2 * col[1][k]) / 3);
      }
      uint32_t cbits = uint32_t(blk[12]) | (uint32_t(blk[13]) << 8) |
                       (uint32_t(blk[14]) << 16) | (uint32_t(blk[15]) << 24);

      for (uint32_t py = 0; py < 4; ++py) {
        uint32_t y = by * 4 + py;
        if (y >= h) continue;
        for (uint32_t px = 0; px < 4; ++px) {
          uint32_t x = bx * 4 + px;
          if (x >= w) continue;
          uint32_t idx = py * 4 + px;
          uint32_t ci = (cbits >> (2 * idx)) & 3u;
          uint32_t ai = uint32_t((abits >> (3 * idx)) & 7u);
          size_t dst = (size_t(y) * w + x) * 4u;
          out_rgba[dst + 0] = col[ci][0];
          out_rgba[dst + 1] = col[ci][1];
          out_rgba[dst + 2] = col[ci][2];
          out_rgba[dst + 3] = a[ai];
        }
      }
    }
  }
  return true;
}

inline bool ParseLinkdataG1t(const std::vector<uint8_t>& entry_data, size_t g1t_offset,
                             uint32_t tex_index, Image& out_image) {
  if (g1t_offset > entry_data.size() || entry_data.size() - g1t_offset < 28u) return false;
  const uint8_t* base = entry_data.data() + g1t_offset;
  size_t avail_total = entry_data.size() - g1t_offset;
  if (std::memcmp(base, "G1TG0050", 8) != 0) return false;

  uint32_t total = detail::ReadBE32(base + 8);
  uint32_t head = detail::ReadBE32(base + 12);
  uint32_t n = detail::ReadBE32(base + 16);
  (void)detail::ReadBE32(base + 20);
  (void)detail::ReadBE32(base + 24);
  if (total < 28u || head < 28u || tex_index >= n) return false;
  if (uint64_t(head) + uint64_t(n) * 4ull > avail_total) return false;

  uint32_t rel = detail::ReadBE32(base + head + size_t(tex_index) * 4u);
  if (uint64_t(head) + uint64_t(rel) + 8ull > avail_total) return false;
  const uint8_t* tex = base + head + rel;
  uint8_t fmt = tex[1];
  uint8_t dim = tex[2];
  uint32_t w = 1u << (dim >> 4);
  uint32_t h = 1u << (dim & 15u);

  size_t pix_off = size_t(head) + size_t(rel) + 8u;
  if (fmt == 8u) {
    if (!DecodeXboxBc3ToRgba(entry_data.data() + g1t_offset + pix_off,
                             avail_total - pix_off, w, h, out_image.rgba)) {
      return false;
    }
  } else if (fmt == 0u) {
    if (w == 0 || h == 0 || w > 4096u || h > 4096u) return false;
    const uint64_t needed = uint64_t(w) * uint64_t(h) * 4ull;
    if (needed > avail_total - pix_off) return false;
    const uint8_t* src = entry_data.data() + g1t_offset + pix_off;
    out_image.rgba.resize(size_t(needed));
    for (size_t i = 0; i < size_t(w) * size_t(h); ++i) {
      out_image.rgba[i * 4 + 0] = src[i * 4 + 1];
      out_image.rgba[i * 4 + 1] = src[i * 4 + 2];
      out_image.rgba[i * 4 + 2] = src[i * 4 + 3];
      out_image.rgba[i * 4 + 3] = src[i * 4 + 0];
    }
  } else {
    return false;
  }
  out_image.width = w;
  out_image.height = h;
  return true;
}

inline std::filesystem::path FindLinkdataBns() {
  std::error_code ec;
  wchar_t buf[32768]{};
  DWORD n = GetEnvironmentVariableW(L"DWG2_GAME_DATA_ROOT", buf, 32768);
  if (n > 0 && n < 32768) {
    auto env_bns = std::filesystem::path(buf) / L"data" / L"LINKDATA.BNS";
    if (std::filesystem::is_regular_file(env_bns, ec)) return env_bns;
  }
  const auto root = dwg2::settings::Path().parent_path();
  auto primary = root / L"game-data" / L"data" / L"LINKDATA.BNS";
  if (std::filesystem::is_regular_file(primary, ec)) return primary;
  auto jp = root / L"game-data-jp" / L"data" / L"LINKDATA.BNS";
  if (std::filesystem::is_regular_file(jp, ec)) return jp;
  return primary;
}

// The Options background is layered geometry. Bake its arcs and title ribbon once.
inline Image MenuField() {
  constexpr int w = 640, h = 360;
  auto image = detail::MakeSolid(w, h, 0, 0, 0, 255);
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const float radius = std::hypot(x - 430.f, y - 323.f);
      const float arc = (radius > 229 && radius < 240) || (radius > 348 && radius < 359)
                            ? -9 : (radius > 240 ? 9 : 0);
      const float rail = x < 212 ? 10 : 0;
      const float field = 14 + arc + rail + (h - y) * 0.018f;
      const float streak = std::max(0.f, 1.f - std::abs(y - 135.f) / 56.f) *
                           std::clamp((x - 426.f) / 214.f, 0.f, 1.f);
      const float edge = y + x * 0.134f;
      const float red = std::clamp((78.f - edge) / 16.f, 0.f, 1.f) *
                        (50 + std::min(93.f, edge * 2.6f));
      const float shine = 170.f * std::max(0.f, 1.f - std::abs(edge - 62.f) / 1.5f);
      auto* dst = &image.rgba[(y * w + x) * 4];
      dst[0] = uint8_t(std::min(255.f, field + 8 + red + shine + 75 * streak));
      dst[1] = uint8_t(std::max(0.f, field - red * 0.22f) + shine * 0.7f);
      dst[2] = uint8_t(std::max(0.f, field + 2 - red * 0.18f) + shine * 0.75f);
    }
  }
  return image;
}

inline AssetPack LoadPack(const std::filesystem::path& bns_path = FindLinkdataBns()) {
  std::error_code ec;
  uint64_t file_size = std::filesystem::file_size(bns_path, ec);
  if (ec || file_size < 16u) return detail::BuildFallbackPack();

  std::ifstream in(bns_path, std::ios::binary);
  if (!in) return detail::BuildFallbackPack();

  uint8_t hdr[16]{};
  in.read(reinterpret_cast<char*>(hdr), 16);
  if (!in) return detail::BuildFallbackPack();

  uint32_t count = detail::ReadBE32(hdr + 4);
  const bool is_jp = (count == 2490u);
  const uint32_t font_idx = is_jp ? 1212u : 1247u;
  const uint32_t chrome_idx = is_jp ? 1214u : 1249u;
  if (count <= chrome_idx || 16ull + uint64_t(count) * 8ull > file_size) {
    return detail::BuildFallbackPack();
  }

  auto read_entry = [&](uint32_t index, std::vector<uint8_t>& out) -> bool {
    uint8_t rec[8]{};
    in.seekg(std::streamoff(16ull + uint64_t(index) * 8ull), std::ios::beg);
    in.read(reinterpret_cast<char*>(rec), 8);
    if (!in) return false;
    uint32_t packed = detail::ReadBE32(rec);
    uint32_t size = detail::ReadBE32(rec + 4);
    uint64_t offset = uint64_t(packed & 0x1FFFFFu) << 11;
    if (size == 0 || size > 64u * 1024u * 1024u || offset + size > file_size) return false;
    out.resize(size);
    in.seekg(std::streamoff(offset), std::ios::beg);
    in.read(reinterpret_cast<char*>(out.data()), std::streamsize(size));
    return bool(in);
  };

  std::vector<uint8_t> font_entry, chrome_entry;
  if (!read_entry(font_idx, font_entry) || !read_entry(chrome_idx, chrome_entry)) {
    return detail::BuildFallbackPack();
  }

  AssetPack pack;
  if (!ParseLinkdataG1t(font_entry, 0, 0, pack.textures[kTexFontJis0]) ||
      !ParseLinkdataG1t(font_entry, 0, 1, pack.textures[kTexFontJis1]) ||
      !ParseLinkdataG1t(font_entry, 0, 2, pack.textures[kTexFont])) {
    return detail::BuildFallbackPack();
  }
  detail::SetFontRgbWhite(pack.textures[kTexFontJis0]);
  detail::SetFontRgbWhite(pack.textures[kTexFontJis1]);
  detail::NormalizeAndBackfillFontSheet(pack.textures[kTexFont]);
  detail::MeasureFontGlyphs(pack.textures[kTexFont], pack);
  detail::MeasureJisGlyphs(pack);

  struct ChromeSpec { TexId id; size_t g1t_offset; };
  static constexpr ChromeSpec kChrome[] = {
      {kTexGlowBeam, 560},   {kTexScrollBar, 33376}, {kTexDivider, 41616},
      {kTexBackdrop, 41920}, {kTexFocusRing, 50160}, {kTexInnerCell, 54304},
      {kTexOuterPanel, 55376},
  };
  for (const auto& c : kChrome) {
    if (!ParseLinkdataG1t(chrome_entry, c.g1t_offset, 0, pack.textures[c.id])) {
      return detail::BuildFallbackPack();
    }
  }

  pack.textures[kTexWhite] = detail::MakeSolid(4, 4, 255, 255, 255, 255);
  // option.tl places the sound gauge and state labels after localized title art.
  // Missing or unexpected pieces fall back individually to drawn controls.
  auto optional = [&](TexId id, size_t offset, unsigned w, unsigned h) {
    Image image;
    if (ParseLinkdataG1t(chrome_entry, offset, 0, image) && image.width == w && image.height == h)
      pack.textures[id] = std::move(image);
  };
  optional(kTexGaugeSlot, is_jp ? 589632 : 593728, 16, 16);
  optional(kTexGaugeFill, is_jp ? 589936 : 594032, 16, 8);
  const unsigned state_width = is_jp ? 64 : 128;
  optional(kTexOnActive, is_jp ? 605904 : 622288, state_width, 32);
  optional(kTexOnIdle, is_jp ? 610096 : 630576, state_width, 32);
  optional(kTexOffActive, is_jp ? 599616 : 609856, state_width, 32);
  optional(kTexOffIdle, is_jp ? 603808 : 618144, state_width, 32);
  pack.textures[kTexMenuField] = MenuField();
  pack.from_game_data = true;
  return pack;
}

}  // namespace dwg2::ui_assets
