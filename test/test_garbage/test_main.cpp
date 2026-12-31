// Garbage collection widget: calendars, own bins, column and sentence.
// All addresses are invented; the calendar is built like those of the AWM.

#include <unity.h>

#include <cstdlib>
#include <map>

#include "../support/reference_image.h"
#include "core/time.h"
#include "ui/bitmap.h"
#include "widgets/calendar/datetime.h"
#include "widgets/garbage/column_view.h"
#include "widgets/garbage/texts.h"
#include "widgets/garbage/widget.h"

using namespace widgets::garbage;
namespace cal = widgets::calendar;

namespace {

constexpr int64_t kDec30 = 1798624800;  // 2026-12-30 11:00 CET

std::string event(const char* title, const char* day, const char* more = "") {
  static int uid = 0;
  return "BEGIN:VEVENT\r\nUID:" + std::to_string(++uid) + "@example.invalid\r\nSUMMARY:" + title +
         "\\, Musterstr. 1\r\nDTSTART;VALUE=DATE:" + day + "\r\n" + more + "END:VEVENT\r\n";
}
std::string file(const std::string& events) {
  return "BEGIN:VCALENDAR\r\nVERSION:2.0\r\n" + events + "END:VCALENDAR\r\n";
}
std::string year2026() {
  return file(
      event("Restmülltonne", "20260106", "RRULE:FREQ=WEEKLY;UNTIL=20261231;BYDAY=TU\r\n") +
      event("Papiertonne", "20260114",
            "RRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20261231;BYDAY=WE\r\n"
            "EXDATE;VALUE=DATE:20261230\r\n") +
      event(" Achtung: Papiertonne", "20261230") +
      event("Biotonne", "20260107", "RRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20261231;BYDAY=WE\r\n"));
}
std::string year2027() {
  return file(
      event("Restmülltonne", "20270105",
            "RRULE:FREQ=WEEKLY;UNTIL=20271231;BYDAY=TU\r\n"
            "EXDATE;VALUE=DATE:20270105\r\nEXDATE;VALUE=DATE:20270323\r\n") +
      event(" Achtung: Restmülltonne", "20270105") + event("Restmülltonne", "20270322") +
      event("Papiertonne", "20270113", "RRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20271231;BYDAY=WE\r\n") +
      event("Biotonne", "20270106", "RRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20271231;BYDAY=WE\r\n"));
}

class Files : public Source {
 public:
  std::map<std::string, std::string> files;
  cal::FetchError error = cal::FetchError::kNetwork;
  std::string asked;
  bool fetchCalendar(const std::string& url, cal::Parser& parser) override {
    asked += url;
    const auto it = files.find(url);
    if (it == files.end()) return false;
    parser.feed(it->second);
    return true;
  }
  cal::FetchError lastError() const override { return error; }
  std::string saved;
  int writes = 0;
  void keep(const std::string& text) override {
    saved = text;
    writes++;
  }
  std::string kept() override { return saved; }
};

Bin yellow() {
  return {"Gelbe Tonne", Kind::kPackaging, {{cal::daysFromCivil(2027, 1, 14), false}}, 2};
}

int64_t at(int y, int m, int d, int hour) {
  return cal::deviceToUtc(cal::daysFromCivil(y, m, d) * cal::kSecondsPerDay + hour * 3600);
}

std::string day(int64_t d) {
  const std::string text = dateText(ui::Language::kGerman, d, DateStyle::kNumbers);
  return text.substr(text.find(' ') + 1);
}
// The next dates of a bin: "30.12.? 13.1."; "?" = uncertain.
std::string dates(const Bins& bins, const char* name, int64_t today, size_t count) {
  std::string out;
  for (const Bin& bin : bins) {
    if (bin.name != name) continue;
    for (const Date& d : upcoming(bin, today, count)) {
      out += (out.empty() ? "" : " ") + day(d.day) + (d.maybe ? "?" : "");
    }
  }
  return out;
}

}  // namespace

void setUp() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
}
void tearDown() { test_support::ignoreIfReferencesWritten(); }

