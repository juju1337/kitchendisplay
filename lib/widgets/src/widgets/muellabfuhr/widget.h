#pragma once

// The garbage collection widget: when the bins are emptied next. It reads one
// to four iCal files (calendar addresses in the settings, e.g. the
// collection calendar of the AWM Munich, a second one for the yellow bin or
// the next year), merges them and shows the next date of every bin, the
// soonest first. The files cover a whole year and hardly change: they are
// read once a day (after every start).

#include <ArduinoJson.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/config.h"
#include "ui/layout.h"
#include "widgets/calendar/agenda.h"
#include "widgets/calendar/parser.h"
#include "widgets/calendar/widget.h"  // FetchError
#include "widgets/widget.h"

namespace widgets::muellabfuhr {

// Limits.
inline constexpr size_t kMaxUrls = 4;
inline constexpr size_t kMaxUrlBytes = 1024;
inline constexpr size_t kMaxExcludeWords = 10;
inline constexpr size_t kMaxExcludeLength = 32;  // bytes
// Days read ahead: a whole year and more (the AWM files cover one year).
inline constexpr int kWindowDays = 400;
// Most bins (different names) and most dates of one bin that are kept.
inline constexpr size_t kMaxBins = 8;
inline constexpr size_t kMaxDaysPerBin = 120;

// The section "widgets.muellabfuhr" of the configuration.
struct Config {
  std::vector<std::string> urls;     // calendar addresses (url, url2, url3, url4), not empty ones
  std::vector<std::string> exclude;  // upper case words
};

Config parseConfig(JsonObjectConst section, core::ConfigIssues& issues);

// One kind of bin and the days it is emptied (local days since 1970, rising).
struct Bin {
  std::string name;  // "Restmülltonne"
  std::vector<int64_t> days;
};
using Bins = std::vector<Bin>;

// Bins of the events of a calendar: the name is the title up to the first
// comma ("Restmülltonne, Dresdner Str. 68" becomes "Restmülltonne"); notices
// ("Achtung: …", about holidays) and bins with an excluded word are left out.
Bins binsFrom(const calendar::Occurrences& occurrences, const std::vector<std::string>& exclude);

// Adds the bins of other to into (same name: the days are merged).
void mergeBins(Bins& into, Bins&& other);

// The first day of the bin that is not before today, or -1 if there is none.
int64_t nextDay(const Bin& bin, int64_t today);

// Where the calendars come from: their addresses on the device, saved
// files in tests.
class Source {
 public:
  virtual ~Source() = default;
  // Feeds the whole iCal file at url into parser as it arrives (without
  // finish()). False if the request failed.
  virtual bool fetchCalendar(const std::string& url, calendar::Parser& parser) = 0;
  // Why the last fetchCalendar() failed.
  virtual calendar::FetchError lastError() const { return calendar::FetchError::kNetwork; }
};

// Data source: the bins with their dates.
class WasteSource : public DataSource {
 public:
  // api must outlive the source.
  explicit WasteSource(Source& api, Config config = {});

  const char* id() const override { return "muellabfuhr"; }
  const char* logName() const override { return "waste"; }
  SetupMessage setupMessage(ui::Language language) const override;

  bool fetches() const override { return true; }
  // Once a day (the files cover a year), at a second between 2 and 15 like
  // the calendar. Retries from 1 minute on, doubling.
  core::Schedule schedule() const override { return {24 * 60 * 60, 2, 60, 13}; }
  bool isSetUp() const override { return !config_.urls.empty(); }
  bool fetch(int64_t wall_s) override;
  Problem problem(ui::Language language) const override;

  const Bins& bins() const { return bins_; }
  const Config& config() const { return config_; }

 private:
  Source& api_;
  Config config_;
  Bins bins_;
  calendar::FetchError error_ = calendar::FetchError::kNone;
  bool rejected_noted_ = false;  // logged once
};

std::unique_ptr<DataSource> createSource(JsonObjectConst section, Source* api,
                                         core::ConfigIssues& issues);
std::unique_ptr<View> createView(const DataSource& source, ui::SizeStep step);

}  // namespace widgets::muellabfuhr
