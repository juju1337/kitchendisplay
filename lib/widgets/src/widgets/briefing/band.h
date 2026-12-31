#pragma once

// The band at the top of the "Briefing" layout (800 x 205): header line
// with date and time, the sentence (Fraunces, up to three lines) and the
// weather picture with the temperature of now ("8°") on the right, the
// rule below.
//
// With the large clock (ui::BandDesign::kLargeClock) the first row shows the
// clock, the date and the weather next to each other and the sentence runs
// over the full width in two lines. Everything else is the same.
//
// The band always shows the clock; parts whose source has no fresh data are
// left out. A lost connection (after the grace period) is shown with a
// struck-through Wi-Fi symbol after the time and first in the sentence. The
// sentence names the widgets on the screen whose updates fail
// (DataSource::bandName()), then come the parts of the widgets
// (DataSource::bandPart(); see sentence.h); the picture
// shows the weather of the band (see summarize()).

#include <string>
#include <utility>
#include <vector>

#include "ui/canvas.h"
#include "ui/font.h"
#include "ui/i18n.h"
#include "ui/layout.h"
#include "widgets/briefing/sentence.h"
#include "widgets/weather/widget.h"
#include "widgets/widget.h"

namespace widgets::briefing {

// Positions of the Briefing design (design/briefing/werkzeug/briefing.py),
// moved to the margin ui::kMargin (2026-10-25): the header line starts at
// the margin, its capitals begin at the margin from the top.
inline constexpr int kHeaderX = ui::kMargin;
inline constexpr int kHeaderCapHeight = 14;  // Roboto Condensed Bold 20
inline constexpr int kHeaderBaseline = ui::kMargin + kHeaderCapHeight;
inline constexpr int kSentenceX = ui::kMargin - 2;  // Fraunces has a small left bearing
// The weather picture keeps its distance of 150 px from the right margin;
// the sentence ends 32 px left of it.
inline constexpr int kPictureX = ui::kScreenWidth - ui::kMargin - 150;
inline constexpr int kSentenceWidth = kPictureX - 32 - kSentenceX;
inline constexpr int kPictureY = 18;
// "8°": centred under the drawn part of the picture, at most up to the
// right edge of the rule.
inline constexpr int kNowBaseline = 186;
inline constexpr int kRuleY = 204;

// Font of the header line (date and clock; also the heading of the Wi-Fi
// screen), in spaced capitals.
const ui::Font& headerFont();

// The sentence: Fraunces 38 with 44 px between baselines; never a smaller
// size (2026-11-24).
inline constexpr int kSentenceStep = 44;
// The room for the sentence.
struct SentenceBox {
  int width;
  int lines;
  int baseline;  // of the first line
};
inline constexpr SentenceBox kClassicSentence = {kSentenceWidth, 3, 82};
inline constexpr SentenceBox kLargeClockSentence = {ui::kScreenWidth - ui::kMargin - kSentenceX, 2,
                                                    142};
// How full the sentence should be (2026-11-24): the width of the whole
// sentence in Fraunces 38 against the width of all its lines. At least
// half; about two thirds is nice, but only a wish: within the range
// up to kSentenceFillMaxPercent the rank decides, so the parts keep their
// longer forms as long as the band does not look crammed.
inline constexpr int kSentenceFillMinPercent = 50;
inline constexpr int kSentenceFillMaxPercent = 85;

struct SentenceLayout {
  std::vector<std::string> lines;
};

// Fill of a sentence in percent of the three lines of the classic band (its
// width in Fraunces 38).
int sentenceFill(const std::string& sentence);

// The sentence from the greeting and the parts (ordered by rank) in the
// lines of the box (2026-11-24): of all combinations of the forms of the parts (see
// partForms()) that fit and whose fill is in the range
// kSentenceFillMinPercent..kSentenceFillMaxPercent, the one with the longer
// forms of the higher ranks (so the event gets shorter first, then the
// jam, the cancellation, the weather and the notice); if none is in the range, the one
// that reaches half and goes least beyond the range, else (all below half)
// the longest. The order of the
// parts stays. If nothing fits, the greeting is left out; then the terse forms
// (Part::terse) help, first with the greeting again; then a title cut with "…"
// (Part::cut). Only if even that does not fit, the part of the lowest rank is
// left out, and all of it starts again with the others. Without parts the
// greeting stands alone. As a last resort the most
// important part alone is shortened with "…". *text (if given) is set to
// the sentence used.
SentenceLayout layoutParts(const std::string& greeting, const std::vector<Part>& parts,
                           std::string* text = nullptr, const SentenceBox& box = kClassicSentence);

// Data of the band.
struct BandData {
  // The forecast gives the picture (nullptr without fresh data or without a
  // weather widget: a placeholder takes the place of picture and temperature).
  const weather::Forecast* forecast = nullptr;
  std::string as_of;  // time of the last weather data ("" if unknown)
  // The parts of the widgets, in any order (see sentenceParts()).
  std::vector<Part> parts;
  // Sources whose updates have failed for a while (stale or no data).
  std::vector<FailedSource> failed;
};

// What the parts may depend on: the time, the language and whether the
// sentence speaks about tomorrow, from the weather of the sentence (nullptr
// if it is not in the sentence; see weatherPeriod()).
BandContext bandContext(const DrawContext& context, const weather::Forecast* forecast);

// The parts of the sentence: the notice of the band first (no Wi-Fi, or
// failed updates), then the widgets' parts with something to say by rank
// (on a tie in their order). None before the time is known.
std::vector<Part> sentenceParts(const DrawContext& context, const BandData& data);

// The whole sentence before fitting: the greeting and all parts.
std::string bandSentence(const DrawContext& context, const BandData& data);

// Header line of the band: date and time in spaced capitals, the
// struck-through Wi-Fi symbol after the time when offline.
void drawHeaderLine(ui::Canvas& canvas, const DrawContext& context);

// Draws the band (see above) into a canvas of 800 x 205.
void drawBand(ui::Canvas& canvas, const DrawContext& context, const BandData& data,
              ui::BandDesign design = ui::BandDesign::kClassic);

// A source the band reads: its updates are named when they fail, its part
// is in the sentence if `sentence` ("widgets.<id>.band") is on.
struct BandSource {
  const DataSource* source;
  bool sentence;
};

class BandView : public View {
 public:
  // The sources on the screen and those the band reads alone, the weather
  // first (the order of the notice on failed updates); weather (may be
  // nullptr) also gives the picture. Without it only the greeting and the
  // other parts, and a placeholder instead of the picture.
  BandView(const weather::WeatherSource* weather, std::vector<BandSource> sources,
           ui::BandDesign design = ui::BandDesign::kClassic)
      : weather_(weather), sources_(std::move(sources)), design_(design) {}

  std::vector<const DataSource*> sources() const override;
  bool handlesStates() const override { return true; }
  std::string title(ui::Language) const override { return ""; }
  void draw(ui::Canvas& canvas, const DrawContext& context) override;

 private:
  const weather::WeatherSource* weather_;
  std::vector<BandSource> sources_;
  ui::BandDesign design_;
};

}  // namespace widgets::briefing