void test_awm_notices_are_uncertain_dates() {
  Files api;
  api.files = {{"a", year2026()}, {"b", year2027()}};
  Config c;
  c.urls = {"a", "b"};
  GarbageSource s(api, c);
  TEST_ASSERT_TRUE(s.fetch(kDec30));
  const int64_t today = cal::localDay(kDec30);
  TEST_ASSERT_EQUAL_size_t(3, s.bins().size());
  TEST_ASSERT_EQUAL_STRING("30.12.? 13.1.", dates(s.bins(), "Papiertonne", today, 2).c_str());
  TEST_ASSERT_EQUAL_STRING("5.1.? 12.1.", dates(s.bins(), "Restmülltonne", today, 2).c_str());
  int64_t last = 0;
  TEST_ASSERT_FALSE(calendarEnds(s.bins(), today, last));  // the next year is known
}

void test_a_moved_collection_replaces_the_regular_day() {
  Files api;
  api.files = {{"b", year2027()}};
  Bins bins;
  const int64_t today = cal::daysFromCivil(2027, 3, 17);
  TEST_ASSERT_TRUE(readCalendar(api, "b", today, bins) == cal::FetchError::kNone);
  TEST_ASSERT_EQUAL_STRING("22.3. 30.3.", dates(bins, "Restmülltonne", today, 2).c_str());
}

void test_own_bins_repeat_from_their_date() {
  const Bins bins = {yellow()};
  TEST_ASSERT_EQUAL_STRING("14.1. 28.1.",
                           dates(bins, "Gelbe Tonne", cal::daysFromCivil(2027, 1, 14), 2).c_str());
  TEST_ASSERT_EQUAL_STRING("11.2.",
                           dates(bins, "Gelbe Tonne", cal::daysFromCivil(2027, 2, 1), 1).c_str());
}

void test_one_calendar_failing_keeps_the_others() {
  Files api;
  api.files = {{"a", year2026()}};
  Config c;
  c.urls = {"a", "b"};
  c.own = {yellow()};
  GarbageSource s(api, c);
  TEST_ASSERT_FALSE(s.fetch(kDec30));  // tried again
  TEST_ASSERT_EQUAL_size_t(4, s.bins().size());
  TEST_ASSERT_EQUAL_INT(0, s.rejected(cal::localDay(kDec30)));
  api.error = cal::FetchError::kAddress;
  TEST_ASSERT_FALSE(s.fetch(kDec30));  // may pass, tried again
  TEST_ASSERT_EQUAL_INT(2, s.rejected(cal::localDay(kDec30)));
  TEST_ASSERT_EQUAL_size_t(4, s.bins().size());
}

void test_kinds_of_bins() {
  const std::map<const char*, Kind> names = {
      {"Restabfall", Kind::kGeneral},    {"Hausmüll", Kind::kGeneral},
      {"Bioabfall", Kind::kOrganic},     {"Braune Tonne", Kind::kOrganic},
      {"Altpapier", Kind::kPaper},       {"Blaue Tonne", Kind::kPaper},
      {"Gelber Sack", Kind::kPackaging}, {"Leichtverpackungen", Kind::kPackaging},
      {"LVP", Kind::kPackaging},         {"Paper bin", Kind::kPaper},
      {"Weihnachtsbäume", Kind::kOther}, {"Altglas", Kind::kGlass},
      {"Grünschnitt", Kind::kGarden},    {"Graue Tonne", Kind::kGeneral},
      {"Recycling", Kind::kPackaging}};
  for (const auto& n : names) TEST_ASSERT_TRUE_MESSAGE(kindOf(n.first) == n.second, n.first);
  cal::Parser parser(at(2027, 1, 1, 0), at(2027, 2, 1, 0));
  parser.feed(
      file(event("Leerung Gelbe Tonne", "20270104") + event("Abfuhr: Restmüll", "20270104")));
  parser.finish();
  const Bins bins = binsFrom(
      cal::expandEvents(parser, cal::daysFromCivil(2027, 1, 1), cal::daysFromCivil(2027, 1, 31)));
  TEST_ASSERT_EQUAL_size_t(2, bins.size());
  TEST_ASSERT_TRUE(bins[0].name == "Gelbe Tonne" || bins[1].name == "Gelbe Tonne");
  TEST_ASSERT_TRUE(bins[0].name == "Restmüll" || bins[1].name == "Restmüll");
}

