#include "widgets/garbage/setup.h"

#if defined(ARDUINO)
#include <ctime>

#include "core/time.h"
#include "widgets/calendar/datetime.h"
#include "widgets/garbage/api.h"

namespace widgets::garbage {

namespace {

// The bins in the calendar at the address "url" or in the file "text".
std::string check(const std::map<std::string, std::string>& args) {
  const int64_t now = static_cast<int64_t>(time(nullptr));
  const int64_t today = calendar::localDay(now);
  const std::string text = core::settingsArgument(args, "text");
  Bins bins;
  // Without the time there is no next date.
  calendar::FetchError error = calendar::FetchError::kNetwork;
  if (core::isValidUnixTime(now)) {
    ApiSource api;
    error = text.empty() ? readCalendar(api, core::settingsArgument(args, "url"), today, bins)
                         : readFile(text, today, bins);
  }
  return checkJson(error, bins, today, !text.empty());
}

}  // namespace

void addSettingsRoutes(std::vector<core::SettingsRoute>& routes) {
  // An address typed in or a file chosen, neither saved yet.
  routes.push_back({"garbage/check",
                    [](const auto& args, std::string& json) {
                      json = check(args);
                      return true;
                    },
                    true});
}

}  // namespace widgets::garbage
#endif
