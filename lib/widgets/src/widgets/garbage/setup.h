#pragma once

// Help for setting up the widget on the settings page: "Kalender prüfen".

#if defined(ARDUINO)
#include <vector>

#include "core/settings_server.h"

namespace widgets::garbage {

void addSettingsRoutes(std::vector<core::SettingsRoute>& routes);

}  // namespace widgets::garbage
#endif
