#include "widgets/garbage/column_view.h"

#include <algorithm>

#include "core/time.h"
#include "ui/elements.h"
#include "ui/fonts.h"
#include "ui/text.h"
#include "widgets/calendar/datetime.h"
#include "widgets/garbage/icons.h"
#include "widgets/garbage/texts.h"
#include "widgets/generated_widgets.h"

namespace widgets::garbage {

namespace {

const ui::Font& kNameFont = ui::fonts::kRobotoCondensedBold20;
// Beside a date in the narrow column.
const ui::Font& kNarrowNameFont = ui::fonts::kRobotoCondensedBold17;
const ui::Font& kDateFont = ui::fonts::kRobotoCondensedMedium15;

constexpr int kTextX = 28;      // after the symbol (20 px)
constexpr int kIconAbove = 17;  // top of the symbol above the baseline of the name
constexpr int kDateGap = 8;     // between a name and its date
constexpr int kBottom = 8;      // free below the last baseline
// Dates read per bin for the room that is left.
constexpr size_t kDatesPerBin = 8;

// Distances between baselines, loose and tight.
struct Spacing {
  int first;  // from the title or notice to the title of the first section
  int row;    // from the title of a section to its first bin
  int step;   // from bin to bin
  int next;   // from the last bin to the title of the next section
  int rule;   // from the dotted line to that title
};
constexpr Spacing kLoose = {32, 26, 28, 33, 21};
constexpr Spacing kTight = {27, 23, 25, 27, 19};

const ui::Icon& iconOf(Kind kind) {
  switch (kind) {
    case Kind::kGeneral:
      return kBinIcon;
    case Kind::kOrganic:
      return kBananaIcon;
    case Kind::kPaper:
      return kPaperIcon;
    case Kind::kPackaging:
      return kRecyclingIcon;
    case Kind::kGlass:
      return kGlassIcon;
    case Kind::kGarden:
      return kLeafIcon;
    case Kind::kOther:
      break;
  }
  return kOtherIcon;
}

bool sooner(const Collection& a, const Collection& b) { return a.date.day < b.date.day; }

// 0 today, 1 tomorrow, 2 later.
int sectionOf(const Collection& c, int64_t today) {
  return static_cast<int>(std::min<int64_t>(c.date.day - today, 2));
}

int lastBaseline(const std::vector<Collection>& list, int64_t today, int top, const Spacing& s) {
  int y = top + s.first + s.row;
  for (size_t i = 1; i < list.size(); i++) {
    const bool same = sectionOf(list[i], today) == sectionOf(list[i - 1], today);
    y += same ? s.step : s.next + s.row;
  }
  return y;
}

// One bin: symbol, name and note (its date) on the right.
void drawBin(ui::Canvas& canvas, const Collection& c, const std::string& note, bool narrow,
             int baseline) {
  int right = canvas.width();
  if (!note.empty()) {
    ui::drawText(canvas, kDateFont, right, baseline, note, ui::Color::kBlack, ui::Align::kRight);
    right -= ui::textWidth(kDateFont, note) + kDateGap;
  }
  ui::drawIcon(canvas, 0, baseline - kIconAbove, iconOf(c.kind));
  const ui::Font& font = narrow && !note.empty() ? kNarrowNameFont : kNameFont;
  ui::drawText(canvas, font, kTextX, baseline, ui::fitTextEllipsis(font, c.name, right - kTextX));
}

}  // namespace

Upcoming upcomingOf(const Bins& bins, int64_t today) {
  Upcoming out;
  for (const Bin& bin : bins) {
    bool first = true;
    for (const Date& date : upcoming(bin, today, kDatesPerBin)) {
      (first ? out.next : out.later).push_back({bin.name, bin.kind, date});
      first = false;
    }
  }
  std::stable_sort(out.next.begin(), out.next.end(), sooner);
  std::stable_sort(out.later.begin(), out.later.end(), sooner);
  return out;
}

std::string GarbageColumnView::title(ui::Language language) const { return name(language); }

void GarbageColumnView::draw(ui::Canvas& canvas, const DrawContext& context) {
  const ui::Language language = context.language;
  const core::DataState state = context.sources.front().state;
  if (state == core::DataState::kNotSetUp) {
    const SetupMessage m = source_.setupMessage(language);
    drawMessage(canvas, language, m.message, m.detail);
    return;
  }
  const bool clock = core::isValidUnixTime(context.now_s);
  const int64_t today = clock ? calendar::localDay(context.now_s) : 0;
  const Bins bins = source_.bins();
  const Upcoming dates = clock ? upcomingOf(bins, today) : Upcoming();

  int64_t last = 0;
  std::string notice, action;
  if (source_.rejected() > 0) {
    notice = checkText(language, source_.rejected());
    action = label(language, Label::kNewAddress);
  } else if (clock && calendarEnds(bins, today, last)) {
    notice = endsText(language, last);
    action = label(language, Label::kNewAddress);
  } else if (state == core::DataState::kNoData || state == core::DataState::kStale) {
    notice = label(language, Label::kUnreachable);
  }
  if (dates.next.empty()) {
    if (!notice.empty()) {
      drawMessage(canvas, language, notice, action);
    } else if (state == core::DataState::kWaiting || !clock) {
      drawMessage(canvas, language, ui::text(language, ui::Text::kLoading), "", false);
    } else {
      drawMessage(canvas, language, label(language, Label::kNoDates), "", false);
    }
    return;
  }

  drawTitle(canvas, language);
  const int width = canvas.width();
  const int lowest = canvas.height() - kBottom;
  int top = ui::kColumnTitleBaseline;
  if (!notice.empty()) {
    // Like the disruptions of the departures. What to do follows in the same
    // line, else in a second one if that takes no bin away.
    const int first = top + ui::kNoticeFirstStep;
    std::vector<std::string> lines = {action.empty() ? notice : notice + " – " + action};
    if (ui::kNoticeTextX + ui::textWidth(ui::fonts::kRobotoCondensedMedium17, lines[0]) > width) {
      lines = {notice};
      if (lastBaseline(dates.next, today, first + ui::kNoticeLineStep, kTight) <= lowest) {
        lines.push_back(action);
      }
    }
    top = ui::drawNoticeLines(canvas, lines, first);
  }

  std::vector<Collection> list = dates.next;
  const Spacing& s = lastBaseline(list, today, top, kLoose) <= lowest ? kLoose : kTight;
  while (list.size() > 1 && lastBaseline(list, today, top, s) > lowest) list.pop_back();
  if (list.size() < dates.next.size()) {
    ui::drawText(canvas, kDateFont, width, ui::kColumnTitleBaseline,
                 moreText(language, static_cast<int>(dates.next.size() - list.size())),
                 ui::Color::kBlack, ui::Align::kRight);
  } else {
    // Room left: the later dates, the soonest first.
    for (const Collection& c : dates.later) {
      std::vector<Collection> with = list;
      with.insert(std::upper_bound(with.begin(), with.end(), c, sooner), c);
      if (lastBaseline(with, today, top, s) > lowest) break;
      list = std::move(with);
    }
  }

  const bool narrow = step_ == ui::SizeStep::kS;
  const DateStyle style = narrow                      ? DateStyle::kNumbers
                          : step_ == ui::SizeStep::kM ? DateStyle::kShort
                                                      : DateStyle::kFull;
  int y = top;
  for (size_t i = 0; i < list.size(); i++) {
    const Collection& c = list[i];
    const int section = sectionOf(c, today);
    if (i == 0 || section != sectionOf(list[i - 1], today)) {
      y += i == 0 ? s.first : s.next;
      if (i > 0 && source_.config().lines) canvas.dottedHLine(0, y - s.rule, width, 2);
      // The day once for all bins of today or tomorrow.
      static constexpr Label kTitles[] = {Label::kToday, Label::kTomorrow, Label::kSoon};
      ui::drawColumnTitle(
          canvas, 0, width, y, label(language, kTitles[section]),
          section < 2 ? dateText(language, c.date.day, narrow ? DateStyle::kShort : style) : "");
      y += s.row;
    } else {
      y += s.step;
    }
    std::string note;
    if (section == 2) {
      note = (c.date.maybe ? label(language, Label::kAbout) : "") +
             dateText(language, c.date.day, style);
    } else if (c.date.maybe) {
      note = label(language, Label::kProbably);
    }
    drawBin(canvas, c, note, narrow, y);
  }
}

}  // namespace widgets::garbage