void test_sentences() {
  Files api;
  api.files = {{"a", year2026()}, {"b", year2027()}};
  Config c;
  c.urls = {"a", "b"};
  c.own = {{"Gelber Sack", Kind::kPackaging, {{cal::daysFromCivil(2027, 1, 13), false}}, 2}};
  GarbageSource s(api, c);
  s.fetch(kDec30);
  const auto part = [&](int64_t now, bool tomorrow) {
    return s.bandPart({now, ui::Language::kGerman, tomorrow}).text;
  };
  TEST_ASSERT_EQUAL_STRING("Heute wird voraussichtlich die Papiertonne geleert.",
                           part(at(2026, 12, 30, 7), false).c_str());
  TEST_ASSERT_EQUAL_STRING("", part(at(2026, 12, 30, 9), false).c_str());
  TEST_ASSERT_EQUAL_STRING("Morgen wird die Biotonne geleert.",
                           part(at(2027, 1, 19, 19), true).c_str());
  TEST_ASSERT_EQUAL_STRING("Morgen ist Müllabfuhr: Papiertonne und Gelber Sack.",
                           part(at(2027, 1, 12, 19), true).c_str());
}

// The terse form of the sentence: "tonne" only once, but never "Gelbe -".
void test_terse_sentence() {
  const auto terse = [](ui::Language language, std::vector<std::string> names, bool maybe = false) {
    return sentence(language, names, true, maybe).terse;
  };
  const auto de = ui::Language::kGerman;
  TEST_ASSERT_EQUAL_STRING("Morgen Bio-\u00a0und Papiertonne.",
                           terse(de, {"Biotonne", "Papiertonne"}).c_str());
  TEST_ASSERT_EQUAL_STRING("Morgen voraussichtlich Bio-, Papier-\u00a0und Gelbe Tonne.",
                           terse(de, {"Biotonne", "Papiertonne", "Gelbe Tonne"}, true).c_str());
  TEST_ASSERT_EQUAL_STRING("", terse(de, {"Gelbe Tonne", "Biotonne"}).c_str());
  TEST_ASSERT_EQUAL_STRING("", terse(de, {"Tonne", "Biotonne"}).c_str());
  TEST_ASSERT_EQUAL_STRING("", terse(de, {"Biotonne"}).c_str());
  TEST_ASSERT_EQUAL_STRING("", terse(de, {"Biotonne", "Gelber Sack"}).c_str());
  TEST_ASSERT_EQUAL_STRING("Tomorrow: Biotonne, Papiertonne.",
                           terse(ui::Language::kEnglish, {"Biotonne", "Papiertonne"}).c_str());
}

void test_configuration() {
  JsonDocument doc;
  deserializeJson(doc, R"({"url": " https://example.invalid/a.ics ", "bins": [
    {"name": "Gelbe Tonne", "kind": "packaging", "date": "2027-01-14", "weeks": 2},
    {"name": "Falsch", "date": "2027-02-30"}, {"name": "", "date": "2027-02-03"}]})");
  core::ConfigIssues issues;
  const Config c = parseConfig(doc.as<JsonObjectConst>(), issues);
  TEST_ASSERT_EQUAL_STRING("https://example.invalid/a.ics", c.urls[0].c_str());
  TEST_ASSERT_EQUAL_size_t(1, c.own.size());
  TEST_ASSERT_TRUE(c.lines);
  TEST_ASSERT_TRUE(parseConfig(JsonObjectConst(), issues).lines);
  TEST_ASSERT_EQUAL_INT(2, c.own[0].weeks);
  TEST_ASSERT_EQUAL_size_t(2, issues.size());
}

void test_the_end_of_a_calendar_is_announced() {
  Files api;
  api.files = {{"a", year2026()}};
  Bins bins;
  int64_t last = 0;
  int64_t today = cal::daysFromCivil(2026, 12, 1);
  readCalendar(api, "a", today, bins);
  TEST_ASSERT_FALSE(calendarEnds(bins, today, last));
  today = cal::daysFromCivil(2026, 12, 21);
  TEST_ASSERT_TRUE(calendarEnds(bins, today, last));
  TEST_ASSERT_EQUAL_STRING("30.12.", day(last).c_str());
  // A bin that ends in autumn says nothing while the others go on.
  bins.push_back({"Grünschnitt", Kind::kGarden, {}, 0});
  for (int m = 9; m <= 11; m++)
    bins.back().dates.push_back({cal::daysFromCivil(2026, m, 5), false});
  TEST_ASSERT_FALSE(calendarEnds(bins, cal::daysFromCivil(2026, 11, 20), last));
  // A single date is no regular collection, a bin entered by hand never ends.
  bins = {{"Weihnachtsbäume", Kind::kOther, {{today + 3, false}}, 0}, yellow()};
  TEST_ASSERT_FALSE(calendarEnds(bins, today, last));
}

