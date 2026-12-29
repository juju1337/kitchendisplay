// Garbage collection widget: the wording of the dates, the bins read from an
// iCal file in the form the AWM Munich serves it (shortened, with an invented
// street), merging of several calendars and the rows of the column.

#include <unity.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "ui/i18n.h"
#include "widgets/calendar/datetime.h"
#include "widgets/muellabfuhr/column_view.h"
#include "widgets/muellabfuhr/icons.h"
#include "widgets/muellabfuhr/testing.h"
#include "widgets/muellabfuhr/texts.h"
#include "widgets/muellabfuhr/widget.h"

namespace {

using namespace widgets::muellabfuhr;
namespace calendar = widgets::calendar;
using calendar::daysFromCivil;

// 2026-12-28, noon UTC (a Monday).
constexpr int64_t kNow = 1798459200;
const int64_t kToday = daysFromCivil(2026, 12, 28);

// Restmülltonne every Tuesday, Papiertonne and Biotonne every second Wednesday
// and Friday (one Friday left out), notices of the AWM about holidays.
const std::string kAwm =
    "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Test//DE\r\n"
    "BEGIN:VEVENT\r\nUID:a\r\nSUMMARY:Restmülltonne, Musterstr. 1\r\n"
    "DTSTART;VALUE=DATE:20270105\r\nDTEND;VALUE=DATE:20270106\r\n"
    "RRULE:FREQ=WEEKLY;UNTIL=20271231;BYDAY=TU;WKST=MO\r\n"
    "BEGIN:VALARM\r\nTRIGGER:-PT15H\r\nACTION:DISPLAY\r\nDESCRIPTION:x\r\nEND:VALARM\r\n"
    "END:VEVENT\r\n"
    "BEGIN:VEVENT\r\nUID:b\r\nSUMMARY: Achtung: Restmülltonne, Musterstr. 1\r\n"
    "DTSTART;VALUE=DATE:20270104\r\nDTEND;VALUE=DATE:20270105\r\n"
    "DESCRIPTION:Wegen der Feiertage kann es zu Abweichungen kommen.\r\nEND:VEVENT\r\n"
    "BEGIN:VEVENT\r\nUID:c\r\nSUMMARY:Papiertonne, Musterstr. 1\r\n"
    "DTSTART;VALUE=DATE:20270106\r\nDTEND;VALUE=DATE:20270107\r\n"
    "RRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20271231;BYDAY=WE;WKST=MO\r\nEND:VEVENT\r\n"
    "BEGIN:VEVENT\r\nUID:d\r\nSUMMARY:Biotonne, Musterstr. 1\r\n"
    "DTSTART;VALUE=DATE:20270108\r\nDTEND;VALUE=DATE:20270109\r\n"
    "RRULE:FREQ=WEEKLY;INTERVAL=2;UNTIL=20271231;BYDAY=FR;WKST=MO\r\n"
    "EXDATE;VALUE=DATE:20270122\r\nEND:VEVENT\r\n"
    "END:VCALENDAR\r\n";

// The yellow bin: another file, other title.
const std::string kYellow =
    "BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
    "BEGIN:VEVENT\r\nUID:y1\r\nSUMMARY:Gelbe Tonne\r\nDTSTART;VALUE=DATE:20270114\r\nEND:VEVENT\r\n"
    "BEGIN:VEVENT\r\nUID:y2\r\nSUMMARY:Gelbe Tonne\r\nDTSTART;VALUE=DATE:20270128\r\nEND:VEVENT\r\n"
    "END:VCALENDAR\r\n";

// Answers by address.
class ByUrl : public Source {
 public:
  std::vector<std::pair<std::string, std::string>> files;
  calendar::FetchError error = calendar::FetchError::kNone;
  bool fetchCalendar(const std::string& url, calendar::Parser& parser) override {
    for (const auto& file : files) {
      if (file.first == url) {
        parser.feed(file.second);
        return true;
      }
    }
    error = calendar::FetchError::kAddress;
    return false;
  }
  calendar::FetchError lastError() const override { return error; }
};

Config configOf(const std::string& json) {
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  core::ConfigIssues issues;
  Config c = parseConfig(doc.as<JsonObjectConst>(), issues);
  TEST_ASSERT_TRUE(issues.empty());
  return c;
}

const Bin* find(const Bins& bins, const std::string& name) {
  for (const Bin& b : bins) {
    if (b.name == name) return &b;
  }
  return nullptr;
}

void test_when_text_german() {
  const auto de = ui::Language::kGerman;
  // 2026-12-28 is a Monday.
  TEST_ASSERT_EQUAL_STRING("Heute", whenText(de, kToday, kToday).c_str());
  TEST_ASSERT_EQUAL_STRING("Morgen", whenText(de, kToday, kToday + 1).c_str());
  TEST_ASSERT_EQUAL_STRING("Übermorgen", whenText(de, kToday, kToday + 2).c_str());
  TEST_ASSERT_EQUAL_STRING("Donnerstag (in 3 Tagen)", whenText(de, kToday, kToday + 3).c_str());
  TEST_ASSERT_EQUAL_STRING("Sonntag (in 6 Tagen)", whenText(de, kToday, kToday + 6).c_str());
  // The same weekday of the next week: the date.
  TEST_ASSERT_EQUAL_STRING("Montag, 04.01.2027 (in 7 Tagen)",
                           whenText(de, kToday, kToday + 7).c_str());
  TEST_ASSERT_EQUAL_STRING("Donnerstag, 07.01.2027 (in 10 Tagen)",
                           whenText(de, kToday, kToday + 10).c_str());
  TEST_ASSERT_EQUAL_STRING("Donnerstag, 16.12.2027 (in 353 Tagen)",
                           whenText(de, kToday, daysFromCivil(2027, 12, 16)).c_str());
}

void test_when_text_english() {
  const auto en = ui::Language::kEnglish;
  TEST_ASSERT_EQUAL_STRING("Today", whenText(en, kToday, kToday).c_str());
  TEST_ASSERT_EQUAL_STRING("Tomorrow", whenText(en, kToday, kToday + 1).c_str());
  TEST_ASSERT_EQUAL_STRING("Day after tomorrow", whenText(en, kToday, kToday + 2).c_str());
  TEST_ASSERT_EQUAL_STRING("Thursday (in 3 days)", whenText(en, kToday, kToday + 3).c_str());
  TEST_ASSERT_EQUAL_STRING("Monday, 04.01.2027 (in 7 days)",
                           whenText(en, kToday, kToday + 7).c_str());
}

void test_config_reads_addresses_and_words() {
  const Config c = configOf(
      "{\"url\":\" https://a.example/1.ics \",\"url3\":\"https://a.example/3.ics\","
      "\"url2\":\"\",\"exclude\":[\"papier\",\" \"]}");
  TEST_ASSERT_EQUAL(2, c.urls.size());
  TEST_ASSERT_EQUAL_STRING("https://a.example/1.ics", c.urls[0].c_str());
  TEST_ASSERT_EQUAL_STRING("https://a.example/3.ics", c.urls[1].c_str());
  TEST_ASSERT_EQUAL(1, c.exclude.size());
  TEST_ASSERT_EQUAL_STRING("PAPIER", c.exclude[0].c_str());
}

void test_bins_from_the_awm_file() {
  ByUrl api;
  api.files = {{"u", kAwm}};
  WasteSource source(api, configOf("{\"url\":\"u\"}"));
  TEST_ASSERT_TRUE(source.isSetUp());
  TEST_ASSERT_TRUE(source.fetch(kNow));
  const Bins& bins = source.bins();
  // The notice of the AWM is no bin; the street is cut off the names.
  TEST_ASSERT_EQUAL(3, bins.size());
  const Bin* rest = find(bins, "Restmülltonne");
  const Bin* paper = find(bins, "Papiertonne");
  const Bin* bio = find(bins, "Biotonne");
  TEST_ASSERT_NOT_NULL(rest);
  TEST_ASSERT_NOT_NULL(paper);
  TEST_ASSERT_NOT_NULL(bio);
  TEST_ASSERT_EQUAL(daysFromCivil(2027, 1, 5), rest->days[0]);
  TEST_ASSERT_EQUAL(daysFromCivil(2027, 1, 12), rest->days[1]);
  TEST_ASSERT_EQUAL(daysFromCivil(2027, 1, 6), paper->days[0]);
  TEST_ASSERT_EQUAL(daysFromCivil(2027, 1, 20), paper->days[1]);
  // Every second Friday, the excluded one is missing.
  TEST_ASSERT_EQUAL(daysFromCivil(2027, 1, 8), bio->days[0]);
  TEST_ASSERT_EQUAL(daysFromCivil(2027, 2, 5), bio->days[1]);
}

void test_calendars_are_merged_and_a_rejected_one_is_left_out() {
  ByUrl api;
  api.files = {{"main", kAwm}, {"yellow", kYellow}};
  WasteSource source(
      api, configOf("{\"url\":\"main\",\"url2\":\"yellow\",\"url3\":\"next-year-not-yet\"}"));
  TEST_ASSERT_TRUE(source.fetch(kNow));
  TEST_ASSERT_EQUAL(4, source.bins().size());
  const Bin* yellow = find(source.bins(), "Gelbe Tonne");
  TEST_ASSERT_NOT_NULL(yellow);
  TEST_ASSERT_EQUAL(daysFromCivil(2027, 1, 14), yellow->days[0]);
}

void test_exclude_words_hide_bins() {
  ByUrl api;
  api.files = {{"u", kAwm}};
  WasteSource source(api, configOf("{\"url\":\"u\",\"exclude\":[\"PAPIER\",\"bio\"]}"));
  TEST_ASSERT_TRUE(source.fetch(kNow));
  TEST_ASSERT_EQUAL(1, source.bins().size());
  TEST_ASSERT_EQUAL_STRING("Restmülltonne", source.bins()[0].name.c_str());
}

void test_wrong_address_is_a_problem_and_keeps_old_data() {
  ByUrl api;
  api.files = {{"u", kAwm}};
  WasteSource source(api, configOf("{\"url\":\"u\"}"));
  TEST_ASSERT_TRUE(source.fetch(kNow));
  TEST_ASSERT_EQUAL(3, source.bins().size());
  api.files.clear();
  TEST_ASSERT_FALSE(source.fetch(kNow));
  TEST_ASSERT_TRUE(source.problem(ui::Language::kGerman).settings);
  TEST_ASSERT_EQUAL(3, source.bins().size());
}

void test_icons_by_name() {
  TEST_ASSERT_TRUE(&iconFor("Restmülltonne") == &kBinIcon);
  TEST_ASSERT_TRUE(&iconFor("Biotonne") == &kBananaIcon);
  TEST_ASSERT_TRUE(&iconFor("Papiertonne") == &kPaperIcon);
  TEST_ASSERT_TRUE(&iconFor("Gelbe Tonne") == &kRecyclingIcon);
  TEST_ASSERT_TRUE(&iconFor("Wertstofftonne") == &kRecyclingIcon);
  TEST_ASSERT_TRUE(&iconFor("Sperrmüll") == &kBinIcon);
}

void test_rows_are_sorted_by_the_next_date() {
  ByUrl api;
  api.files = {{"main", kAwm}, {"yellow", kYellow}};
  WasteSource source(api, configOf("{\"url\":\"main\",\"url2\":\"yellow\"}"));
  TEST_ASSERT_TRUE(source.fetch(kNow));
  // Wednesday 6 January: Restmüll (Tue 5) comes first, then Papier (Wed 6),
  // Bio (Fri 8) and the yellow bin (Thu 14).
  std::vector<Row> rows = rowsFor(source.bins(), daysFromCivil(2027, 1, 5));
  TEST_ASSERT_EQUAL(4, rows.size());
  TEST_ASSERT_EQUAL_STRING("Restmülltonne", rows[0].name.c_str());
  TEST_ASSERT_EQUAL_STRING("Papiertonne", rows[1].name.c_str());
  TEST_ASSERT_EQUAL_STRING("Biotonne", rows[2].name.c_str());
  TEST_ASSERT_EQUAL_STRING("Gelbe Tonne", rows[3].name.c_str());
  // The day after the collection the bin shows its next date.
  rows = rowsFor(source.bins(), daysFromCivil(2027, 1, 6));
  TEST_ASSERT_EQUAL_STRING("Papiertonne", rows[0].name.c_str());
  TEST_ASSERT_EQUAL_STRING("Biotonne", rows[1].name.c_str());
  TEST_ASSERT_EQUAL_STRING("Restmülltonne", rows[2].name.c_str());
  TEST_ASSERT_EQUAL(daysFromCivil(2027, 1, 12), rows[2].day);
  TEST_ASSERT_EQUAL_STRING("Gelbe Tonne", rows[3].name.c_str());
}

}  // namespace

void setUp() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_when_text_german);
  RUN_TEST(test_when_text_english);
  RUN_TEST(test_config_reads_addresses_and_words);
  RUN_TEST(test_bins_from_the_awm_file);
  RUN_TEST(test_calendars_are_merged_and_a_rejected_one_is_left_out);
  RUN_TEST(test_exclude_words_hide_bins);
  RUN_TEST(test_wrong_address_is_a_problem_and_keeps_old_data);
  RUN_TEST(test_icons_by_name);
  RUN_TEST(test_rows_are_sorted_by_the_next_date);
  return UNITY_END();
}
