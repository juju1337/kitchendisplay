#pragma once

// The collection calendars of the widget over HTTPS. Their addresses name
// the street and the house number: they are never logged.

#include "widgets/garbage/widget.h"

namespace widgets::garbage {

#if defined(ARDUINO)
class ApiSource : public Source {
 public:
  bool fetchCalendar(const std::string& url, calendar::Parser& parser) override;
  calendar::FetchError lastError() const override { return error_; }
  void keep(const std::string& text) override;
  std::string kept() override;

 private:
  calendar::FetchError error_ = calendar::FetchError::kNone;
};

// The API of the device, made once.
Source* deviceSource();
#endif

}  // namespace widgets::garbage
