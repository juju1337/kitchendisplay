#pragma once

// The garbage collection widget: when which bin is emptied next. The dates
// come from up to two collection calendars (e.g. of the AWM Munich: one file
// per year), each an iCal address or a file uploaded on the settings page,
// and from bins entered by hand (a date and every how many weeks). Based on the widget by juju1337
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
inline constexpr size_t kMaxCalendars = 2;
inline constexpr size_t kMaxUrlBytes = 1024;
inline constexpr size_t kMaxOwnBins = 6;
inline constexpr size_t kMaxNameBytes = 32;
inline constexpr int kMaxWeeks = 8;
inline constexpr size_t kMaxBins = 12;  // of one calendar
// Days read ahead: a year and more. The days before today show how often a
// bin is emptied (see calendarEnds()).
inline constexpr int kDaysAhead = 400;
inline constexpr int kDaysBack = 60;
// Collections read from one calendar.
inline constexpr size_t kMaxCollections = 600;
// Dates of a link older than this are doubtful: the weekly update has failed
// for a week.
inline constexpr int kOldDays = 14;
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
  std::array<std::string, kMaxCalendars> urls;  // url, url2; "" = none
  std::array<Bins, kMaxCalendars> files;        // file, file2: instead of the address
  std::vector<std::string> exclude;             // upper case words
  Bins own;
  bool lines = true;  // dotted lines between the sections
};

Config parseConfig(JsonObjectConst section, core::ConfigIssues& issues);

// Bins of the events of a calendar. The name is the title up to the first
// comma ("Restmülltonne, Musterstr. 1" becomes "Restmülltonne") without a
// leading "Leerung", "Abfuhr" or "Abholung".
Bins binsFrom(const calendar::Occurrences& occurrences);

// Bins as text: [{"name": "Biotonne", "dates": "20270113 20270127?"}], "?" for
// an uncertain date. For uploaded files (in the configuration) and the dates
// kept from the links.
void writeBins(JsonArray target, const Bins& bins);
Bins readBins(JsonArrayConst list);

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
  // The dates of the links over a restart.
  virtual void keep(const std::string&) {}
  virtual std::string kept() { return ""; }
};

// Reads the calendar at url; bins only changes if it worked.
calendar::FetchError readCalendar(Source& api, const std::string& url, int64_t today, Bins& bins);
// The same for the text of an uploaded file.
calendar::FetchError readFile(const std::string& text, int64_t today, Bins& bins);

// Answer of the settings page's "Kalender prüfen" and "Datei hochladen": the
// bins with their next date and, for a file, all dates for the configuration.
std::string checkJson(calendar::FetchError error, const Bins& bins, int64_t today, bool file);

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
  bool fetches() const override { return hasAddress() || !isSetUp(); }
  bool isSetUp() const override;
  bool fetch(int64_t wall_s) override;
  int64_t graceMs() const override { return int64_t{60} * 60 * 1000; }

  // All bins: those of the calendars (same name merged), then the own ones.
  Bins bins() const;
  // The first link (1, 2) that leads to no calendar, 0 if none. While there
  // are dates from before only once they are old.
  int rejected(int64_t today) const;
  // Whether the calendars end soon: all of them (calendar = 0), or one (1, 2)
  // whose bins no other calendar goes on with.
  bool ends(int64_t today, int64_t& last, int& calendar) const;
  // Whether a calendar (not only own bins) is entered.
  bool hasCalendar() const;
  // Whether a link was never read or its dates are old.
  bool missing(int64_t today) const;
  const Config& config() const { return config_; }

 private:
  static constexpr uint32_t kWeekS = 7 * 24 * 60 * 60;
  bool hasAddress() const;

  // What was read from a link.
  struct Loaded {
    Bins bins;
    int64_t day = 0;  // of the last success
    bool refused = false;
  };
  void restore();
  void keep();
  bool isOld(const Loaded& l, int64_t today) const;
  Source& api_;
  Config config_;
  // Never read, or old dates that are still shown.
  bool isLacking(const Loaded& l, int64_t today) const { return l.day == 0 || isOld(l, today); }
  std::array<Loaded, kMaxCalendars> loaded_;
};

std::unique_ptr<DataSource> createSource(JsonObjectConst section, Source* api,
                                         core::ConfigIssues& issues);
std::unique_ptr<View> createView(const DataSource& source, ui::SizeStep step);

}  // namespace widgets::garbage
