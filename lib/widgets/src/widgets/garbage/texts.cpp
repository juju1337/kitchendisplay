#include "widgets/garbage/texts.h"

#include "ui/text.h"
#include "widgets/calendar/datetime.h"

namespace widgets::garbage {

namespace {

bool german(ui::Language language) { return language == ui::Language::kGerman; }

// "5.1." / "5 Jan".
std::string dayAndMonth(ui::Language language, int64_t day) {
  int y = 0, m = 0, d = 0;
  calendar::civilFromDays(day, y, m, d);
  if (german(language)) return std::to_string(d) + "." + std::to_string(m) + ".";
  return std::to_string(d) + " " + std::string(ui::monthName(language, m)).substr(0, 3);
}

}  // namespace

const char* label(ui::Language language, Label id) {
  const bool de = german(language);
  switch (id) {
    case Label::kNotSetUp:
      return de ? "Noch keine Termine" : "No dates yet";
    case Label::kNoDates:
      return de ? "Keine Termine bekannt" : "No dates known";
    case Label::kUnreachable:
      return de ? "Kalender nicht erreichbar" : "Calendar not reachable";
    case Label::kNewAddress:
      return de ? "neuen Kalender eintragen" : "enter the next calendar";
    case Label::kHolidays:
      return de ? "Feiertage: evtl. verschoben" : "Holidays: may be moved";
    case Label::kToday:
      return de ? "Heute" : "Today";
    case Label::kTomorrow:
      return de ? "Morgen" : "Tomorrow";
    case Label::kSoon:
      return de ? "Demnächst" : "Coming up";
  }
  return "";
}

std::string dateText(ui::Language language, int64_t day, DateStyle style) {
  int y = 0, m = 0, d = 0;
  calendar::civilFromDays(day, y, m, d);
  const int weekday = calendar::weekdayFromDays(day);
  if (style == DateStyle::kFull) return ui::longDate(language, weekday, d, m);
  const std::string start = std::string(ui::weekdayShort(language, weekday)) + ", ";
  if (style == DateStyle::kNumbers || !german(language)) return start + dayAndMonth(language, day);
  // "Jan.", but "Mai", "Juni" as they are; "März" has five bytes.
  std::string month = ui::monthName(language, m);
  if (month.size() > 5 || month == "April") month = month.substr(0, 3) + ".";
  return start + std::to_string(d) + ". " + month;
}

std::string moreText(ui::Language language, int count) {
  return "+ " + std::to_string(count) + (german(language) ? " weitere" : " more");
}

std::string checkText(ui::Language language, int calendar) {
  return german(language) ? "Kalender " + std::to_string(calendar) + " prüfen"
                          : "Check calendar " + std::to_string(calendar);
}

std::string endsText(ui::Language language, int64_t day, int calendar) {
  const std::string number = calendar > 0 ? " " + std::to_string(calendar) : "";
  return (german(language) ? "Kalender" + number + " endet am "
                           : "Calendar" + number + " ends on ") +
         dayAndMonth(language, day);
}

Part sentence(ui::Language language, const std::vector<std::string>& names, bool tomorrow,
              bool maybe) {
  Part part;
  part.rank = 35;
  if (names.empty()) return part;
  const bool de = german(language);
  // "die Biotonne und die Papiertonne" needs names that end with "tonne".
  bool bins_only = de, stems_fit = true;
  std::string plain, with_article, stems, commas;
  for (size_t i = 0; i < names.size(); i++) {
    const std::string upper = ui::toUpper(names[i]);
    bins_only = bins_only && upper.size() >= 5 && upper.compare(upper.size() - 5, 5, "TONNE") == 0;
    const std::string joint = i == 0 ? "" : i + 1 < names.size() ? ", " : de ? " und " : " and ";
    plain += joint + names[i];
    with_article += joint + "die " + names[i];
    commas += (i == 0 ? "" : ", ") + names[i];
    // "Bio-, Papier- und Restmülltonne"; not with "Gelbe Tonne" before the end.
    const bool last = i + 1 == names.size();
    const size_t stem = names[i].size() < 5 ? 0 : names[i].size() - 5;
    if (!last && (stem == 0 || names[i][stem - 1] == ' ')) stems_fit = false;
    stems += (i == 0 ? ""
              : last ? "\u00a0und "
                     : ", ") +
             (last ? names[i] : names[i].substr(0, stem) + "-");
  }
  const std::string when = de ? (tomorrow ? "Morgen" : "Heute") : (tomorrow ? "tomorrow" : "today");
  if (de) {
    const std::string probably = maybe ? " voraussichtlich" : "";
    part.text = bins_only ? when + (names.size() == 1 ? " wird" : " werden") + probably + " " +
                                with_article + " geleert."
                          : when + " ist" + probably + " Müllabfuhr: " + plain + ".";
    part.shorter = when + probably + ": " + plain + ".";
    if (bins_only && stems_fit && names.size() > 1)
      part.terse = when + probably + " " + stems + ".";
  } else {
    part.text = (maybe ? "Probably garbage collection " : "Garbage collection ") + when + ": " +
                plain + ".";
    part.shorter = std::string(tomorrow ? "Tomorrow" : "Today") + (maybe ? ", probably: " : ": ") +
                   plain + ".";
    if (names.size() > 1) {
      part.terse = std::string(tomorrow ? "Tomorrow" : "Today") + (maybe ? ", probably: " : ": ") +
                   commas + ".";
    }
  }
  return part;
}

}  // namespace widgets::garbage
