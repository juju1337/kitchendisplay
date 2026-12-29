#include "widgets/muellabfuhr/api.h"

#if defined(ARDUINO)

#include <Arduino.h>

#include "core/http.h"
#include "core/secrets.h"
#include "core/syslog.h"

namespace widgets::muellabfuhr {

bool ApiSource::fetchCalendar(const std::string& url, calendar::Parser& parser) {
  error_ = calendar::FetchError::kNone;
  // Only HTTPS (webcal:// is read as https://), like every service on the
  // internet.
  if (url.rfind("https://", 0) != 0 && url.rfind("webcal://", 0) != 0) {
    error_ = calendar::FetchError::kAddress;
    return false;
  }
  core::HttpResult result;
  const uint32_t start = millis();
  bool late = false;
  const bool ok = core::fetchStream(
      core::secretUrl(url),
      [&](const char* data, size_t length) {
        if (millis() - start > kFetchLimitMs) {
          late = true;
          return false;
        }
        parser.feed(data, length);
        // No iCal file (e.g. an HTML page): stop at once.
        return !parser.notCalendar();
      },
      kMaxCalendarBytes, &result);
  error_ = ok     ? calendar::FetchError::kNone
           : late ? calendar::FetchError::kTimeout
                  : calendar::errorForStatus(result.status);
  if (!ok) {
    // Never the address: it names the street.
    Serial.printf("Waste: request failed (%s)\n", parser.notCalendar() ? "no iCal file"
                                                  : late               ? "time limit"
                                                  : error_ == calendar::FetchError::kAddress
                                                      ? "address rejected"
                                                      : "network");
    if (parser.notCalendar()) core::noteFetchProblem("no iCal file (address wrong?)");
    if (late) {
      core::noteFetchProblem("took longer than %u s", static_cast<unsigned>(kFetchLimitMs / 1000));
    }
  }
  return ok;
}

Source* deviceSource() {
  static ApiSource api;
  return &api;
}

}  // namespace widgets::muellabfuhr

#endif
