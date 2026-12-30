#include "widgets/muellabfuhr/widget.h"

#include <algorithm>
#include <utility>

#include "core/syslog.h"
#include "core/time.h"
#include "ui/text.h"
#include "widgets/calendar/datetime.h"
#include "widgets/calendar/timezone.h"
#include "widgets/muellabfuhr/column_view.h"
#include "widgets/muellabfuhr/texts.h"

namespace widgets::muellabfuhr {

namespace {

constexpr char kPath[] = "widgets.muellabfuhr";

// "exclude": a list of words (strings); empty ones are skipped.
std::vector<std::string> readExclude(JsonObjectConst section, core::ConfigIssues& issues) {
  std::vector<std::string> words;
  JsonVariantConst value = section["exclude"];
  if (value.isNull()) return words;
  const std::string path = core::configPath(kPath, "exclude");
  if (!value.is<JsonArrayConst>()) {
    issues.push_back({path, "must be a list of words, e.g. [\"Papier\"]"});
    return words;
  }
  for (JsonVariantConst item : value.as<JsonArrayConst>()) {
    if (!item.is<const char*>()) {
      issues.push_back({path, "every entry must be a word in quotes, others ignored"});
      continue;
    }
    const std::string word = ui::trimmed(item.as<const char*>());
    if (word.empty()) continue;
    if (word.size() > kMaxExcludeLength) {
      issues.push_back({path, "\"" + word + "\" is longer than " +
                                  std::to_string(kMaxExcludeLength) + " bytes, ignored"});
      continue;
    }
    if (words.size() >= kMaxExcludeWords) {
      issues.push_back(
          {path, "at most " + std::to_string(kMaxExcludeWords) + " words, the others are ignored"});
      break;
    }
    words.push_back(ui::toUpper(word));
  }
  return words;
}

// A notice of the AWM ("Achtung: Restmülltonne …", about holidays that may
// move the collection) is no collection.
bool isNotice(const std::string& title) { return ui::toUpper(title).rfind("ACHTUNG", 0) == 0; }

bool excluded(const std::vector<std::string>& words, const std::string& name) {
  if (words.empty()) return false;
  const std::string upper = ui::toUpper(name);
  for (const std::string& word : words) {
    if (upper.find(word) != std::string::npos) return true;
  }
  return false;
}

}  // namespace

Config parseConfig(JsonObjectConst section, core::ConfigIssues& issues) {
  Config c;
  if (section.isNull()) return c;
  core::reportUnknownKeys(section, {"url", "url2", "url3", "url4", "exclude"}, kPath, issues);
  for (const char* key : {"url", "url2", "url3", "url4"}) {
    const std::string url =
        ui::trimmed(core::readString(section, key, "", kMaxUrlBytes, kPath, issues));
    if (!url.empty()) c.urls.push_back(url);
  }
  c.exclude = readExclude(section, issues);
  return c;
}

Bins binsFrom(const calendar::Occurrences& occurrences, const std::vector<std::string>& exclude) {
  Bins bins;
  for (const calendar::Occurrence& o : occurrences) {
    const std::string title = ui::trimmed(std::string(o.summary.data(), o.summary.size()));
    if (title.empty() || isNotice(title)) continue;
    const std::string name = ui::trimmed(title.substr(0, title.find(',')));
    if (name.empty() || excluded(exclude, name)) continue;
    auto it = std::find_if(bins.begin(), bins.end(), [&](const Bin& b) { return b.name == name; });
    if (it == bins.end()) {
      if (bins.size() >= kMaxBins) continue;
      bins.push_back({name, {}});
      it = bins.end() - 1;
    }
    if (it->days.size() < kMaxDaysPerBin) it->days.push_back(o.first_day);
  }
  for (Bin& bin : bins) {
    std::sort(bin.days.begin(), bin.days.end());
    bin.days.erase(std::unique(bin.days.begin(), bin.days.end()), bin.days.end());
  }
  return bins;
}

void mergeBins(Bins& into, Bins&& other) {
  for (Bin& bin : other) {
    auto it =
        std::find_if(into.begin(), into.end(), [&](const Bin& b) { return b.name == bin.name; });
    if (it == into.end()) {
      if (into.size() < kMaxBins) into.push_back(std::move(bin));
      continue;
    }
    it->days.insert(it->days.end(), bin.days.begin(), bin.days.end());
    std::sort(it->days.begin(), it->days.end());
    it->days.erase(std::unique(it->days.begin(), it->days.end()), it->days.end());
    if (it->days.size() > kMaxDaysPerBin) it->days.resize(kMaxDaysPerBin);
  }
}

int64_t nextDay(const Bin& bin, int64_t today) {
  const auto it = std::lower_bound(bin.days.begin(), bin.days.end(), today);
  return it == bin.days.end() ? -1 : *it;
}

WasteSource::WasteSource(Source& api, Config config) : api_(api), config_(std::move(config)) {}

SetupMessage WasteSource::setupMessage(ui::Language language) const {
  return {label(language, Label::kAddressMissing),
          ui::text(language, ui::Text::kSetUpOnSettingsPage)};
}

Problem WasteSource::problem(ui::Language language) const {
  switch (error_) {
    case calendar::FetchError::kAddress:
      return {label(language, Label::kCheckAddress),
              ui::text(language, ui::Text::kCheckOnSettingsPage), true};
    case calendar::FetchError::kNetwork:
    case calendar::FetchError::kTimeout:
      return {label(language, Label::kUnreachable), "", false};
    case calendar::FetchError::kNone:
      break;
  }
  return {};
}

bool WasteSource::fetch(int64_t wall_s) {
  if (!core::isValidUnixTime(wall_s)) return false;
  const int64_t today = calendar::localDay(wall_s);
  const int64_t last_day = today + kWindowDays;
  // Without an address the source is not set up and never asked on the
  // device; the tests ask the stand-in once.
  const size_t count = std::max<size_t>(config_.urls.size(), 1);
  Bins merged;
  size_t usable = 0;
  size_t rejected = 0;
  for (size_t i = 0; i < count; i++) {
    const std::string url = i < config_.urls.size() ? config_.urls[i] : std::string();
    calendar::Parser parser(calendar::deviceToUtc(today * calendar::kSecondsPerDay),
                            calendar::deviceToUtc((last_day + 1) * calendar::kSecondsPerDay));
    const bool fetched = api_.fetchCalendar(url, parser);
    if (fetched) parser.finish();
    // A wrong address (rejected, no iCal file) only leaves that calendar out,
    // e.g. the one of next year that the AWM has not published yet.
    if (parser.notCalendar() || (!fetched && api_.lastError() == calendar::FetchError::kAddress)) {
      rejected++;
      continue;
    }
    // Not reachable or cut off: nothing is taken over, the old data stays.
    if (!fetched || !parser.valid()) {
      error_ = !fetched ? api_.lastError() : calendar::FetchError::kNetwork;
      return false;
    }
    mergeBins(merged, binsFrom(calendar::expandEvents(parser, today, last_day), config_.exclude));
    usable++;
  }
  if (usable == 0) {
    error_ = calendar::FetchError::kAddress;
    return false;
  }
  if (rejected > 0 && !rejected_noted_) {
    core::logWarning("muellabfuhr", "%u of %u calendar addresses rejected or no iCal file",
                     static_cast<unsigned>(rejected), static_cast<unsigned>(count));
  }
  rejected_noted_ = rejected > 0;
  error_ = calendar::FetchError::kNone;
  bins_ = std::move(merged);
  return true;
}

std::unique_ptr<DataSource> createSource(JsonObjectConst section, Source* api,
                                         core::ConfigIssues& issues) {
  Config config = parseConfig(section, issues);
  if (api == nullptr) return nullptr;
  return std::make_unique<WasteSource>(*api, std::move(config));
}

std::unique_ptr<View> createView(const DataSource& source, ui::SizeStep step) {
  (void)step;  // the column stretches
  return std::make_unique<WasteColumnView>(static_cast<const WasteSource&>(source));
}

}  // namespace widgets::muellabfuhr
