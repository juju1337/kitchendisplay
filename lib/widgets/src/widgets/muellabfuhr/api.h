#pragma once

// The calendar addresses of the widget, requested over HTTPS. The AWM
// addresses carry no secret (street and house number, no key): they are
// ordinary settings.

#include "widgets/muellabfuhr/widget.h"

namespace widgets::muellabfuhr {

// Largest iCal file read (a year of dates is some 50 KB) and longest a fetch
// may take; the main loop waits meanwhile.
inline constexpr size_t kMaxCalendarBytes = 2 * 1024 * 1024;
inline constexpr uint32_t kFetchLimitMs = 60000;

#if defined(ARDUINO)
class ApiSource : public Source {
 public:
  bool fetchCalendar(const std::string& url, calendar::Parser& parser) override;
  calendar::FetchError lastError() const override { return error_; }

 private:
  calendar::FetchError error_ = calendar::FetchError::kNone;
};

// The API of the device, made once.
Source* deviceSource();
#endif

}  // namespace widgets::muellabfuhr