void test_one_of_two_different_calendars_ends() {
  const auto weekly = [](const char* name, int64_t first, int count) {
    Bin bin{name, kindOf(name), {}, 0};
    for (int i = 0; i < count; i++) bin.dates.push_back({first + 7 * i, false});
    return bin;
  };
  const int64_t today = cal::daysFromCivil(2027, 6, 1);
  Files api;
  Config c;
  c.files = {Bins{weekly("Restmüll", today - 30, 40)}, Bins{weekly("Gelbe Tonne", today - 30, 5)}};
  int64_t last = 0;
  int calendar = 0;
  TEST_ASSERT_TRUE(GarbageSource(api, c).ends(today, last, calendar));
  TEST_ASSERT_EQUAL_INT(2, calendar);
  TEST_ASSERT_EQUAL_INT64(today - 2, last);
  TEST_ASSERT_EQUAL_STRING("Kalender 2 endet am 30.5.",
                           endsText(ui::Language::kGerman, last, calendar).c_str());
  // Not weeks before, nor for good.
  TEST_ASSERT_FALSE(GarbageSource(api, c).ends(today - 20, last, calendar));
  TEST_ASSERT_FALSE(GarbageSource(api, c).ends(today + 80, last, calendar));
  // The other calendar goes on with the bin (this and the next year), or it is
  // entered by hand meanwhile, or hidden.
  Config next = c;
  next.files[0].push_back(weekly("Gelbe Tonne", today + 5, 30));
  TEST_ASSERT_FALSE(GarbageSource(api, next).ends(today, last, calendar));
  next = c;
  next.own = {yellow()};
  TEST_ASSERT_FALSE(GarbageSource(api, next).ends(today, last, calendar));
  next = c;
  next.exclude = {"GELB"};
  TEST_ASSERT_FALSE(GarbageSource(api, next).ends(today, last, calendar));
}

void test_check_answer() {
  Files api;
  api.files = {{"b", year2027()}};
  Bins bins;
  const int64_t today = cal::localDay(kDec30);
  const cal::FetchError ok = readCalendar(api, "b", today, bins);
  JsonDocument doc;
  deserializeJson(doc, checkJson(ok, bins, today, false));
  TEST_ASSERT_TRUE(doc["ok"].as<bool>());
  TEST_ASSERT_EQUAL_size_t(3, doc["bins"].size());
  TEST_ASSERT_EQUAL_STRING("Restmülltonne", doc["bins"][0]["name"]);
  TEST_ASSERT_EQUAL_STRING("2027-01-05", doc["bins"][0]["next"]);
  TEST_ASSERT_EQUAL_STRING("2027-12-29", doc["last"]);
  TEST_ASSERT_EQUAL_STRING(R"({"ok":false,"error":"address"})",
                           checkJson(cal::FetchError::kAddress, {}, today, false).c_str());
}

