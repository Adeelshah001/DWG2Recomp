#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

#include "game_ui_assets.h"
#include "recomp_menu_l10n.h"
#include "recomp_menu_state.h"

namespace dwg2::recomp_menu {

struct Box {
  float x0, y0, x1, y1;

  float Width() const { return x1 - x0; }
  float Height() const { return y1 - y0; }
  Box Inset(float x, float y) const { return {x0 + x, y0 + y, x1 - x, y1 - y}; }
  Box Column(int index, int count, float gap) const {
    const float width = (Width() - gap * (count - 1)) / count;
    const float left = x0 + index * (width + gap);
    return {left, y0, left + width, y1};
  }
};

enum class Align { kLeft, kCenter, kRight };

struct TextPlacement {
  float x, y, scale;
};

inline TextPlacement PlaceText(Box box, float advance, float preferred_scale, Align align) {
  const float scale = std::min({preferred_scale, box.Height() / 28.0f,
                                box.Width() / std::max(1.0f, advance)});
  const float spare = box.Width() - advance * scale;
  const float offset = align == Align::kCenter ? spare / 2.0f : (align == Align::kRight ? spare : 0);
  return {box.x0 + offset, box.y0 + (box.Height() - 28.0f * scale) / 2.0f, scale};
}

constexpr uint32_t Rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
  return (uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(g) << 8) | uint32_t(r);
}

struct WrappedLines {
  std::array<std::string_view, 4> lines{};
  int count = 0;
};

inline bool IsUtf8Lead(unsigned char c) { return (c & 0xC0u) != 0x80u; }

inline size_t Utf8Codepoints(std::string_view sv) {
  size_t count = 0;
  for (unsigned char c : sv) {
    if (IsUtf8Lead(c)) ++count;
  }
  return count;
}

