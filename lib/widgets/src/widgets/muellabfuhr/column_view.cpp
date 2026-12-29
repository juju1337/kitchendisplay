#include "widgets/muellabfuhr/column_view.h"

#include <algorithm>

#include "core/time.h"
#include "ui/elements.h"
#include "ui/fonts.h"
#include "ui/text.h"
#include "widgets/generated_widgets.h"
#include "widgets/muellabfuhr/icons.h"
#include "widgets/muellabfuhr/texts.h"

namespace widgets::muellabfuhr {

namespace {

const ui::Font& kNameFont = ui::fonts::kRobotoCondensedBold20;
const ui::Font& kWhenFont = ui::fonts::kRobotoCondensedMedium15;

// Baseline of the first name below the title, and the lines of a row.
constexpr int kFirstBaseline = 62;
constexpr int kWhenOffset = 19;  // baseline of the date below the name's
constexpr int kWhenLine = 16;    // second line of a long date
constexpr int kIconWidth = 20;   // symbol of the bin before its name
constexpr int kIconGap = 6;
constexpr int kIconAbove = 17;  // top of the symbol above the baseline of the name
constexpr int kNextRow = 28;    // from the last line of a row to the next name's baseline
constexpr int kBottomMargin = 4;

// The date in one line, or in two if it is too wide: "Donnerstag, 16.12.2027"
// and "(in 10 Tagen)".
std::vector<std::string> whenLines(const std::string& text, int width) {
  if (ui::textWidth(kWhenFont, text) <= width) return {text};
  const size_t cut = text.rfind(" (");
  if (cut == std::string::npos) return {ui::fitTextEllipsis(kWhenFont, text, width)};
  return {ui::fitTextEllipsis(kWhenFont, text.substr(0, cut), width), text.substr(cut + 1)};
}

}  // namespace

std::vector<Row> rowsFor(const Bins& bins, int64_t today) {
  std::vector<Row> rows;
  for (const Bin& bin : bins) {
    const int64_t day = nextDay(bin, today);
    if (day >= 0) rows.push_back({bin.name, day});
  }
  std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
    return a.day != b.day ? a.day < b.day : a.name < b.name;
  });
  return rows;
}

const ui::Icon& iconFor(const std::string& name) {
  const std::string upper = ui::toUpper(name);
  const auto has = [&](const char* part) { return upper.find(part) != std::string::npos; };
  if (has("GELB") || has("WERTSTOFF") || has("VERPACK")) return kRecyclingIcon;
  if (has("BIO")) return kBananaIcon;
  if (has("PAPIER")) return kPaperIcon;
  return kBinIcon;
}

std::string WasteColumnView::title(ui::Language language) const { return name(language); }

void WasteColumnView::draw(ui::Canvas& canvas, const DrawContext& context) {
  ui::drawColumnTitle(canvas, 0, canvas.width(), ui::kColumnTitleBaseline, title(context.language),
                      context.note, nullptr, context.note_alert);
  const int width = canvas.width();
  const int64_t today =
      core::isValidUnixTime(context.now_s) ? calendar::localDay(context.now_s) : 0;
  const std::vector<Row> rows = rowsFor(source_.bins(), today);
  if (rows.empty()) {
    ui::drawText(canvas, kNameFont, 0, kFirstBaseline, label(context.language, Label::kNoDates));
    return;
  }
  int baseline = kFirstBaseline;
  for (const Row& row : rows) {
    const std::vector<std::string> lines =
        whenLines(whenText(context.language, today, row.day), width);
    const int last = baseline + kWhenOffset + kWhenLine * (static_cast<int>(lines.size()) - 1);
    if (last + kBottomMargin > canvas.height()) break;  // the rest does not fit
    ui::drawIcon(canvas, 0, baseline - kIconAbove, iconFor(row.name));
    const int text_x = kIconWidth + kIconGap;
    ui::drawText(canvas, kNameFont, text_x, baseline,
                 ui::fitTextEllipsis(kNameFont, row.name, width - text_x));
    for (size_t i = 0; i < lines.size(); i++) {
      ui::drawText(canvas, kWhenFont, 0, baseline + kWhenOffset + kWhenLine * static_cast<int>(i),
                   lines[i]);
    }
    baseline = last + kNextRow;
  }
}

}  // namespace widgets::muellabfuhr
