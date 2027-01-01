#include "widgets/briefing/band.h"

#include <algorithm>
#include <cstdio>

#include "core/time.h"
#include "ui/elements.h"
#include "ui/fonts.h"
#include "ui/icons.h"
#include "ui/layout.h"
#include "ui/text.h"

namespace widgets::briefing {

namespace {

using ui::Color;

constexpr int kHeaderSpacing = 16;  // 2 px
constexpr int kWifiSize = 18;

// Centre (x) of the drawn pixels of an icon, relative to its left edge.
int inkCentre(const ui::Icon& icon) {
  const int bytes_per_row = (icon.width + 7) / 8;
  int left = icon.width;
  int right = -1;
  for (int y = 0; y < icon.height; y++) {
    for (int x = 0; x < icon.width; x++) {
      if ((icon.bits[y * bytes_per_row + x / 8] >> (7 - x % 8)) & 1) {
        left = std::min(left, x);
        right = std::max(right, x);
      }
    }
  }
  return right < 0 ? icon.width / 2 : (left + right + 1) / 2;
}

// The picture of the weather as a dotted outline (5 px grid, 3 px dots).
void drawDottedIcon(ui::Canvas& canvas, int x, int y, const ui::Icon& icon) {
  const int stride = (icon.width + 7) / 8;
  for (int row = 0; row < icon.height; row++) {
    for (int col = 0; col < icon.width; col++) {
      if (!(icon.bits[row * stride + col / 8] & (0x80 >> (col % 8)))) continue;
      if (col % 5 < 3 && row % 5 < 3) canvas.setPixel(x + col, y + row, Color::kBlack);
    }
  }
}

}  // namespace

const ui::Font& headerFont() { return ui::fonts::kRobotoCondensedBold20; }

int sentenceFill(const std::string& sentence) {
  return ui::textWidth(ui::fonts::kFraunces38, sentence) * 100 /
         (kClassicSentence.lines * kClassicSentence.width);
}

SentenceLayout layoutParts(const std::string& greeting, const std::vector<Part>& parts,
                           std::string* text, const SentenceBox& box) {
  const ui::Font& font = ui::fonts::kFraunces38;
  const int room = box.lines * box.width;
  const int width_min = room * kSentenceFillMinPercent / 100;
  const int width_max = room * kSentenceFillMaxPercent / 100;
  // The usual forms; with the terse ones; with those and a title cut with "…".
  using Forms = std::vector<std::vector<std::string>>;
  Forms usual, terse, cut;
  for (const Part& part : parts) {
    std::vector<std::string> forms = partForms(part);
    const bool has_cut = part.cut && forms.size() > 1 && forms.back() == part.shortest;
    if (has_cut) forms.pop_back();
    usual.push_back(forms);
    if (!part.terse.empty() &&
        ui::textWidth(font, part.terse) < ui::textWidth(font, forms.back())) {
      forms.push_back(part.terse);
    }
    terse.push_back(forms);
    if (has_cut) forms.push_back(part.shortest);
    cut.push_back(forms);
  }

  // The best combination of the forms of the first `count` parts with or
  // without the greeting; false if none fits.
  const auto best = [&](const Forms& choices, size_t count, const std::string& start,
                        std::string* out) {
    // Most combinations are far too long. Their width is added up from the
    // forms, which is much faster than building the sentence and breaking its
    // lines; a space goes at each break, 8 px are for the rounding.
    const int space = ui::textWidth(font, " ");
    const int limit = room + box.lines * space + 8;
    const int start_width = start.empty() ? 0 : ui::textWidth(font, start) + space;
    std::vector<std::vector<int>> widths(count);
    int narrowest = start_width;
    for (size_t i = 0; i < count; i++) {
      for (const std::string& form : choices[i]) {
        widths[i].push_back(ui::textWidth(font, form) + space);
      }
      narrowest += *std::min_element(widths[i].begin(), widths[i].end());
    }
    if (narrowest - space > limit) return false;
    std::vector<size_t> level(count, 0);  // 0 = longest form
    bool found = false;
    int best_distance = 0;
    std::vector<size_t> best_level;
    while (true) {
      int sum = start_width - space;
      for (size_t i = 0; i < count; i++) sum += widths[i][level[i]];
      bool complete = sum <= limit;
      std::string sentence;
      if (complete) {
        sentence = start;
        for (size_t i = 0; i < count; i++) {
          if (!sentence.empty()) sentence += " ";
          sentence += choices[i][level[i]];
        }
        ui::wrapText(font, sentence, box.width, box.lines, &complete);
      }
      if (complete) {
        const int w = ui::textWidth(font, sentence);
        // "At least half" counts more than the upper limit: a sentence below
        // half only wins if no other one reaches half. Within the range the
        // rank decides (below).
        const int distance = w < width_min   ? room + width_min - w
                             : w > width_max ? w - width_max
                                             : 0;
        // Lexicographic: the longer forms of the higher ranks win a tie.
        if (!found || distance < best_distance ||
            (distance == best_distance && level < best_level)) {
          found = true;
          best_distance = distance;
          best_level = level;
          *out = sentence;
        }
      }
      // Next combination (the last part counts fastest).
      size_t i = count;
      while (i > 0) {
        i--;
        if (++level[i] < choices[i].size()) break;
        level[i] = 0;
        if (i == 0) return found;
      }
    }
  };

  std::string sentence;
  bool done = false;
  for (size_t count = parts.size(); count > 0 && !done; count--) {
    const Forms* tried = nullptr;
    for (const Forms* forms : {&usual, &terse, &cut}) {
      if (tried != nullptr && *forms == *tried) continue;
      tried = forms;
      done = best(*forms, count, greeting, &sentence) ||
             (!greeting.empty() && best(*forms, count, "", &sentence));
      if (done) break;
    }
  }
  if (!done) {
    // Nothing fits: the most important part in its shortest form, shortened
    // with "…"; the greeting goes first, as everywhere. Without
    // parts the greeting alone.
    sentence = cut.empty() ? greeting : cut[0].back();
  }
  if (text != nullptr) *text = sentence;
  SentenceLayout out;
  out.lines = ui::wrapText(font, sentence, box.width, box.lines);
  return out;
}

std::vector<const DataSource*> BandView::sources() const {
  std::vector<const DataSource*> list;
  for (const BandSource& s : sources_) list.push_back(s.source);
  return list;
}

BandContext bandContext(const DrawContext& context, const weather::Forecast* forecast) {
  // Tomorrow from the same hour as the weather sentence.
  const weather::Forecast none;
  return {
      context.now_s, context.language,
      weatherPeriod(forecast != nullptr ? *forecast : none, context.now_s) == Greeting::kEvening};
}

std::vector<Part> sentenceParts(const DrawContext& context, const BandData& data) {
  std::vector<Part> parts;
  if (!core::isValidUnixTime(context.now_s)) return parts;
  if (!context.network_connected) {
    const bool de = context.language == ui::Language::kGerman;
    Part offline;
    offline.text = offlineText(data.as_of, context.language);
    if (!data.as_of.empty()) {
      offline.shorter = (de ? "Kein WLAN – Stand " : "No Wi-Fi – as of ") + data.as_of + ".";
      // The struck-through symbol already says that there is no Wi-Fi.
      offline.terse = (de ? "Stand\u00a0" : "As of\u00a0") + data.as_of + ".";
    }
    parts.push_back(offline);
  } else if (!data.failed.empty()) {
    // Shorter: without the times.
    std::vector<FailedSource> plain = data.failed;
    for (FailedSource& f : plain) f.as_of.clear();
    Part failure;
    failure.text = failureText(data.failed, context.language);
    const std::string shorter = failureText(plain, context.language);
    if (shorter != failure.text) failure.shorter = shorter;
    failure.terse = failureTerseText(data.failed, context.language);
    parts.push_back(failure);
  }
  // By rank after the notice; on a tie after the parts before it.
  const size_t notice = parts.size();
  for (const Part& p : data.parts) {
    if (p.text.empty()) continue;
    parts.insert(std::upper_bound(parts.begin() + notice, parts.end(), p.rank,
                                  [](int rank, const Part& q) { return rank < q.rank; }),
                 p);
  }
  return parts;
}

namespace {

// The greeting; alone (nothing else to say) the longer one with the weekday.
std::string greetingNow(const DrawContext& context, bool alone) {
  core::LocalTime now;
  if (!core::isValidUnixTime(context.now_s) || !core::toLocalTime(context.now_s, now)) return "";
  const Greeting greeting = greetingFor(now.hour);
  return alone ? greetingAlone(greeting, now.weekday, context.language)
               : greetingText(greeting, context.language);
}

}  // namespace

std::string bandSentence(const DrawContext& context, const BandData& data) {
  const std::vector<Part> parts = sentenceParts(context, data);
  return joinSentence(greetingNow(context, parts.empty()), parts);
}

void drawHeaderLine(ui::Canvas& canvas, const DrawContext& context) {
  // "DIENSTAG, 20. OKTOBER · 07:42" (Wi-Fi symbol when offline).
  core::LocalTime local;
  const bool valid =
      core::isValidUnixTime(context.now_s) && core::toLocalTime(context.now_s, local);
  char time[8] = "--:--";
  std::string header = time;
  if (valid) {
    std::snprintf(time, sizeof(time), "%02d:%02d", local.hour, local.minute);
    header = ui::toUpper(ui::longDate(context.language, local.weekday, local.day, local.month)) +
             " \u00b7 " + time;
  }
  const int end =
      ui::drawTrackedText(canvas, headerFont(), kHeaderX, kHeaderBaseline, header, kHeaderSpacing);
  if (!context.network_connected) {
    ui::drawWifiSymbol(canvas, end + 12, kHeaderBaseline - kWifiSize + 2, kWifiSize, false);
  }
}

namespace {

// What the band shows of the weather: the picture and the temperature of
// now; without fresh data (or no weather set up) a placeholder, because old
// data stays out of the band.
struct WeatherNow {
  bool known = false;
  ui::WeatherIcon picture = ui::WeatherIcon::kCloudy;
  std::string temperature = "\u2013\u00b0";
};

WeatherNow weatherNow(const DrawContext& context, const BandData& data) {
  WeatherNow now;
  if (data.forecast == nullptr) return now;
  const WeatherSummary s = summarize(*data.forecast, context.now_s);
  if (!s.valid) return now;
  now.known = true;
  now.picture = s.picture;
  now.temperature = nowText(s, context.language);
  return now;
}

void drawPicture(ui::Canvas& canvas, int x, int y, const ui::Icon& icon, bool known) {
  if (known) {
    ui::drawIcon(canvas, x, y, icon);
  } else {
    drawDottedIcon(canvas, x, y, icon);
  }
}

void drawClassicWeather(ui::Canvas& canvas, const WeatherNow& now) {
  const ui::Icon& picture = ui::bandIcon(now.picture);
  drawPicture(canvas, kPictureX, kPictureY, picture, now.known);
  const ui::Font& font = ui::fonts::kFraunces38;  // as the sentence (2026-10-29)
  const int width = ui::textWidth(font, now.temperature);
  const int x =
      std::min(kPictureX + inkCentre(picture) - width / 2, ui::kScreenWidth - kHeaderX - width);
  ui::drawText(canvas, font, x, kNowBaseline, now.temperature);
}

// The row with the large clock: its digits stand on kClockBaseline, their
// tops at the margin.
constexpr int kClockDigitHeight = 65;
constexpr int kClockBaseline = ui::kMargin + kClockDigitHeight;
// Every digit has a cell of the same width, so that nothing moves from
// minute to minute; the colon is raised to the middle of the digits.
constexpr int kClockCell = 53;
constexpr int kClockColonCell = 18;
constexpr int kClockColonRaise = 14;
constexpr int kDateX = 271;
constexpr int kDateStep = 26;  // the weekday above the date
constexpr int kTemperatureGap = 22;

void drawLargeClock(ui::Canvas& canvas, const DrawContext& context) {
  core::LocalTime local;
  const bool valid =
      core::isValidUnixTime(context.now_s) && core::toLocalTime(context.now_s, local);
  char time[8] = "--:--";
  if (valid) std::snprintf(time, sizeof(time), "%02d:%02d", local.hour, local.minute);
  const ui::Font& font = ui::fonts::kFraunces92Clock;
  int x = ui::kMargin;
  for (const char* c = time; *c != '\0'; c++) {
    const bool colon = *c == ':';
    const ui::Glyph& g = ui::findGlyph(font, *c);
    // The first digit starts at the margin: the gap is right of the cell.
    const int cell = colon ? kClockColonCell : kClockCell - 5;
    ui::drawText(canvas, font, x + (cell - g.width) / 2 - g.left,
                 kClockBaseline - (colon ? kClockColonRaise : 0), std::string(1, *c));
    x += colon ? kClockColonCell : kClockCell;
  }

  int end = kDateX;
  if (valid) {
    // "FREITAG" above "27. NOVEMBER".
    const std::string date =
        ui::toUpper(ui::longDate(context.language, local.weekday, local.day, local.month));
    const size_t comma = date.find(", ");
    end = ui::drawTrackedText(canvas, headerFont(), kDateX, kClockBaseline - kDateStep,
                              date.substr(0, comma), kHeaderSpacing) +
          12;
    ui::drawTrackedText(canvas, headerFont(), kDateX, kClockBaseline, date.substr(comma + 2),
                        kHeaderSpacing);
  }
  if (!context.network_connected) {
    ui::drawWifiSymbol(canvas, end, kClockBaseline - kDateStep - kWifiSize + 2, kWifiSize, false);
  }
}

// The picture at the right margin, the temperature left of it, both centred
// on the digits of the clock.
void drawLargeClockWeather(ui::Canvas& canvas, const WeatherNow& now) {
  const int middle = ui::kMargin + kClockDigitHeight / 2;
  const ui::Icon& picture = ui::clockIcon(now.picture);
  const int x = ui::kScreenWidth - ui::kMargin - picture.width;
  drawPicture(canvas, x, middle - picture.height / 2, picture, now.known);
  const ui::Font& font = ui::fonts::kFraunces60Digits;
  const int digit_height = -ui::findGlyph(font, '0').top;
  ui::drawText(canvas, font, x - kTemperatureGap, middle + digit_height / 2, now.temperature,
               Color::kBlack, ui::Align::kRight);
}

}  // namespace

void drawBand(ui::Canvas& canvas, const DrawContext& context, const BandData& data,
              ui::BandDesign design) {
  const bool large = design == ui::BandDesign::kLargeClock;
  const SentenceBox& box = large ? kLargeClockSentence : kClassicSentence;
  const WeatherNow now = weatherNow(context, data);
  if (large) {
    drawLargeClock(canvas, context);
    drawLargeClockWeather(canvas, now);
  } else {
    drawHeaderLine(canvas, context);
    drawClassicWeather(canvas, now);
  }

  const std::vector<Part> parts = sentenceParts(context, data);
  const SentenceLayout layout =
      layoutParts(greetingNow(context, parts.empty()), parts, nullptr, box);
  for (size_t i = 0; i < layout.lines.size(); i++) {
    ui::drawText(canvas, ui::fonts::kFraunces38, kSentenceX,
                 box.baseline + kSentenceStep * static_cast<int>(i), layout.lines[i]);
  }

  canvas.hLine(kHeaderX, kRuleY, ui::kScreenWidth - 2 * kHeaderX, Color::kBlack);
}

void BandView::draw(ui::Canvas& canvas, const DrawContext& context) {
  // Only fresh data goes into the band; old data is left out.
  const auto timeOf = [](int64_t wall_s) {
    core::LocalTime t;
    core::toLocalTime(wall_s, t);
    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d", t.hour, t.minute);
    return std::string(buffer);
  };
  BandData data;
  const weather::Forecast* sentence_forecast = nullptr;
  for (size_t i = 0; i < sources_.size() && i < context.sources.size(); i++) {
    const DataSource& source = *sources_[i].source;
    const SourceStatus& s = context.sources[i];
    if (&source == weather_) {
      if (core::isValidUnixTime(s.last_success_wall_s)) data.as_of = timeOf(s.last_success_wall_s);
      if (s.state == core::DataState::kFresh) {
        data.forecast = &weather_->forecast();
        if (sources_[i].sentence) sentence_forecast = data.forecast;
      }
    }
    // Failed updates (stale data, or none after the grace period).
    const BandName name = source.bandName(context.language);
    if (name.one == nullptr) continue;
    const bool settings = source.problem(context.language).settings;
    const bool waiting_with_problem = s.state == core::DataState::kWaiting && settings;
    if (s.state != core::DataState::kStale && s.state != core::DataState::kNoData &&
        !waiting_with_problem) {
      continue;
    }
    FailedSource failed{name, "", settings};
    if (s.state == core::DataState::kStale && core::isValidUnixTime(s.last_success_wall_s)) {
      failed.as_of = timeOf(s.last_success_wall_s);
    }
    data.failed.push_back(failed);
  }
  if (core::isValidUnixTime(context.now_s)) {
    const BandContext band = bandContext(context, sentence_forecast);
    for (size_t i = 0; i < sources_.size() && i < context.sources.size(); i++) {
      if (sources_[i].sentence && (context.sources[i].state == core::DataState::kFresh ||
                                   sources_[i].source->bandPartStaysRight())) {
        data.parts.push_back(sources_[i].source->bandPart(band));
      }
    }
  }
  drawBand(canvas, context, data, design_);
}

}  // namespace widgets::briefing
