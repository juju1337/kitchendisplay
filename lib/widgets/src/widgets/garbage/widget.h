#pragma once

// The garbage collection widget: when which bin is emptied next. The dates
// come from up to two collection calendars (iCal addresses, e.g. of the AWM
// Munich: one file per year) and from bins entered by hand (a date and every
// how many weeks). Based on the widget by juju1337
// (https://github.com/juju1337/kitchendisplay).
//
// Rank in the band's sentence: 35 (after the traffic jam, before the event).

#include <ArduinoJson.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/config.h"
#include "ui/layout.h"
#include "widgets/calendar/agenda.h"
#include "widgets/calendar/parser.h"
#include "widgets/calendar/widget.h"  // FetchError
#include "widgets/widget.h"

namespace widgets::garbage {

// Limits.
inline constexpr size_t kMaxUrls = 2;
inline constexpr size_t kMaxUrlBytes = 1024;
inline constexpr size_t kMaxOwnBins = 6;
inline constexpr size_t kMaxNameBytes = 32;
inline constexpr int kMaxWeeks = 8;
inline constexpr size_t kMaxBins = 12;  // of one calendar
// Days read ahead: a year and more. The days before today show how often a
// bin is emptied (see calendarEnds()).
inline constexpr int kDaysAhead = 400;
inline constexpr int kDaysBack = 60;
// The hint that a calendar ends comes this many days before.
inline constexpr int kEndHintDays = 14;
// Until this hour the sentence of the band speaks of today's collection.
inline constexpr int kTodayUntilHour = 9;

enum class Kind : uint8_t { kGeneral, kOrganic, kPaper, kPackaging, kGlass, kGarden, kOther };

// The kind of a bin by the words in its name, German and English; there is
// no standard for the names. kOther if none is known.
Kind kindOf(const std::string& name);

// Local days since 1970. maybe: the operator says that the collection may
// be moved ("Achtung: …" of the AWM around Christmas).
struct Date {
  int64_t day = 0;
  bool maybe = false;
};

struct Bin {
  std::string name;
  Kind kind = Kind::kOther;
  std::vector<Date> dates;  // rising; of a bin entered by hand one collection
  int weeks = 0;            // entered by hand: every so many weeks
};
using Bins = std::vector<Bin>;

// The section "widgets.garbage" of the configuration.
struct Config {
  std::array<std::string, kMaxUrls> urls;  // url, url2; "" = none
  std::vector<std::string> exclude;        // upper case words
  Bins own;
  bool lines = false;  // dotted lines between the sections
};

Config parseConfig(JsonObjectConst section, core::ConfigIssues& issues);

// Bins of the events of a calendar. The name is the title up to the first
// comma ("Restmülltonne, Musterstr. 1" becomes "Restmülltonne") without a
// leading "Leerung", "Abfuhr" or "Abholung".
Bins binsFrom(const calendar::Occurrences& occurrences, const std::vector<std::string>& exclude);

// Up to count dates of the bin from today on.
std::vector<Date> upcoming(const Bin& bin, int64_t today, size_t count);

// Whether the dates of all regularly emptied bins of the calendars end within
// kEndHintDays: the calendar of the next year is missing. (One bin alone may
// end earlier, e.g. garden waste in November.) last: the last date.
bool calendarEnds(const Bins& bins, int64_t today, int64_t& last);

// Where the calendars come from: their addresses on the device, saved files
// in tests.
class Source {
 public:
  virtual ~Source() = default;
  // Feeds the whole iCal file at url into parser (without finish()). False
  // if the request failed.
  virtual bool fetchCalendar(const std::string& url, calendar::Parser& parser) = 0;
  virtual calendar::FetchError lastError() const { return calendar::FetchError::kNetwork; }
};

// Reads the calendar at url; bins only changes if it worked.
calendar::FetchError readCalendar(Source& api, const std::string& url,
                                  const std::vector<std::string>& exclude, int64_t today,
                                  Bins& bins);

// Answer of "Kalender prüfen" on the settings page.
std::string checkJson(calendar::FetchError error, const Bins& bins, int64_t today);

class GarbageSource : public DataSource {
 public:
  // api must outlive the source.
  explicit GarbageSource(Source& api, Config config = {});

  const char* id() const override { return "garbage"; }
  SetupMessage setupMessage(ui::Language language) const override;
  Part bandPart(const BandContext& context) const override;

  bool bandPartStaysRight() const override { return true; }

  // Once a week at a random time of the week (a calendar covers a year);
  // retries after 1, 2, 4 ... minutes, then every hour.
  core::Schedule schedule() const override {
    core::Schedule s{kWeekS, 2, 60, kWeekS - 60};
    s.retry_max_s = 60 * 60;
    return s;
  }
  bool fetches() const override { return config_.own.empty() || hasAddress(); }
  bool isSetUp() const override { return !config_.own.empty() || hasAddress(); }
  bool fetch(int64_t wall_s) override;
  // The dates known stay right while the server cannot be reached.
  int64_t graceMs(bool has_data) const override {
    return has_data ? int64_t{7} * 24 * 3600 * 1000 : int64_t{3600} * 1000;
  }

  // All bins: those of the calendars (same name merged), then the own ones.
  Bins bins() const;
  // The first calendar (1, 2) whose address is wrong, 0 if none.
  int rejected() const;
  const Config& config() const { return config_; }

 private:
  static constexpr uint32_t kWeekS = 7 * 24 * 60 * 60;
  bool hasAddress() const;

  struct Loaded {
    Bins bins;
    bool rejected = false;
  };
  Source& api_;
  Config config_;
  std::array<Loaded, kMaxUrls> loaded_;
};

std::unique_ptr<DataSource> createSource(JsonObjectConst section, Source* api,
                                         core::ConfigIssues& issues);
std::unique_ptr<View> createView(const DataSource& source, ui::SizeStep step);

}  // namespace widgets::garbage