inline WrappedLines WrapModalLines(std::string_view text) {
  while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
  while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
  WrappedLines out;
  if (text.empty()) return out;

  bool has_non_ascii = false;
  for (unsigned char c : text) {
    if (c >= 0xE0u) {
      has_non_ascii = true;
      break;
    }
  }

  const size_t total_cp = Utf8Codepoints(text);
  constexpr size_t kSingleLineMaxCp = 38;
  constexpr size_t kTwoLineMaxCp = 44;
  if (!has_non_ascii && (total_cp <= kSingleLineMaxCp || text.find(' ') == std::string_view::npos)) {
    out.lines[0] = text;
    out.count = 1;
    return out;
  }
  if (has_non_ascii) {
    // Weighted CJK wrap (~1.0 per CJK char, ~0.6 per ASCII char) without splitting ASCII words.
    auto utf8_len = [](std::string_view sv, size_t i) -> size_t {
      const unsigned char b = static_cast<unsigned char>(sv[i]);
      if (b < 0x80u) return 1;
      if ((b & 0xE0u) == 0xC0u) return std::min<size_t>(2, sv.size() - i);
      if ((b & 0xF0u) == 0xE0u) return std::min<size_t>(3, sv.size() - i);
      return std::min<size_t>(4, sv.size() - i);
    };
    auto is_cjk_end_punct = [](std::string_view tok) {
      return tok == "。" || tok == "？" || tok == "！" || tok == "?" || tok == "!";
    };
    auto is_no_line_start = [](std::string_view tok) {
      return tok == "。" || tok == "、" || tok == "？" || tok == "！" || tok == "）" ||
             tok == "」" || tok == "』" || tok == "】" || tok == "・" || tok == "." ||
             tok == "," || tok == "?" || tok == "!" || tok == ")" || tok == ":";
    };
    auto span_weight = [&](std::string_view sv) -> double {
      double w = 0.0;
      for (size_t i = 0; i < sv.size();) {
        const size_t n = utf8_len(sv, i);
        w += (n >= 3) ? 1.0 : 0.6;
        i += n;
      }
      return w;
    };
    if (span_weight(text) <= 22.0) {
      out.lines[0] = text;
      out.count = 1;
      return out;
    }
    size_t line_start = 0;
    while (line_start < text.size() && out.count < 4) {
      while (line_start < text.size() && text[line_start] == ' ') ++line_start;
      if (line_start >= text.size()) break;
      if (out.count == 3 || span_weight(text.substr(line_start)) <= 22.0) {
        out.lines[out.count++] = text.substr(line_start);
        break;
      }
      size_t best_punct = 0;
      size_t best_break = 0;
      double cur_w = 0.0;
      for (size_t i = line_start; i < text.size();) {
        const size_t n = utf8_len(text, i);
        const std::string_view tok = text.substr(i, n);
        cur_w += (n >= 3) ? 1.0 : 0.6;
        const size_t next = i + n;
        const bool next_is_ascii_word =
            (next < text.size() && static_cast<unsigned char>(text[next]) < 0x80u &&
             text[next] != ' ' && n == 1 && text[i] != ' ');
        const bool next_no_start =
            (next < text.size() && is_no_line_start(text.substr(next, utf8_len(text, next))));
        const bool can_break = (next < text.size()) && !next_is_ascii_word && !next_no_start;
        if (can_break) {
          if (cur_w <= 22.0) {
            best_break = next;
            if (is_cjk_end_punct(tok) && cur_w >= 8.0) best_punct = next;
          } else {
            if (best_break == 0) best_break = next;
            break;
          }
        }
        i = next;
      }
      const size_t split_at = best_punct ? best_punct : (best_break ? best_break : text.size());
      std::string_view seg = text.substr(line_start, split_at - line_start);
      while (!seg.empty() && seg.back() == ' ') seg.remove_suffix(1);
      out.lines[out.count++] = seg;
      line_start = split_at;
    }
    return out;
  }
  if (total_cp <= kSingleLineMaxCp || text.find(' ') == std::string_view::npos) {
    out.lines[0] = text;
    out.count = 1;
    return out;
  }

  // Prefer a clean 2-line split (sentence punctuation boundary first, else balanced word split).
  size_t best_sent_end = 0;
  size_t best_sent_start = 0;
  size_t best_sent_diff = SIZE_MAX;
  size_t best_word_end = 0;
  size_t best_word_start = 0;
  size_t best_word_max = SIZE_MAX;
  size_t best_word_diff = SIZE_MAX;

  for (size_t i = 0; i < text.size();) {
    if (text[i] != ' ') {
      ++i;
      continue;
    }
    const size_t left_end = i;
    while (i < text.size() && text[i] == ' ') ++i;
    const size_t right_start = i;
    if (left_end == 0 || right_start >= text.size()) continue;
    const size_t left_cp = Utf8Codepoints(text.substr(0, left_end));
    const size_t right_cp = Utf8Codepoints(text.substr(right_start));
    const size_t diff = left_cp > right_cp ? left_cp - right_cp : right_cp - left_cp;
    const char end_ch = text[left_end - 1];
    if ((end_ch == '?' || end_ch == '.' || end_ch == '!') &&
        left_cp <= kTwoLineMaxCp && right_cp <= kTwoLineMaxCp && diff < best_sent_diff) {
      best_sent_diff = diff;
      best_sent_end = left_end;
      best_sent_start = right_start;
    }
    const size_t mx = std::max(left_cp, right_cp);
    if (mx < best_word_max || (mx == best_word_max && diff < best_word_diff)) {
      best_word_max = mx;
      best_word_diff = diff;
      best_word_end = left_end;
      best_word_start = right_start;
    }
  }

  if (best_sent_diff != SIZE_MAX) {
    out.lines[0] = text.substr(0, best_sent_end);
    out.lines[1] = text.substr(best_sent_start);
    out.count = 2;
    return out;
  }
  if (best_word_max <= kTwoLineMaxCp) {
    out.lines[0] = text.substr(0, best_word_end);
    out.lines[1] = text.substr(best_word_start);
    out.count = 2;
    return out;
  }

  // Balanced multi-line greedy word wrap across 3..4 lines without breaking words.
  const size_t target_cp = std::max<size_t>(26, (total_cp + 2) / 3);
  size_t line_start = 0;
  while (line_start < text.size() && out.count < 4) {
    while (line_start < text.size() && text[line_start] == ' ') ++line_start;
    if (line_start >= text.size()) break;
    if (out.count == 3) {
      out.lines[out.count++] = text.substr(line_start);
      break;
    }
    size_t pos = line_start;
    size_t line_end = line_start;
    while (pos < text.size()) {
      while (pos < text.size() && text[pos] == ' ') ++pos;
      size_t word_end = pos;
      while (word_end < text.size() && text[word_end] != ' ') ++word_end;
      if (word_end == pos) break;
      const size_t cand_cp = Utf8Codepoints(text.substr(line_start, word_end - line_start));
      if (line_end > line_start && cand_cp > target_cp) break;
      line_end = word_end;
      pos = word_end;
    }
    out.lines[out.count++] = text.substr(line_start, line_end - line_start);
    line_start = line_end;
  }
  return out;
}

struct NoMenuTexture {
  bool operator()(dwg2::ui_assets::TexId, Box, Box, uint32_t) const { return false; }
};

struct AchievementLabels {
  const char *tab, *sort, *normal, *recent, *unlocked, *locked, *unavailable, *restored;
};

inline constexpr AchievementLabels kAchievementLabels[] = {
    {"Achievements", "Sort", "Default", "Recently obtained", "Unlocked", "Locked",
     "Achievement data unavailable", "Restored"},
    {"Succès", "Tri", "Par défaut", "Obtenus récemment", "Débloqué", "Verrouillé",
     "Données de succès indisponibles", "Récupéré"},
    {"Erfolge", "Sortierung", "Standard", "Zuletzt erhalten", "Freigeschaltet", "Gesperrt",
     "Erfolgsdaten nicht verfügbar", "Wiederhergestellt"},
    {"Obiettivi", "Ordine", "Predefinito", "Ottenuti di recente", "Sbloccato", "Bloccato",
     "Dati degli obiettivi non disponibili", "Ripristinato"},
    {"Logros", "Orden", "Predeterminado", "Recién obtenidos", "Desbloqueado", "Bloqueado",
     "Datos de logros no disponibles", "Recuperado"},
    {"実績", "並び順", "標準", "最近解除した順", "解除済み", "未解除", "実績情報を取得できません", "復元済み"},
};

