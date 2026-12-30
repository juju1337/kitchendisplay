#include "widgets/garbage/widget.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "core/time.h"
#include "ui/text.h"
#include "widgets/calendar/datetime.h"
#include "widgets/calendar/timezone.h"
#include "widgets/garbage/column_view.h"
#include "widgets/garbage/texts.h"

namespace widgets::garbage {

namespace {

constexpr char kPath[] = "widgets.garbage";
constexpr const char* kKindNames[] = {"general", "organic", "paper", "packaging",
                                      "glass",   "garden",  "other"};
constexpr const char* kUrlKeys[] = {"url", "url2"};

// "2027-01-14"; false if it is no date.
bool readDay(const char* text, int64_t& day) {
  int y = 0, m = 0, d = 0;
  char end = 0;
  if (std::sscanf(text, "%4d-%2d-%2d%c", &y, &m, &d, &end) != 3 || y < 2020 || y > 2100) {
    return false;
  }
  day = calendar::daysFromCivil(y, m, d);
  int y2 = 0, m2 = 0, d2 = 0;
  calendar::civilFromDays(day, y2, m2, d2);
  return y == y2 && m == m2 && d == d2;
}

Bins readOwn(JsonObjectConst section, core::ConfigIssues& issues) {
  Bins own;
  JsonVariantConst value = section["bins"];
  if (value.isNull()) return own;
  const std::string path = core::configPath(kPath, "bins");
  if (!value.is<JsonArrayConst>()) {
    issues.push_back({path, "must be a list"});
    return own;
  }
  for (JsonVariantConst item : value.as<JsonArrayConst>()) {
    Bin bin;
    bin.name = ui::trimmed(item["name"] | "");
    const std::string kind = item["kind"] | "other";
    const auto k = std::find(std::begin(kKindNames), std::end(kKindNames), kind);
    bin.weeks = item["weeks"] | 1;
    Date first;
    if (bin.name.empty() || bin.name.size() > kMaxNameBytes || k == std::end(kKindNames) ||
        bin.weeks < 1 || bin.weeks > kMaxWeeks || !readDay(item["date"] | "", first.day)) {
      issues.push_back(
          {path,
           "an entry needs name, kind (general, organic, paper, packaging, glass, garden, other), "
           "date (\"2027-01-14\") and weeks (1 to 8), ignored"});
      continue;
    }
    if (own.size() >= kMaxOwnBins) {
      issues.push_back({path, "at most " + std::to_string(kMaxOwnBins) + ", others ignored"});
      break;
    }
    bin.kind = static_cast<Kind>(k - std::begin(kKindNames));
    bin.dates.push_back(first);
    own.push_back(std::move(bin));
  }
  return own;
}

// Sorted, every day once; a certain date wins over an uncertain one.
void tidy(std::vector<Date>& dates) {
  std::sort(dates.begin(), dates.end(), [](const Date& a, const Date& b) {
    return a.day != b.day ? a.day < b.day : a.maybe < b.maybe;
  });
  dates.erase(std::unique(dates.begin(), dates.end(),
                          [](const Date& a, const Date& b) { return a.day == b.day; }),
              dates.end());
}

Bin* find(Bins& bins, const std::string& name) {
  const auto it =
      std::find_if(bins.begin(), bins.end(), [&](const Bin& b) { return b.name == name; });
  return it == bins.end() ? nullptr : &*it;
}

// "Leerung Gelbe Tonne", "Abfuhr: Restmüll": without the first word.
std::string withoutLead(const std::string& title) {
  const std::string upper = ui::toUpper(title);
  for (const char* lead : {"LEERUNG", "ABFUHR", "ABHOLUNG"}) {
    const size_t n = std::char_traits<char>::length(lead);
    if (upper.rfind(lead, 0) != 0 || title.size() <= n + 1) continue;
    if (title[n] == ' ' || title[n] == ':') return ui::trimmed(title.substr(n + 1));
  }
  return title;
}

}  // namespace

Kind kindOf(const std::string& name) {
  const std::string upper = ui::toUpper(name);
  static constexpr struct {
    const char* word;
    Kind kind;
  } kWords[] = {
      // Names first, then colours: those differ from place to place.
      {"REST", Kind::kGeneral},     {"HAUSM", Kind::kGeneral},      {"GENERAL", Kind::kGeneral},
      {"RESIDUAL", Kind::kGeneral}, {"REFUSE", Kind::kGeneral},     {"BIO", Kind::kOrganic},
      {"ORGANIC", Kind::kOrganic},  {"FOOD", Kind::kOrganic},       {"KOMPOST", Kind::kOrganic},
      {"PAPIER", Kind::kPaper},     {"PAPPE", Kind::kPaper},        {"PAPER", Kind::kPaper},
      {"CARDBOARD", Kind::kPaper},  {"VERPACK", Kind::kPackaging},  {"LVP", Kind::kPackaging},
      {"PACKAG", Kind::kPackaging}, {"RECYCL", Kind::kPackaging},   {"WERTSTOFF", Kind::kPackaging},
      {"GLAS", Kind::kGlass},       {"GRÜNSCHNITT", Kind::kGarden}, {"GRÜNGUT", Kind::kGarden},
      {"GRÜNABF", Kind::kGarden},   {"GARTEN", Kind::kGarden},      {"GARDEN", Kind::kGarden},
      {"LAUB", Kind::kGarden},      {"GELB", Kind::kPackaging},     {"BRAUN", Kind::kOrganic},
      {"BLAU", Kind::kPaper},       {"GRAU", Kind::kGeneral},       {"SCHWARZ", Kind::kGeneral},
  };
  for (const auto& w : kWords) {
    if (upper.find(w.word) != std::string::npos) return w.kind;
  }
  return Kind::kOther;
}

Config parseConfig(JsonObjectConst section, core::ConfigIssues& issues) {
  Config c;
  if (section.isNull()) return c;
  core::reportUnknownKeys(section, {"url", "url2", "bins", "exclude", "lines", "band"}, kPath,
                          issues);
  for (size_t i = 0; i < kMaxUrls; i++) {
    c.urls[i] =
        ui::trimmed(core::readString(section, kUrlKeys[i], "", kMaxUrlBytes, kPath, issues));
  }
  c.exclude = calendar::readExclude(section, kPath, issues);
  c.own = readOwn(section, issues);
  c.lines = core::readBool(section, "lines", false, kPath, issues);
  return c;
}

Bins binsFrom(const calendar::Occurrences& occurrences, const std::vector<std::string>& exclude) {
  Bins bins;
  for (const calendar::Occurrence& o : occurrences) {
    std::string title = ui::trimmed(std::string(o.summary.data(), o.summary.size()));
    static constexpr char kNotice[] = "ACHTUNG:";
    const bool maybe = ui::toUpper(title).rfind(kNotice, 0) == 0;
    if (maybe) title = ui::trimmed(title.substr(sizeof(kNotice) - 1));
    const std::string name = ui::trimmed(withoutLead(title.substr(0, title.find(','))));
    if (name.empty() || calendar::excluded(exclude, name)) continue;
    Bin* bin = find(bins, name);
    if (bin == nullptr) {
      if (bins.size() >= kMaxBins) continue;
      bins.push_back({name, kindOf(name), {}, 0});
      bin = &bins.back();
    }
    bin->dates.push_back({o.first_day, maybe});
  }
  for (Bin& bin : bins) tidy(bin.dates);
  return bins;
}

std::vector<Date> upcoming(const Bin& bin, int64_t today, size_t count) {
  std::vector<Date> out;
  if (bin.weeks > 0 && !bin.dates.empty()) {
    const int64_t step = 7 * bin.weeks;
    int64_t day = bin.dates[0].day;
    if (day < today) day += (today - day + step - 1) / step * step;
    for (; out.size() < count; day += step) out.push_back({day, false});
    return out;
  }
  for (const Date& d : bin.dates) {
    if (d.day >= today && out.size() < count) out.push_back(d);
  }
  return out;
}

bool calendarEnds(const Bins& bins, int64_t today, int64_t& last) {
  last = 0;
  for (const Bin& bin : bins) {
    // Fewer dates: no regular collection (e.g. Christmas trees).
    if (bin.weeks == 0 && bin.dates.size() >= 3) last = std::max(last, bin.dates.back().day);
  }
  return last > 0 && last <= today + kEndHintDays;
}

calendar::FetchError readCalendar(Source& api, const std::string& url,
                                  const std::vector<std::string>& exclude, int64_t today,
                                  Bins& bins) {
  const int64_t first = today - kDaysBack, last = today + kDaysAhead;
  calendar::Parser parser(calendar::deviceToUtc(first * calendar::kSecondsPerDay),
                          calendar::deviceToUtc((last + 1) * calendar::kSecondsPerDay));
  const bool fetched = api.fetchCalendar(url, parser);
  if (parser.notCalendar()) return calendar::FetchError::kAddress;
  if (!fetched) return api.lastError();
  parser.finish();
  if (!parser.valid()) return calendar::FetchError::kNetwork;  // cut off
  bins = binsFrom(calendar::expandEvents(parser, first, last), exclude);
  return calendar::FetchError::kNone;
}

std::string checkJson(calendar::FetchError error, const Bins& bins, int64_t today) {
  JsonDocument doc;
  doc["ok"] = error == calendar::FetchError::kNone;
  if (error != calendar::FetchError::kNone) {
    doc["error"] = error == calendar::FetchError::kAddress ? "address" : "network";
  } else {
    const auto iso = [](int64_t day) {
      int y = 0, m = 0, d = 0;
      calendar::civilFromDays(day, y, m, d);
      char text[16];
      std::snprintf(text, sizeof(text), "%04d-%02d-%02d", y, m, d);
      return std::string(text);
    };
    int64_t last = 0;
    JsonArray list = doc["bins"].to<JsonArray>();
    for (const Bin& bin : bins) {
      const std::vector<Date> next = upcoming(bin, today, 1);
      if (next.empty()) continue;
      JsonObject item = list.add<JsonObject>();
      item["name"] = bin.name;
      item["next"] = iso(next[0].day);
      last = std::max(last, bin.dates.back().day);
    }
    if (last > 0) doc["last"] = iso(last);
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}

GarbageSource::GarbageSource(Source& api, Config config) : api_(api), config_(std::move(config)) {}

bool GarbageSource::hasAddress() const {
  return std::any_of(config_.urls.begin(), config_.urls.end(),
                     [](const std::string& url) { return !url.empty(); });
}

SetupMessage GarbageSource::setupMessage(ui::Language language) const {
  return {label(language, Label::kNotSetUp), ui::text(language, ui::Text::kSetUpOnSettingsPage)};
}

Part GarbageSource::bandPart(const BandContext& context) const {
  core::LocalTime t;
  if (!core::toLocalTime(context.now_s, t)) return {};
  if (!context.tomorrow && t.hour >= kTodayUntilHour) return {};
  const int64_t today = calendar::localDay(context.now_s);
  const int64_t day = context.tomorrow ? today + 1 : today;
  std::vector<std::string> names;
  bool maybe = false;
  for (const Bin& bin : bins()) {
    const std::vector<Date> next = upcoming(bin, day, 1);
    if (next.empty() || next[0].day != day) continue;
    names.push_back(bin.name);
    maybe = maybe || next[0].maybe;
  }
  return sentence(context.language, names, context.tomorrow, maybe);
}

bool GarbageSource::fetch(int64_t wall_s) {
  if (!core::isValidUnixTime(wall_s)) return false;
  const int64_t today = calendar::localDay(wall_s);
  // Taken over at the end: checkpoints draw the old data meanwhile.
  std::array<Loaded, kMaxUrls> loaded = loaded_;
  bool any = false, unreachable = false;
  for (size_t i = 0; i < kMaxUrls; i++) {
    // Without an address the source is not asked on the device; the tests ask
    // the stand-in once.
    if (config_.urls[i].empty() && (i > 0 || hasAddress())) continue;
    const calendar::FetchError error =
        readCalendar(api_, config_.urls[i], config_.exclude, today, loaded[i].bins);
    // With data from before, a refusal may pass: nothing is said for now.
    const bool refused = error == calendar::FetchError::kAddress;
    loaded[i].rejected = refused && loaded[i].bins.empty();
    any = any || error == calendar::FetchError::kNone;
    unreachable = unreachable || (error != calendar::FetchError::kNone && !refused);
  }
  loaded_ = std::move(loaded);
  return any && !unreachable;
}

Bins GarbageSource::bins() const {
  Bins all;
  for (const Loaded& l : loaded_) {
    for (const Bin& bin : l.bins) {
      if (Bin* known = find(all, bin.name)) {
        known->dates.insert(known->dates.end(), bin.dates.begin(), bin.dates.end());
        tidy(known->dates);
      } else {
        all.push_back(bin);
      }
    }
  }
  all.insert(all.end(), config_.own.begin(), config_.own.end());
  return all;
}

int GarbageSource::rejected() const {
  for (size_t i = 0; i < kMaxUrls; i++) {
    if (loaded_[i].rejected) return static_cast<int>(i) + 1;
  }
  return 0;
}

std::unique_ptr<DataSource> createSource(JsonObjectConst section, Source* api,
                                         core::ConfigIssues& issues) {
  Config config = parseConfig(section, issues);
  if (api == nullptr) return nullptr;
  return std::make_unique<GarbageSource>(*api, std::move(config));
}

std::unique_ptr<View> createView(const DataSource& source, ui::SizeStep step) {
  return std::make_unique<GarbageColumnView>(static_cast<const GarbageSource&>(source), step);
}

}  // namespace widgets::garbage
