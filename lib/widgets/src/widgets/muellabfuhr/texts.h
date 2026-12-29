#pragma once

// Texts (labels) of the garbage collection widget on the display, German and
// English.

#include <cstdint>
#include <string>

#include "ui/i18n.h"

namespace widgets::muellabfuhr {

enum class Label {
  kAddressMissing,  // no calendar address set
  kCheckAddress,    // the server rejected the address or sent no iCal file
  kUnreachable,     // the server could not be reached
  kNoDates,         // the calendar has no coming dates
};

const char* label(ui::Language language, Label id);

// When a bin is emptied, seen from today: "Heute", "Morgen", "Übermorgen",
// "Mittwoch (in 3 Tagen)" up to 6 days ahead, from the same weekday of the
// next week on with the date: "Mittwoch, 06.01.2027 (in 7 Tagen)". today
// and day are local days since 1970.
std::string whenText(ui::Language language, int64_t today, int64_t day);

}  // namespace widgets::muellabfuhr