template <typename Fill, typename Tri, typename Text, typename Hit, typename Texture = NoMenuTexture>
void DrawMenuLayout(const MenuSnapshot& snap, float width, std::string_view fps_status,
                    Fill fill, Tri tri, Text text, Hit hit, Texture texture = {}) {
  using namespace dwg2::ui_assets;
  constexpr auto rule = Rgba(156, 141, 135, 205);
  constexpr auto line = Rgba(117, 79, 77);
  constexpr auto accent = Rgba(231, 196, 145);
  constexpr auto ink = Rgba(248, 240, 225);
  constexpr auto muted = Rgba(205, 193, 180);
  constexpr auto cell = Rgba(41, 25, 31);
  constexpr auto button = Rgba(53, 32, 39);
  constexpr auto opaque_box = Rgba(21, 5, 8, 255);
  constexpr Box whole{0, 0, 1, 1};
  const auto& t = l10n::Get(snap.language);
  const bool extracting = snap.view == View::kExtractingFmv;
  const bool downloading_hd = snap.view == View::kDownloadingHdPack;
  const bool busy_modal = extracting || downloading_hd;
  const bool modal = busy_modal || detail::IsConfirmModalView(snap.view);
  const float edge = (width - std::min(width - 64, 1184.0f)) / 2;
  const float left = edge + 26, right = width - left;
  const float center = width / 2;
  constexpr auto white = Rgba(255, 255, 255);
  constexpr auto pink = Rgba(255, 135, 237);
  const float rail = width / 3;
  const float content = rail + 36;
  const float detail = content + (right - content) * 0.41f;
  const bool display = snap.tab == MainTab::kDisplay;
  const auto focused = [&](int item) { return !modal && !snap.tabs_focused && snap.focus == item; };
  auto register_hit = [&](Box box, int id, int sub) {
    if (!modal || (!busy_modal && (id == kHitQuitYes || id == kHitQuitNo))) hit(box, id, sub);
  };

  auto framed = [&](Box box, uint32_t border, uint32_t color) {
    fill({box.x0, box.y0, box.x1, box.y0 + 1}, border);
    fill({box.x0, box.y1 - 1, box.x1, box.y1}, border);
    fill({box.x0, box.y0 + 1, box.x0 + 1, box.y1 - 1}, border);
    fill({box.x1 - 1, box.y0 + 1, box.x1, box.y1 - 1}, border);
    fill(box.Inset(1, 1), color);
  };
  auto frame_edges = [&](TexId id, Box box, float corner, float span) {
    // The game stores the 40px focus frame and 48px panel in padded 64px textures.
    constexpr float slice = 0.46f;
    const float uv[] = {0, span * slice, span * (1 - slice), span};
    const float x[] = {box.x0, box.x0 + corner, box.x1 - corner, box.x1};
    const float y[] = {box.y0, box.y0 + corner, box.y1 - corner, box.y1};
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 3; ++c) {
        if (r == 1 && c == 1) continue;
        texture(id, {x[c], y[r], x[c+1], y[r+1]}, {uv[c], uv[r], uv[c+1], uv[r+1]},
                Rgba(255, 255, 255));
      }
    }
  };
  auto panel_frame = [&](Box box, uint32_t border, uint32_t color) {
    framed(box, border, color);
    if (texture(kTexBackdrop, box.Inset(1, 1), whole, Rgba(255, 255, 255, 148)))
      frame_edges(kTexOuterPanel, box, 12, 48.f / 64);
  };
  auto label = [&](Box box, std::string_view value, float size = 0.81f,
                   uint32_t color = Rgba(248, 240, 225),
                   Align align = Align::kLeft) { text(box, value, size, color, align); };
  auto arrow = [&](Box box, std::string_view value, int id, int sub) {
    framed(box, line, button);
    texture(kTexInnerCell, box.Inset(1, 1), whole, Rgba(255, 255, 255, 72));
    label(box.Inset(8, 3), value, 0.77f, ink, Align::kCenter);
    register_hit(box, id, sub);
  };
  auto gauge = [&](Box track, int value, int count, int hit_id) {
    const float gap = count == 20 ? 3.f : 2.f;
    auto segment = [&](int i) {
      Box b = track.Column(i, count, gap);
      b.y0 = b.y1 - 14 - 14.f * i / (count - 1);
      return b;
    };
    // Draw by texture so each gauge needs only two batches.
    for (int i = 0; i < count; ++i) {
      Box slot = segment(i);
      if (!texture(kTexGaugeSlot, slot, {0, 0, 1, 0.625f}, Rgba(255, 255, 255)))
        framed(slot, rule, button);
    }
    for (int i = 0; i < std::clamp(value, 0, count); ++i) {
      const auto inside = segment(i).Inset(2, 2);
      const auto yellow = Rgba(255, 255, uint8_t(255 - 190 * i / (count - 1)));
      if (!texture(kTexGaugeFill, inside, {0, 0, 0.75f, 0.75f}, yellow)) fill(inside, yellow);
    }
    register_hit(track.Inset(-kSliderThumbRadius, 0), hit_id, 0);
  };
  // Exactly one translucent layer over gameplay, including during confirmations.
  const Box screen{0, 0, width, 720};
  if (!texture(kTexMenuField, screen, whole, Rgba(255, 255, 255, 128)))
    fill(screen, Rgba(0, 0, 0, 128));
  fill({0, 31, rail + 36, 33}, rule);
  tri(rail + 36, 31, rail + 36, 33, rail + 68, 65, rule);
  tri(rail + 36, 31, rail + 68, 65, rail + 68, 63, rule);
  fill({rail + 68, 63, width, 65}, rule);
  const Box title_box{left - 16, 35, rail + 26, 82};
  framed(title_box, rule, opaque_box);
  label({left, 37, rail + 20, 80}, t.title_main, 1.44f, white);
  if (!fps_status.empty()) {
    const Box fps_box{std::max(rail + 72.0f, right - 364.0f), 22, right - 162, 58};
    framed(fps_box, rule, opaque_box);
    label(fps_box.Inset(10, 2), fps_status, 0.74f, muted, Align::kCenter);
  }
  const Box close_box{right - 154, 22, right + 14, 58};
  framed(close_box, rule, opaque_box);
  label(close_box.Inset(10, 2), l10n::FormatClose(snap.language, snap.prompt_style),
        0.82f, ink, Align::kCenter);
  register_hit(close_box, kHitClose, 0);

  auto page = [&](int index, float y, std::string_view name) {
    const bool active = index == int(snap.tab);
    const Box b{left - 16, y, rail - 16, y + 50};
    framed(b, rule, opaque_box);
    if (active && !modal) {
      if (!texture(kTexGlowBeam, {0, y - 16, rail + 24, y + 92},
                   {0, 0, 0.80f, 0.65f}, white))
        fill({b.x0, y + 43, b.x1, y + 46}, pink);
      if (snap.tabs_focused)
        frame_edges(kTexFocusRing, b.Inset(0, 3), 12, 40.f / 64);
    }
    texture(kTexDivider, {b.x0, y + 42, b.x1, y + 46}, whole, white);
    label({b.x0 + 8, y + 2, b.x1 - 8, y + 42}, name, active ? 1.38f : 1.16f,
          active ? (snap.tabs_focused && !modal ? pink : white) : accent, Align::kCenter);
    register_hit(b, kHitMainTab, index);
  };
  panel_frame({content - 14, 92, right + 14, 645}, rule, Rgba(20, 4, 6, 156));
  auto option_frame = [&](Box box, bool active, bool opaque = false) {
    framed(box, active ? Rgba(238, 12, 119) : rule, opaque ? opaque_box : Rgba(21, 5, 8, 175));
    if (active) frame_edges(kTexFocusRing, box.Inset(-6, -6), 12, 40.f / 64);
  };
  auto command = [&](Box box, std::string_view name, int id, bool selected, int sub = 0,
                     bool opaque = false) {
    option_frame(box, selected, opaque);
    label(box.Inset(6, 2), name, 0.82f, selected ? white : ink, Align::kCenter);
    register_hit(box, id, sub);
  };
  auto footer_bar = [&](std::string_view msg, uint32_t color) {
    const Box footer{left - 16, 662, right + 14, 703};
    framed(footer, rule, opaque_box);
    label(footer.Inset(14, 3), msg, 0.78f, color, Align::kRight);
  };

  const auto& ach = kAchievementLabels[LanguageIndex(snap.language)];
  page(int(MainTab::kDisplay), 132, t.grp_display);
  page(int(MainTab::kGeneral), 192, t.tab_general);
  page(int(MainTab::kControls), 252, t.tab_controls);
  page(int(MainTab::kAchievements), 312, ach.tab);
  if (!modal) {
    const Box hint_box{left - 16, 374, rail - 16, 410};
    framed(hint_box, rule, opaque_box);
    label(hint_box.Inset(8, 4), l10n::FormatTabs(snap.language, snap.prompt_style),
          0.70f, muted, Align::kCenter);
  }
  auto action = [&](Box box, int id, std::string_view name) {
    command(box, name, kHitMainRow, focused(id), id);
  };
  const Box actions{content, 106, right, 144};
  action(actions.Column(0, 3, 10), kPause, snap.paused ? t.resume : t.pause);
  action(actions.Column(1, 3, 10), kRestart, t.restart);
  action(actions.Column(2, 3, 10), kQuitGame, t.quit_game);
  float y = 163;
  auto next_row = [&](float height, float gap) {
    const Box box{content, y, right, y + height};
    y = box.y1 + gap;
    return box;
  };
  auto row = [&](int item, float height, float gap) {
    const Box box = next_row(height, gap);
    option_frame(box, focused(item));
    register_hit(box, kHitMainRow, item);
    return box;
  };
  auto toggle = [&](int item, std::string_view name, bool enabled, float gap) {
    const Box box = row(item, 38, gap);
    const Box options{right - std::min(286.f, box.Width() * 0.38f), box.y0 + 2, right - 6, box.y1 - 2};
    label({content + 12, box.y0 + 4, options.x0 - 8, box.y1 - 4}, name);
    for (int i = 0; i < 2; ++i) {
      const Box side = options.Column(i, 2, 2);
      const bool on = i == 0, selected = on == enabled;
      const auto id = on ? (selected ? kTexOnActive : kTexOnIdle)
                         : (selected ? kTexOffActive : kTexOffIdle);
      const float x = (side.x0 + side.x1) / 2;
      const float half = std::min(side.Width() / 2, 32.f);
      const Box icon{x - half, side.y0 + 1, x + half, side.y1 - 1};
      const Box uv = snap.base_region == 1 ? whole : Box{0.25f, 0, 0.75f, 1};
      if (snap.language != kLangEnglish || !texture(id, icon, uv, white))
        label(side, on ? t.on : t.off, 0.83f, selected ? pink : muted, Align::kCenter);
      register_hit(side, on ? kHitToggleOn : kHitToggleOff, item);
    }
  };
  auto choice = [&](Box box, std::string_view value, int hit_id, int sub, bool selected) {
    label(box, value, 0.79f, selected ? pink : Rgba(176, 164, 164), Align::kCenter);
    register_hit(box, hit_id, sub);
  };
  auto cycle_row = [&](int item, std::string_view name, std::string_view val, int hit_id,
                       float gap, bool register_center = false) {
    const Box box = row(item, 39, gap);
    label({content + 12, box.y0 + 4, detail - 8, box.y1 - 4}, name);
    const Box choices{detail, box.y0 + 5, right - 6, box.y1 - 5};
    constexpr float kArrowWidth = 42.0f;
    arrow({choices.x0, choices.y0, choices.x0 + kArrowWidth, choices.y1}, "<", hit_id, -1);
    const Box val_box{choices.x0 + kArrowWidth + 6.0f, choices.y0,
                      choices.x1 - kArrowWidth - 6.0f, choices.y1};
    framed(val_box, line, button);
    label(val_box.Inset(8, 3), val, 0.77f, ink, Align::kCenter);
    if (register_center) register_hit(val_box, hit_id, 0);
    arrow({choices.x1 - kArrowWidth, choices.y0, choices.x1, choices.y1}, ">", hit_id, -2);
  };

  auto draw_rows = [&](const auto& items) {
    for (const int item : items) {
      const int r = FocusToMainRow(item);
      const float h = MainRowHeight(r);
      const float gap = display ? 12 : 8;
      switch (item) {
        case kFullscreen:
          toggle(kFullscreen, t.fullscreen, snap.fullscreen, gap);
          break;
        case kResolution: {
          const Box resolution = row(kResolution, h, gap);
          const int res = snap.resolution_pending ? snap.resolution_pending : snap.resolution;
          label({content + 12, resolution.y0 + 4, detail - 8, resolution.y1 - 4},
                snap.resolution_pending ? t.applying_res : t.resolution);
          const Box res_choices{detail, resolution.y0 + 5, right - 6, resolution.y1 - 5};
          constexpr const char* sizes[] = {"720p", "1440p", "2160p"};
          for (int i = 0; i < 3; ++i) {
            choice(res_choices.Column(i, 3, 6), sizes[i], kHitResStop, i + 1, res == i + 1);
          }
          break;
        }
        case kFov: {
          const Box fov = row(kFov, h, gap);
          label({content + 12, fov.y0 + 4, detail - 8, fov.y1 - 4},
                l10n::FormatFov(snap.language, snap.fov));
          const Box track{detail, fov.y0 + 3, right - 9, fov.y0 + 32};
          gauge(track, snap.fov / 5, 20, kHitFovSlider);
          const Box marks{detail, fov.y0 + 33, right - 8, fov.y1 - 4};
          label(marks.Column(0, 3, 4), t.fov_mark_default, 0.62f, muted);
          label(marks.Column(1, 3, 4), t.fov_mark_mid, 0.62f, muted, Align::kCenter);
          label(marks.Column(2, 3, 4), "+100%", 0.62f, muted, Align::kRight);
          break;
        }
        case kHdTextures:
          toggle(kHdTextures, t.hd_textures, snap.hd_textures, gap);
          break;
        case kFps: {
          const Box fps = row(kFps, 39.0f, 4.0f);
          label({content + 12, fps.y0 + 4, detail - 8, fps.y1 - 4}, t.frame_rate);
          const Box fps_choices{detail, fps.y0 + 5, right - 6, fps.y1 - 5};
          const char* rates[3] = {"60 FPS", "120 FPS", t.uncapped};
          constexpr int values[] = {60, 120, 0};
          for (int i = 0; i < 3; ++i) {
            choice(fps_choices.Column(i, 3, 6), rates[i], kHitFpsChoice, values[i],
                 snap.fps == values[i]);
          }
          const auto note = next_row(24.0f, gap);
          label(note.Inset(12, 0), t.fps_note, 0.70f, muted);
          break;
        }
        case kFpsCounter:
          toggle(kFpsCounter, t.fps_counter, snap.fps_counter, gap);
          break;
        case kVsync:
          toggle(kVsync, t.vsync, snap.vsync, gap);
          break;
        case kTurbo:
          toggle(kTurbo, t.turbo_mode, snap.turbo, gap);
          break;
        case kReciprocalFriendship: {
          toggle(kReciprocalFriendship, t.reciprocal_friendship, snap.reciprocal_friendship, 4);
          const auto note = next_row(24.0f, gap);
          label(note.Inset(12, 0), t.reciprocal_note, 0.70f, muted);
          break;
        }
        case kAutosave: {
          toggle(kAutosave, t.autosave, snap.autosave, 4);
          const auto note = next_row(24.0f, gap);
          label(note.Inset(12, 0), t.autosave_note, 0.70f, muted);
          break;
        }
        case kButtonPrompts:
          break;
        case kVoiceLanguage:
          cycle_row(kVoiceLanguage, t.voice_language_label,
                    l10n::VoiceLanguageName(snap.language, snap.pending_voice_language),
                    kHitVoiceChoice, gap, true);
          break;
        case kFmvLanguage:
          cycle_row(kFmvLanguage, t.fmv_language_label,
                    l10n::VoiceLanguageName(snap.language, snap.pending_fmv_language),
                    kHitFmvChoice, gap, true);
          break;
        case kLanguage:
          cycle_row(kLanguage, t.language_label, LanguageNativeName(snap.pending_language),
                    kHitLanguageChoice, gap, true);
          break;
      }
    }
  };
  const bool controls_capturing =
      snap.tab == MainTab::kControls && snap.capturing_action >= 0;
  if (display) draw_rows(kDisplayItems);
  else if (snap.tab == MainTab::kGeneral) draw_rows(kGeneralItems);
  else if (snap.tab == MainTab::kControls) {
    const int active_profile = ActiveControlsProfile(snap);
    const auto& profile = snap.working_profiles[active_profile];
    {
      const Box box{content, 158, right, 196};
      option_frame(box, focused(kButtonPrompts));
      register_hit(box, kHitMainRow, kButtonPrompts);
      label({content + 12, box.y0 + 4, detail - 8, box.y1 - 4}, t.button_prompts);
      const std::string prompt_text =
          snap.prompt_choice == 0
              ? (std::string(t.prompt_auto) + " (" +
                 l10n::PromptStyleLabel(snap.language, snap.prompt_style) + ")")
              : l10n::PromptStyleLabel(snap.language, snap.prompt_choice);
      const Box choices{detail, box.y0 + 5, right - 6, box.y1 - 5};
      constexpr float kArrowWidth = 42.0f;
      arrow({choices.x0, choices.y0, choices.x0 + kArrowWidth, choices.y1}, "<", kHitPromptChoice, -1);
      const Box val_box{choices.x0 + kArrowWidth + 6.0f, choices.y0,
                        choices.x1 - kArrowWidth - 6.0f, choices.y1};
      framed(val_box, line, button);
      label(val_box.Inset(8, 3), prompt_text, 0.77f, ink, Align::kCenter);
      arrow({choices.x1 - kArrowWidth, choices.y0, choices.x1, choices.y1}, ">", kHitPromptChoice, -2);
    }
    const Box table{content, 204, right - 18, 444};
    const float pitch = table.Height() / kWizVisibleRows;
    const float split = table.x0 + table.Width() * 0.42f;
    for (int row = 0; row < kWizVisibleRows; ++row) {
      const int item = snap.wiz_scroll + row;
      if (item >= dwg2::input::Count) break;
      const float ry = table.y0 + row * pitch;
      const Box box{table.x0, ry, table.x1, ry + pitch - 6};
      const bool active = controls_capturing && snap.capturing_action == item;
      const bool selected = (focused(kControlsRow) && snap.wiz_cursor == item) || active;
      option_frame(box, selected);
      label({box.x0 + 12, box.y0, split - 10, box.y1}, t.actions[item]);
      std::string binding = active ? std::string(t.wiz_waiting)
                                  : BindingLabel(profile.bind[item], active_profile, snap.language);
      if (!active && profile.alternate[item].kind != 0)
        binding += " / " + BindingLabel(profile.alternate[item], active_profile, snap.language);
      label({split + 10, box.y0, box.x1 - 12, box.y1}, binding, 0.78f,
            selected ? pink : ink, Align::kRight);
      register_hit(box, kHitWizRow, item);
    }
    const float step = (table.Height() - 6) / float(dwg2::input::Count);
    const float ty = table.y0 + snap.wiz_scroll * step;
    fill({right - 6, table.y0, right, table.y1 - 6}, cell);
    const Box thumb{right - 6, ty, right, ty + step * kWizVisibleRows};
    fill(thumb, pink);
    texture(kTexScrollBar, thumb, whole, white);
    const Box deadzone{content, 451, right, 491};
    option_frame(deadzone, focused(kControlsDeadzone));
    const float track = content + deadzone.Width() * 0.30f;
    label({content + 12, deadzone.y0, track - 10, deadzone.y1},
          l10n::FormatDeadzone(snap.language, profile.deadzone));
    gauge({track, 457, right - 12, 485}, profile.deadzone, 50, kHitWizDeadzone);
    auto camera_row = [&](Box box, std::string_view title, bool inverted, int focus_id, int hit_id) {
      option_frame(box, focused(focus_id));
      const Box options{right - std::min(300.f, box.Width() * 0.44f), box.y0 + 3, right - 6, box.y1 - 3};
      label({content + 12, box.y0 + 3, options.x0 - 8, box.y1 - 3}, title);
      const Box std_box = options.Column(0, 2, 6);
      const Box rev_box = options.Column(1, 2, 6);
      label(std_box, t.wiz_cam_standard, 0.79f, !inverted ? pink : Rgba(176, 164, 164), Align::kCenter);
      label(rev_box, t.wiz_cam_reverse, 0.79f, inverted ? pink : Rgba(176, 164, 164), Align::kCenter);
      register_hit(std_box, hit_id, 0);
      register_hit(rev_box, hit_id, 1);
    };
    camera_row({content, 498, right, 536}, t.wiz_camera_y, snap.working_camera_invert_y,
               kControlsCameraY, kHitWizCameraY);
    camera_row({content, 542, right, 580}, t.wiz_camera_x, snap.working_camera_invert_x,
               kControlsCameraX, kHitWizCameraX);
  }
  else {
    const Box sort = next_row(38, 12);
    option_frame(sort, focused(kAchievementSort));
    const float split = content + sort.Width() * 0.24f;
    label({content + 12, sort.y0, split - 6, sort.y1}, ach.sort);
    const Box options{split, sort.y0 + 3, right - 6, sort.y1 - 3};
    choice(options.Column(0, 2, 4), ach.normal, kHitAchievementSort, 0, !snap.achievement_recent);
    choice(options.Column(1, 2, 4), ach.recent, kHitAchievementSort, 1, snap.achievement_recent);
    const int count = snap.achievements ? int(snap.achievements->size()) : 0;
    if (!count) {
      label({content, 346, right, 390}, ach.unavailable, 0.85f, muted, Align::kCenter);
    } else {
      int earned = 0, points = 0, possible = 0;
      for (const auto& item : *snap.achievements) {
        possible += item.gamerscore;
        if (item.unlocked) {
          ++earned;
          points += item.gamerscore;
        }
      }
      const Box summary{left - 16, 424, rail - 16, 538};
      framed(summary, rule, opaque_box);
      label({summary.x0 + 8, 430, summary.x1 - 8, 467},
            std::to_string(earned) + " / " + std::to_string(count) + "  " + ach.unlocked,
            0.91f, ink, Align::kCenter);
      const Box track{summary.x0 + 16, 474, summary.x1 - 16, 482};
      fill(track, cell);
      if (earned) fill({track.x0, track.y0, track.x0 + track.Width() * earned / count, track.y1}, accent);
      label({summary.x0 + 8, 490, summary.x1 - 8, 526},
            std::to_string(points) + " / " + std::to_string(possible) + " G",
            0.91f, accent, Align::kCenter);

      const Box table{content, 213, right - 18, 483};
      const float pitch = table.Height() / kAchievementVisibleRows;
      const int first = std::clamp(snap.main_scroll, 0, std::max(0, count - kAchievementVisibleRows));
      for (int i = 0; i < kAchievementVisibleRows && first + i < count; ++i) {
        const int index = first + i;
        const auto& item = (*snap.achievements)[index];
        const float top = table.y0 + pitch * i;
        const Box box{content, top, table.x1, top + pitch - 7};
        const float score = box.x1 - 80, status = score - box.Width() * 0.23f;
        const bool active = focused(kAchievementEntry) && snap.achievement_cursor == index;
        option_frame(box, active);
        label({content + 12, top, status - 6, box.y1}, item.name, 0.80f, active ? white : ink);
        const auto state = !item.unlocked && item.target > 0
            ? std::to_string(item.progress) + " / " + std::to_string(item.target)
            : std::string(!item.unlocked ? ach.locked : item.obtained ? ach.unlocked : ach.restored);
        label({status, top, score, box.y1}, state, 0.75f, item.unlocked ? accent : muted, Align::kCenter);
        label({score + 4, top, box.x1 - 12, box.y1}, std::to_string(item.gamerscore) + " G",
              0.75f, item.unlocked ? accent : muted, Align::kRight);
        register_hit(box, kHitAchievementRow, index);
      }
      if (count > kAchievementVisibleRows) {
        const float step = (table.Height() - 7) / count;
        const float top = table.y0 + first * step;
        fill({right - 6, table.y0, right, table.y1 - 7}, cell);
        const Box thumb{right - 6, top, right, top + step * kAchievementVisibleRows};
        fill(thumb, pink);
        texture(kTexScrollBar, thumb, whole, white);
      }
      if (snap.focus == kAchievementEntry && snap.achievement_cursor >= 0 &&
          snap.achievement_cursor < count) {
        const auto lines = WrapModalLines((*snap.achievements)[snap.achievement_cursor].description);
        const float top = 533 - 12.f * lines.count;
        for (int i = 0; i < lines.count; ++i)
          label({content, top + i * 24, right, top + (i + 1) * 24},
                lines.lines[i], 0.78f, muted, Align::kCenter);
      }
    }
  }

  const Box buttons{content, 593, right, 631};
  if (snap.tab == MainTab::kControls) {
    command(buttons.Column(0, 2, 10), t.wiz_defaults, kHitWizDefaults, focused(kControlsDefaults));
    command(buttons.Column(1, 2, 10), t.wiz_save, kHitWizSave, focused(kControlsSave));
  } else {
    action(buttons.Column(0, 2, 10), kCheckUpdates, t.check_updates);
    action(buttons.Column(1, 2, 10), kResetDefaults, t.reset_defaults);
  }
  const Box about_box{left - 16, 566, rail - 16, 639};
  framed(about_box, rule, opaque_box);
  label({about_box.x0 + 12, 572, about_box.x1 - 8, 603}, t.grp_about, 0.91f, accent);
  const std::string about_text = l10n::FormatVersion(snap.language, snap.version_text) +
                                 " / " + t.made_by;
  label({about_box.x0 + 12, 604, about_box.x1 - 8, 631}, about_text, 0.72f, muted);
  if (!modal) {
    const auto default_footer =
        snap.tab == MainTab::kControls ? (controls_capturing ? t.wiz_press_input : t.wiz_hint)
                                       : t.footer_hint;
    footer_bar(snap.toast.empty() ? default_footer : snap.toast,
               controls_capturing ? pink : ink);
  }

  if (modal) {
    // Subdue the inactive choices locally without darkening the rest of the game.
    fill({content - 14, 92, right + 14, 645}, Rgba(0, 0, 0, 120));
    const Box dialog{center - 290, 224, center + 290, 496};
    panel_frame(dialog, rule, Rgba(25, 8, 12, 255));
    texture(kTexGlowBeam, {dialog.x0 + 1, 226, dialog.x1 - 1, 313}, {0, 0, 0.84f, 0.53f}, white);
    texture(kTexDivider, {dialog.x0 + 14, 290, dialog.x1 - 14, 294}, whole, white);
    const bool is_reset = snap.view == View::kConfirmResetDefaults;
    const bool is_region_switch = (snap.view == View::kConfirmRegionSwitch);
    const char* modal_title =
        is_reset ? t.reset_defaults_title : downloading_hd
            ? t.hd_downloading_title
            : (extracting
                   ? t.fmv_extracting_title
                   : (is_region_switch
                          ? t.region_switch_title
                          : ((snap.view == View::kConfirmHdDownload)
                                 ? t.hd_download_title
                                 : ((snap.view == View::kConfirmFmvExtract)
                                        ? t.fmv_extract_title
                                        : ((snap.view == View::kConfirmLanguageRestart ||
                                            snap.view == View::kConfirmVoiceRestart)
                                               ? t.lang_restart_title
                                               : (snap.view == View::kConfirmRestart
                                                      ? t.restart_title
                                                      : t.quit_title))))));
    const char* modal_body =
        is_reset ? t.reset_defaults_body : downloading_hd
            ? t.hd_downloading_body
            : (extracting
                   ? t.fmv_extracting_body
                   : (is_region_switch
                          ? (snap.base_region == 1 ? t.region_switch_to_en_body
                                                   : t.region_switch_to_jp_body)
                          : ((snap.view == View::kConfirmHdDownload)
                                 ? t.hd_download_body
                                 : ((snap.view == View::kConfirmFmvExtract)
                                        ? (snap.base_region == 1 ? t.fmv_extract_en_body
                                                                 : t.fmv_extract_jp_body)
                                        : (snap.view == View::kConfirmVoiceRestart
                                               ? t.voice_restart_body
                                               : (snap.view == View::kConfirmLanguageRestart
                                                      ? t.lang_restart_body
                                                      : t.unsaved_lost))))));
    label({dialog.x0 + 24, 244, dialog.x1 - 24, 290}, modal_title, 1.32f, white, Align::kCenter);
    const Box body_area{dialog.x0 + 24, 298, dialog.x1 - 24, 402};
    const auto wrapped = WrapModalLines(modal_body);
    if (wrapped.count > 0) {
      const float pref_scale = wrapped.count <= 3 ? 0.90f : 0.78f;
      const float line_h = wrapped.count <= 3 ? 28.0f : 23.0f;
      const float line_gap = wrapped.count <= 3 ? 6.0f : 3.0f;
      const float total_h =
          float(wrapped.count) * line_h + float(wrapped.count - 1) * line_gap;
      const float start_y = body_area.y0 + (body_area.Height() - total_h) / 2.0f;
      for (int i = 0; i < wrapped.count; ++i) {
        const float ly0 = start_y + float(i) * (line_h + line_gap);
        label({body_area.x0, ly0, body_area.x1, ly0 + line_h}, wrapped.lines[i], pref_scale, ink,
              Align::kCenter);
      }
    }
    if (busy_modal) {
      const Box bar{dialog.x0 + 36, 416, dialog.x1 - 36, 438};
      framed(bar, line, cell);
      const Box bar_inner = bar.Inset(2, 2);
      const uint64_t bytes_done = downloading_hd ? snap.hd_dl_bytes_done : snap.fmv_extract_bytes_done;
      const uint64_t bytes_total =
          downloading_hd ? snap.hd_dl_bytes_total : snap.fmv_extract_bytes_total;
      const float frac =
          (bytes_total > 0)
              ? std::clamp(float(double(bytes_done) / double(bytes_total)), 0.0f, 1.0f)
              : 0.0f;
      const float fill_w = bar_inner.Width() * frac;
      if (fill_w >= 1.0f) {
        fill({bar_inner.x0, bar_inner.y0, bar_inner.x0 + fill_w, bar_inner.y1}, accent);
      }
      const int pct =
          (bytes_total > 0)
              ? std::clamp(int((bytes_done * 100ULL) / bytes_total), 0, 100)
              : 0;
      std::string progress_label = std::to_string(pct) + "%";
      if (downloading_hd) {
        if (bytes_total > 0) {
          const uint64_t done_mb = bytes_done / (1024ULL * 1024ULL);
          const uint64_t total_mb = std::max<uint64_t>(1, bytes_total / (1024ULL * 1024ULL));
          progress_label +=
              " (" + std::to_string(done_mb) + " / " + std::to_string(total_mb) + " MB)";
        }
      } else if (snap.fmv_extract_files_total > 0) {
        progress_label += " (" + std::to_string(snap.fmv_extract_files_done) + "/" +
                          std::to_string(snap.fmv_extract_files_total) + ")";
      }
      label({dialog.x0 + 36, 446, dialog.x1 - 36, 474}, progress_label, 0.80f, ink, Align::kCenter);
    } else {
      const Box buttons{dialog.x0 + 36, 416, dialog.x1 - 36, 468};
      command(buttons.Column(0, 2, 12), is_region_switch ? t.switch_and_restart : t.yes,
           kHitQuitYes, snap.confirm_quit_yes);
      command(buttons.Column(1, 2, 12), is_region_switch ? t.cancel : t.no,
           kHitQuitNo, !snap.confirm_quit_yes);
    }
  }
}

}  // namespace dwg2::recomp_menu