void test_dates_of_the_links_survive_a_restart() {
  Files api;
  api.files = {{"a", year2026()}, {"b", year2027()}};
  Config c;
  c.urls = {"a", "b"};
  c.exclude = {"BIO"};
  const int64_t today = cal::localDay(kDec30);
  {
    GarbageSource s(api, c);
    TEST_ASSERT_TRUE(s.fetch(kDec30));
    TEST_ASSERT_TRUE(s.fetch(kDec30 + 3600));
    TEST_ASSERT_EQUAL_INT(1, api.writes);  // once a day is enough
  }
  api.files.clear();
  GarbageSource s(api, c);
  TEST_ASSERT_EQUAL_size_t(2, s.bins().size());
  TEST_ASSERT_EQUAL_STRING("30.12.? 13.1.", dates(s.bins(), "Papiertonne", today, 2).c_str());
  TEST_ASSERT_FALSE(s.fetch(kDec30));
  TEST_ASSERT_FALSE(s.missing(today + 14));
  TEST_ASSERT_TRUE(s.missing(today + 15));
  // The link is gone for good: said once the dates are old, and only for the
  // calendar that still has some.
  api.error = cal::FetchError::kAddress;
  TEST_ASSERT_FALSE(s.fetch(kDec30));
  TEST_ASSERT_EQUAL_INT(0, s.rejected(today + 14));
  TEST_ASSERT_EQUAL_INT(2, s.rejected(today + 15));
  // Another address does not get these dates; no address is kept.
  c.urls = {"c", ""};
  TEST_ASSERT_EQUAL_size_t(0, GarbageSource(api, c).bins().size());
  TEST_ASSERT_TRUE(api.saved.find("\"a\"") == std::string::npos);
  c.urls = {"", ""};
  const GarbageSource without_links(api, c);
  TEST_ASSERT_EQUAL_STRING("", api.saved.c_str());
}

void test_an_uploaded_file_takes_the_place_of_a_link() {
  const int64_t today = cal::localDay(kDec30);
  Bins bins;
  TEST_ASSERT_TRUE(readFile("no calendar", today, bins) == cal::FetchError::kAddress);
  const std::string cut = year2027();
  TEST_ASSERT_TRUE(readFile(cut.substr(0, cut.size() / 2), today, bins) ==
                   cal::FetchError::kAddress);
  TEST_ASSERT_TRUE(readFile(year2027(), today, bins) == cal::FetchError::kNone);
  // Every collection of a year with many bins.
  std::string many;
  for (const char* name : {"A", "B", "C", "D", "E", "F"}) {
    many += event(name, "20270104", "RRULE:FREQ=WEEKLY;UNTIL=20271231\r\n");
  }
  Bins all;
  TEST_ASSERT_TRUE(readFile(file(many), today, all) == cal::FetchError::kNone);
  TEST_ASSERT_EQUAL_size_t(6, all.size());
  for (const Bin& bin : all) TEST_ASSERT_EQUAL_size_t(52, bin.dates.size());
  JsonDocument answer, section;
  deserializeJson(answer, checkJson(cal::FetchError::kNone, bins, today, true));
  section["url"] = "https://example.invalid/a.ics";
  section["file"]["name"] = "2027.ics";
  section["file"]["bins"] = answer["dates"];
  core::ConfigIssues issues;
  Config c = parseConfig(section.as<JsonObjectConst>(), issues);
  TEST_ASSERT_EQUAL_size_t(0, issues.size());
  TEST_ASSERT_EQUAL_STRING("", c.urls[0].c_str());
  Files api;
  GarbageSource s(api, c);
  TEST_ASSERT_TRUE(s.isSetUp());
  TEST_ASSERT_FALSE(s.fetches());
  TEST_ASSERT_EQUAL_size_t(3, s.bins().size());
  TEST_ASSERT_EQUAL_STRING("5.1.? 12.1.", dates(s.bins(), "Restmülltonne", today, 2).c_str());
  // Beside a file only the other link is fetched.
  c.urls[1] = "b";
  api.files = {{"b", year2027()}};
  GarbageSource both(api, c);
  TEST_ASSERT_TRUE(both.fetches());
  TEST_ASSERT_TRUE(both.fetch(kDec30));
  TEST_ASSERT_EQUAL_STRING("b", api.asked.c_str());
  // Written by hand: what is no date is left out, an empty file reported.
  deserializeJson(section, R"({"file": {"bins": [{"name": "Bio", "dates": "20270113 20271399 x"}]},
                               "file2": {"bins": []}})");
  c = parseConfig(section.as<JsonObjectConst>(), issues);
  TEST_ASSERT_EQUAL_size_t(1, c.files[0][0].dates.size());
  TEST_ASSERT_EQUAL_size_t(1, issues.size());
}

// --- Pictures ------------------------------------------------------------------

