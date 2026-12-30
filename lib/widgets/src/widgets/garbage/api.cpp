#include "widgets/garbage/api.h"

#if defined(ARDUINO)

#include "ui/text.h"
#include "widgets/calendar/address_test.h"

namespace widgets::garbage {

bool ApiSource::fetchCalendar(const std::string& url, calendar::Parser& parser) {
  const std::string upper = ui::toUpper(url);
  if (upper.rfind("HTTPS://", 0) != 0 && upper.rfind("WEBCAL://", 0) != 0) {
    error_ = calendar::FetchError::kAddress;
    return false;
  }
  calendar::UrlSource source(url);
  const bool ok = source.fetchCalendar(parser);
  error_ = source.lastError();
  return ok;
}

Source* deviceSource() {
  static ApiSource api;
  return &api;
}

}  // namespace widgets::garbage

#endif
