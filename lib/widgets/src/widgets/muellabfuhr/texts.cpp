#include "widgets/muellabfuhr/texts.h"

#include <cstdio>

#include "widgets/calendar/datetime.h"

namespace widgets::muellabfuhr {

// First number of days that gets the full date: the same weekday as today in
// the following week.
inline constexpr int kFullDateFromDays = 7;

const char* label(ui::Language language, Label id) {
  const bool de = language == ui::Language::kGerman;
  switch (id) {
    case Label::kAddressMissing:
      return de ? "Abfuhrkalender fehlt" : "Collection calendar missing";
    case Label::kCheckAddress:
      return de ? "Abfuhrkalender prüfen" : "Check the collection calendar";
    case Label::kUnreachable:
      return de ? "Abfuhrkalender nicht erreichbar" : "Collection calendar not reachable";
    case Label::kNoDates:
      return de ? "Keine Termine bekannt" : "No dates known";
  }
  return "";
}

std::string whenText(ui::Language language, int64_t today, int64_t day) {
  const bool de = language == ui::Language::kGerman;
  const int64_t ahead = day - today;
  if (ahead <= 0) return de ? "Heute" : "Today";
  if (ahead == 1) return de ? "Morgen" : "Tomorrow";
  if (ahead == 2) return de ? "Übermorgen" : "Day after tomorrow";
  std::string out = ui::weekdayName(language, calendar::weekdayFromDays(day));
  if (ahead >= kFullDateFromDays) {
    int year = 0, month = 0, date = 0;
    calendar::civilFromDays(day, year, month, date);
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%02d.%02d.%04d", date, month, year);
    out += ", ";
    out += buffer;
  }
  out += de ? " (in " : " (in ";
  out += std::to_string(ahead);
  out += de ? " Tagen)" : " days)";
  return out;
}

}  // namespace widgets::muellabfuhr
