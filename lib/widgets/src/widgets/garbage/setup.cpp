#include "widgets/garbage/setup.h"

#if defined(ARDUINO)
#include <ctime>

#include "core/time.h"
#include "widgets/calendar/datetime.h"
#include "widgets/garbage/api.h"

namespace widgets::garbage {

void addSettingsRoutes(std::vector<core::SettingsRoute>& routes) {
  // The address typed in (not saved): the bins found in the calendar.
  routes.push_back({"garbage/check",
                    [](const auto& args, std::string& json) {
                      const int64_t now = static_cast<int64_t>(time(nullptr));
                      const int64_t today = calendar::localDay(now);
                      Bins bins;
                      // Without the time there is no next date.
                      calendar::FetchError error = calendar::FetchError::kNetwork;
                      if (core::isValidUnixTime(now)) {
                        ApiSource api;
                        error =
                            readCalendar(api, core::settingsArgument(args, "url"), {}, today, bins);
                      }
                      json = checkJson(error, bins, today);
                      return true;
                    },
                    true});
}

}  // namespace widgets::garbage
#endif