// The column in the steps S, M and L side by side.
void columns(const GarbageSource& s, int64_t now, core::DataState state, const char* name,
             ui::Language language = ui::Language::kGerman) {
  const std::pair<int, ui::SizeStep> steps[] = {
      {214, ui::SizeStep::kS}, {280, ui::SizeStep::kM}, {367, ui::SizeStep::kL}};
  ui::Bitmap bitmap(214 + 280 + 367 + 2 * 26, 260);
  int x = 0;
  for (const auto& step : steps) {
    ui::BitmapCanvas canvas(bitmap, x, 0, step.first, 260);
    widgets::DrawContext d;
    d.now_s = now;
    d.language = language;
    d.network_connected = true;
    d.sources = {{state, 0}};
    GarbageColumnView(s, step.second).draw(canvas, d);
    x += step.first + 26;
  }
  test_support::checkPng(
      hal::png::encode(bitmap.data(), bitmap.width(), bitmap.height(), bitmap.stride()), name);
}

void test_pictures() {
  Files api;
  api.files = {{"a", year2026()}, {"b", year2027()}};
  Config c;
  c.urls = {"a", "b"};
  c.own = {{"Gelbe Tonne", Kind::kPackaging, {{cal::daysFromCivil(2027, 1, 19), false}}, 2}};
  {
    GarbageSource s(api, c);
    s.fetch(kDec30);
    // Today two bins, tomorrow one.
    columns(s, at(2027, 1, 19, 7), core::DataState::kFresh, "garbage_today_tomorrow");
    // Nothing today or tomorrow: one section, filled with later dates.
    columns(s, at(2027, 1, 8, 11), core::DataState::kFresh, "garbage_later");
    columns(s, at(2027, 1, 14, 11), core::DataState::kStale, "garbage_unreachable_en",
            ui::Language::kEnglish);
  }
  {
    Files offline;  // nothing was ever read
    Config plain = c;
    plain.lines = false;
    GarbageSource s(offline, plain);
    columns(s, at(2027, 1, 19, 7), core::DataState::kNoData, "garbage_no_lines");
  }
  {
    GarbageSource s(api, c);
    s.fetch(kDec30);
    columns(s, at(2026, 12, 30, 11), core::DataState::kFresh, "garbage_holidays");
  }
  {
    Config many = c;
    // More bins than fit, all symbols.
    many.own.push_back({"Glastonne", Kind::kGlass, {{cal::daysFromCivil(2027, 1, 21), false}}, 4});
    many.own.push_back(
        {"Grünschnitt", Kind::kGarden, {{cal::daysFromCivil(2027, 1, 22), false}}, 4});
    many.own.push_back({"Sperrmüll", Kind::kOther, {{cal::daysFromCivil(2027, 1, 25), false}}, 8});
    GarbageSource s(api, many);
    s.fetch(kDec30);
    columns(s, at(2027, 1, 19, 7), core::DataState::kFresh, "garbage_lines_many");
  }
  {
    Config old = c;
    old.urls = {"a", ""};
    GarbageSource s(api, old);
    s.fetch(at(2026, 12, 21, 11));
    columns(s, at(2026, 12, 21, 11), core::DataState::kFresh, "garbage_calendar_ends");
  }
  {
    Config two = c;
    two.own.clear();
    two.urls = {"b", ""};
    const int64_t first = cal::daysFromCivil(2026, 12, 2);
    two.files[1] = {{"Gelbe Tonne",
                     Kind::kPackaging,
                     {{first, false}, {first + 14, false}, {first + 28, false}},
                     0}};
    GarbageSource s(api, two);
    s.fetch(at(2026, 12, 21, 11));
    columns(s, at(2026, 12, 28, 11), core::DataState::kFresh, "garbage_one_calendar_ends");
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_awm_notices_are_uncertain_dates);
  RUN_TEST(test_a_moved_collection_replaces_the_regular_day);
  RUN_TEST(test_own_bins_repeat_from_their_date);
  RUN_TEST(test_one_calendar_failing_keeps_the_others);
  RUN_TEST(test_kinds_of_bins);
  RUN_TEST(test_sentences);
  RUN_TEST(test_configuration);
  RUN_TEST(test_the_end_of_a_calendar_is_announced);
  RUN_TEST(test_one_of_two_different_calendars_ends);
  RUN_TEST(test_check_answer);
  RUN_TEST(test_dates_of_the_links_survive_a_restart);
  RUN_TEST(test_an_uploaded_file_takes_the_place_of_a_link);
  RUN_TEST(test_pictures);
  RUN_TEST(test_terse_sentence);
  return UNITY_END();
}
