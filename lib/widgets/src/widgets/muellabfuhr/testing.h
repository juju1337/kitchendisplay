#pragma once

// What the tests need to know about this widget (included by the tests only,
// not part of the firmware).

#include <cstdio>
#include <string>

#include "core/fetch_checkpoint.h"
#include "core/time.h"
#include "widgets/muellabfuhr/widget.h"

namespace widgets::muellabfuhr::testing {

// Answers with *body instead of the network (for every address).
class Replay : public Source {
 public:
  const std::string* body = nullptr;
  bool fetchCalendar(const std::string& url, calendar::Parser& parser) override {
    (void)url;
    parser.feed(*body);
    core::fetchCheckpoint();  // like the body reader at the last block
    return true;
  }
};

// 3000 events of the next days (some repeating) in 12 different names with
// very long titles.
inline std::string largeResponse(int64_t now_s) {
  const std::string long_text(300, 'W');
  std::string out = "BEGIN:VCALENDAR\r\nVERSION:2.0\r\n";
  for (int i = 0; i < 3000; i++) {
    core::LocalTime t;
    core::toLocalTime(now_s + (i % 200) * 86400, t);
    char start[16];
    std::snprintf(start, sizeof(start), "%04d%02d%02d", t.year, t.month, t.day);
    out += "BEGIN:VEVENT\r\nUID:" + std::to_string(i) + "\r\nDTSTART;VALUE=DATE:" + start + "\r\n";
    if (i % 7 == 0) out += "RRULE:FREQ=WEEKLY;INTERVAL=2;COUNT=200\r\n";
    out += "SUMMARY:Tonne " + std::to_string(i % 12) + " " + long_text + ", " + long_text +
           "\r\nEND:VEVENT\r\n";
  }
  return out + "END:VCALENDAR\r\n";
}

// For test_widget_settings: reads the section and puts the value kept for a
// field of widget.json into out (lists: their length); false for a field not
// listed here.
inline bool readSetting(JsonObjectConst section, const std::string& key, JsonVariant out,
                        core::ConfigIssues& issues) {
  const Config c = parseConfig(section, issues);
  // Only filled addresses are kept; the test sets one at a time.
  if (key == "url" || key == "url2" || key == "url3" || key == "url4") {
    return out.set(c.urls.empty() ? std::string() : c.urls[0]);
  }
  if (key == "exclude") return out.set(c.exclude.size());
  return key.empty();
}

}  // namespace widgets::muellabfuhr::testing
