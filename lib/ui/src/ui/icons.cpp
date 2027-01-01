#include "ui/icons.h"

#include <cstdlib>

namespace ui {

void drawIcon(Canvas& canvas, int x, int y, const Icon& icon, Color color) {
  const int stride = (icon.width + 7) / 8;
  for (int row = 0; row < icon.height; row++) {
    for (int col = 0; col < icon.width; col++) {
      if (icon.bits[row * stride + col / 8] & (0x80 >> (col % 8))) {
        canvas.setPixel(x + col, y + row, color);
      }
    }
  }
}

const Icon& weatherIcon(WeatherIcon kind, int size) {
  if (kind == WeatherIcon::kSnowHeavy) kind = WeatherIcon::kSnow;  // same drawing
  const WeatherIconEntry* best = &kWeatherIcons[0];
  for (size_t i = 0; i < kWeatherIconCount; i++) {
    const WeatherIconEntry& e = kWeatherIcons[i];
    if (e.kind != kind) continue;
    if (best->kind != kind || std::abs(e.icon.width - size) < std::abs(best->icon.width - size)) {
      best = &e;
    }
  }
  return best->icon;
}

namespace {

// The picture of a kind, or of the one shown instead.
const Icon& pictureOf(const WeatherIconEntry* icons, size_t count, WeatherIcon kind) {
  for (size_t i = 0; i < count; i++) {
    if (icons[i].kind == kind) return icons[i].icon;
  }
  switch (kind) {
    case WeatherIcon::kSnowLight:
      kind = WeatherIcon::kSnow;
      break;
    case WeatherIcon::kShowers:
    case WeatherIcon::kShowersLight:
    case WeatherIcon::kShowersModerate:
    case WeatherIcon::kFreezingRain:
      kind = WeatherIcon::kRain;
      break;
    default:
      break;
  }
  for (size_t i = 0; i < count; i++) {
    if (icons[i].kind == kind) return icons[i].icon;
  }
  return icons[0].icon;
}

}  // namespace

const Icon& bandIcon(WeatherIcon kind) { return pictureOf(kBandIcons, kBandIconCount, kind); }

const Icon& clockIcon(WeatherIcon kind) { return pictureOf(kClockIcons, kClockIconCount, kind); }

}  // namespace ui
