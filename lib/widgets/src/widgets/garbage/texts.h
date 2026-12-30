#pragma once

// Texts of the garbage collection widget on the display, German and English.

#include <cstdint>
#include <string>
#include <vector>

#include "ui/i18n.h"
#include "widgets/widget.h"

namespace widgets::garbage {

enum class Label {
  kNotSetUp,
  kNoDates,
  kUnreachable,
  kNewAddress,
  kHolidays,  // uncertain dates in the next days
  kToday,
  kTomorrow,
  kSoon,  // section with all later days
};

const char* label(ui::Language language, Label id);

enum class DateStyle {
  kNumbers,  // "Di, 5.1." / "Tue, 5 Jan"
  kShort,    // "Di, 5. Jan." / "Tue, 5 Jan"
  kFull,     // "Dienstag, 5. Januar" / "Tuesday, 5 January"
};
std::string dateText(ui::Language language, int64_t day, DateStyle style);

std::string moreText(ui::Language language, int count);      // "+ 1 weitere"
std::string checkText(ui::Language language, int calendar);  // "Kalender 2 prüfen"
// "Kalender endet am 31.12."; "Kalender 2 endet am 31.12." if only that one ends.
std::string endsText(ui::Language language, int64_t day, int calendar);

// The sentence of the band about the bins emptied tomorrow (or today).
Part sentence(ui::Language language, const std::vector<std::string>& names, bool tomorrow,
              bool maybe);

}  // namespace widgets::garbage
