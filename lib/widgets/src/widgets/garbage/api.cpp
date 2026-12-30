#include "widgets/garbage/api.h"

#if defined(ARDUINO)

#include "core/config.h"
#include "core/littlefs_store.h"
#include "core/syslog.h"
#include "ui/text.h"
#include "widgets/calendar/address_test.h"

namespace widgets::garbage {

namespace {
constexpr char kTempPath[] = "/dates.tmp";
}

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

void ApiSource::keep(const std::string& text) {
  core::LittleFsStore store;
  if (!store.write(kTempPath, text) || !store.rename(kTempPath, core::kKeptDatesPath)) {
    core::logWarning("garbage", "cannot keep the dates");
  }
}

std::string ApiSource::kept() {
  core::LittleFsStore store;
  std::string text;
  return store.read(core::kKeptDatesPath, text) ? text : "";
}

Source* deviceSource() {
  static ApiSource api;
  return &api;
}

}  // namespace widgets::garbage

#endif
