#pragma once

// LCARS-inspirierte Bestandsansicht, Querformat 320 x 172 Pixel.

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "esphome/components/display/display.h"
#include "esphome/components/dodena_scale/dodena_scale.h"

namespace dodena {

struct LcarsFonts {
  esphome::display::BaseFont *small;
  esphome::display::BaseFont *label;
  esphome::display::BaseFont *value;
};

using ScaleList = std::array<esphome::dodena_scale::DodenaScale *, 4>;

namespace lcars {

using esphome::Color;

inline const Color BACKGROUND(0, 0, 0);
inline const Color ORANGE(255, 146, 0);
inline const Color RED(255, 36, 0);
inline const Color GREEN(109, 219, 85);
inline const Color TEXT(255, 219, 170);
inline const Color TRACK(73, 73, 85);
inline const std::array<Color, 4> CHANNEL_COLORS = {
    Color(255, 182, 85),   // Vollwaschmittel
    Color(219, 146, 255),  // Colorwaschmittel
    Color(146, 182, 255),  // Hygienespüler
    Color(255, 146, 170),  // Weichspüler
};

constexpr int WIDTH = 320;
constexpr int SIDEBAR = 34;
constexpr int HEADER = 16;
constexpr int CORNER = 14;
constexpr int ROWS_TOP = 28;
constexpr int ROW_HEIGHT = 36;
constexpr int ROW_GAP = 4;
constexpr int CONTENT_LEFT = 44;
constexpr int BAR_WIDTH = 200;
constexpr int BAR_HEIGHT = 9;
constexpr int BAR_SEGMENTS = 20;

inline void draw_header(esphome::display::Display &it, const LcarsFonts &fonts, bool online) {
  using esphome::display::TextAlign;
  // Winkel: Kopfbalken und Seitenleiste mit gerundeter Außen- und Innenecke
  it.filled_circle(CORNER, CORNER, CORNER, ORANGE);
  it.filled_rectangle(CORNER, 0, CONTENT_LEFT + 40, HEADER, ORANGE);
  it.filled_rectangle(0, CORNER, SIDEBAR, ROWS_TOP - ROW_GAP - CORNER, ORANGE);
  it.filled_rectangle(0, ROWS_TOP - ROW_GAP, SIDEBAR, ROW_GAP + 1, BACKGROUND);
  it.filled_rectangle(SIDEBAR, HEADER, 8, 8, ORANGE);
  it.filled_circle(SIDEBAR + 8, HEADER + 8, 8, BACKGROUND);

  it.print(CONTENT_LEFT + 62, HEADER / 2, fonts.label, ORANGE, TextAlign::CENTER_LEFT, "DODENA SMART SCALE");
  it.filled_rectangle(244, 0, 24, HEADER, ORANGE);
  it.print(WIDTH - 2, HEADER / 2, fonts.small, online ? GREEN : RED, TextAlign::CENTER_RIGHT,
           online ? "ONLINE" : "OFFLINE");
}

inline void draw_bar(esphome::display::Display &it, int y, float percent, Color color) {
  constexpr int step = BAR_WIDTH / BAR_SEGMENTS;
  const int filled = percent <= 0.0f ? 0 : std::max(1, static_cast<int>(std::lround(percent * BAR_SEGMENTS / 100.0f)));
  for (int i = 0; i < BAR_SEGMENTS; i++)
    it.filled_rectangle(CONTENT_LEFT + i * step, y, step - 2, BAR_HEIGHT, i < filled ? color : TRACK);
}

// "1,84 L  36 WG" (WG = verbleibende Waschgänge)
inline std::string stock_text(const esphome::dodena_scale::DodenaScale &scale) {
  const int centiliters = static_cast<int>(std::lround(scale.stock_ml() / 10.0f));
  char buffer[32];
  snprintf(buffer, sizeof(buffer), "%d,%02d L  %d WG", centiliters / 100, centiliters % 100,
           static_cast<int>(scale.remaining_washes()));
  return buffer;
}

inline void draw_row(esphome::display::Display &it, const LcarsFonts &fonts, int index,
                     const esphome::dodena_scale::DodenaScale &scale) {
  using esphome::display::TextAlign;
  const int top = ROWS_TOP + index * ROW_HEIGHT;
  const Color color = CHANNEL_COLORS[index];
  const bool warning = scale.needs_reorder();

  it.filled_rectangle(0, top, SIDEBAR, ROW_HEIGHT - ROW_GAP, color);
  it.printf(SIDEBAR - 4, top + ROW_HEIGHT - ROW_GAP - 1, fonts.small, BACKGROUND, color, TextAlign::BOTTOM_RIGHT,
            "%02d", index + 1);
  it.print(CONTENT_LEFT, top + 8, fonts.label, color, TextAlign::CENTER_LEFT, scale.label());

  // Im Normalbetrieb Menge und Waschgänge, sonst den Grund für die Abweichung zeigen
  const int detail_right = CONTENT_LEFT + BAR_WIDTH - 2;
  if (scale.is_ready()) {
    it.print(detail_right, top + 8, fonts.small, TEXT, TextAlign::CENTER_RIGHT, stock_text(scale).c_str());
  } else {
    it.print(detail_right, top + 8, fonts.small, scale.has_fault() ? RED : TEXT, TextAlign::CENTER_RIGHT,
             scale.status_text());
  }

  const float percent = scale.has_stock() ? scale.fill_percent() : 0.0f;
  draw_bar(it, top + 20, percent, warning ? RED : color);
  if (scale.has_stock()) {
    it.printf(WIDTH - 2, top + 15, fonts.value, warning ? RED : TEXT, TextAlign::CENTER_RIGHT, "%d%%",
              static_cast<int>(std::lround(percent)));
  } else {
    it.print(WIDTH - 2, top + 15, fonts.value, TRACK, TextAlign::CENTER_RIGHT, "--");
  }
}

}  // namespace lcars

inline void draw_lcars_view(esphome::display::Display &it, const LcarsFonts &fonts, bool online,
                            const ScaleList &scales) {
  it.fill(lcars::BACKGROUND);
  lcars::draw_header(it, fonts, online);
  for (size_t i = 0; i < scales.size(); i++)
    lcars::draw_row(it, fonts, i, *scales[i]);
}

}  // namespace dodena
