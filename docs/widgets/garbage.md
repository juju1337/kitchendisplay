# Garbage collection

When which bin is emptied: **HEUTE** / **TODAY** and **MORGEN** /
**TOMORROW** with their bins, and **DEMNÄCHST** / **COMING UP** with the
dates after them. Widget ID `garbage`; on the settings page it is called
**Müllabfuhr** / **Garbage collection**. It fits into every column (from
step S).

The dates come from the collection calendar of your operator (an iCal
address, tested with the AWM Munich, or a downloaded file), from bins you
enter by hand, or from both.

<p align="center"><img alt="The column in its three widths: today, tomorrow and coming up" src="../../test/fixtures/ui/garbage_today_tomorrow.png" width="700"></p>

## Setting it up

On the [settings page](../settings-page.md), page **Müllabfuhr** /
**Garbage collection**:

1. **Collection calendar.** Look for the collection calendar of your
   operator and copy the address of its iCal or ICS file (it starts with
   `https://` or `webcal://`). For Munich: open the
   [calendar of the AWM](https://www.awm-muenchen.de/abfall-entsorgen/muelltonnen/abfuhrkalender),
   enter street and house number and copy the link of the ICS file (right
   click, "Copy link address"). Paste it and press **Kalender prüfen** /
   **Check calendar**: the display reads the calendar, also before saving,
   and lists the bins it found with their next date.
   If your operator only offers a file for download, press **Datei
   hochladen …** / **Upload file …** below the link and choose the
   `.ics` file; anything that is no calendar, e.g. a PDF, is refused. The
   display reads the file at once and lists its bins; **Speichern** /
   **Save** keeps them. A file does not update itself, and nothing is
   fetched for it. The link is greyed out until you remove the file.
2. **Second calendar** (optional), again a link or a file: many operators
   publish one file per year. Enter the one of the next year here as soon as
   it is there; both are shown together, in any order. A calendar that has
   ended does no harm: remove or replace it when you like.
3. **Own bins:** for a bin without a calendar. Choose the type, a name,
   the date of the next collection and how often it comes (every 1 to 8
   weeks). The date stays valid: the display counts on from it. It does not
   know about collections moved by holidays.
4. Put **Müllabfuhr** / **Garbage collection** into a column (page **Widgets
   und Layout**) and save.

The links usually name your street and house number. They are ordinary
settings: they can be read on the settings page and are part of a backup,
but never appear in the log. Do not enter the private address of your own
calendar here; that belongs to the [calendar widget](calendar.md), which
keeps it secret.

## The column

- **Today** and **tomorrow** are only there if a bin is emptied then; today
  stays until midnight. **Coming up** has every other bin with its next
  date, the soonest first; the room that is left is filled with the dates
  after them.
- If there are more bins than fit, those emptied last are left out and "+ 2
  weitere" / "+ 2 more" stands beside the title.
- Dotted lines separate the sections, like in the calendar; `lines` turns
  them off.

<p align="center"><img alt="The notice that the calendar ends" src="../../test/fixtures/ui/garbage_calendar_ends.png" width="700"></p>

**Names and symbols.** There is no standard for the names in these
calendars. The column shows the title of the event up to the first comma
("Restmülltonne, Musterstr. 1" becomes "Restmülltonne") without a leading
"Leerung", "Abfuhr" or "Abholung". The symbol follows from words in the
name, German and English: general waste, organic, paper, packaging, glass and garden
waste; colours ("Blaue Tonne") count only if no other word is known. Every
other name gets a general symbol. An event for several bins at once
("Restmüll, Biotonne") shows only the first one.

**Notices** below the title:

- "Kalender endet am 30.12." / "Calendar ends on 30 Dec": the known dates of
  the calendars end within 14 days. Enter the calendar of the next year.
  With two different calendars "Kalender 2 endet am …" / "Calendar 2 ends
  on …" names the one that ends.
- "Kalender 2 prüfen" / "Check calendar 2": there is no calendar at this
  address, or it has been gone for more than 14 days. Correct the link or
  choose a file.
- "Feiertage: evtl. verschoben" / "Holidays: may be moved": a date of the
  next 7 days is uncertain. The AWM publishes the days around Christmas and
  New Year as "Achtung: …": the bin may be emptied before or after that day.
- "Kalender nicht erreichbar" / "Calendar not reachable": see below.

## The sentence

The [sentence of the band](../screen.md#the-band) names the bins in the
evening for tomorrow ("Morgen wird die Biotonne geleert.") and until 9
o'clock for today, if the widget is in a column. The switch at the top of
the settings page turns this off.

## Updates

The calendars are read after every start and then once a week, at a time
chosen at random. If that fails, the display tries again after 1, 2, 4 …
minutes and then every hour.

The dates are kept on the display, so they are there again after a power
cut and stay if a link stops working. Only when they are more than 14 days
old the column says that the calendar cannot be reached (after one hour if
it was never read). Of a link only the bins and their dates are kept this
way, not the street; resetting the settings deletes them. For files and own
bins the display needs Wi-Fi only for the time.

## Settings

The settings page writes these settings into the section `widgets.garbage`
of `config.json` ([configuration.md](../configuration.md)); they can also be
written by hand.

```json
"garbage": {
  "url": "https://example.org/collection-2027.ics",
  "bins": [
    {"name": "Gelbe Tonne", "kind": "packaging", "date": "2027-01-14", "weeks": 2}
  ],
  "lines": false
}
```

| Key | Values | Default | Meaning |
|---|---|---|---|
| `url`, `url2` | address | – | The collection calendars (`https://` or `webcal://`), at most 1024 bytes each. |
| `file`, `file2` | object | – | Instead of `url` or `url2` the dates of a chosen file: `name` (of the file) and `bins`, a list of `name` and `dates` (`"20270113 20270127"`, a `?` after an uncertain date). Written by the settings page. |
| `bins` | list | `[]` | Bins entered by hand, at most 6: `name` (at most 32 bytes), `kind` (`general`, `organic`, `paper`, `packaging`, `glass`, `garden`, `other`: the symbol; default `other`), `date` (one day on which it is emptied) and `weeks` (1 to 8, default 1). |
| `exclude` | list of words | `[]` | Bins of the calendars whose name contains one of the words are left out. Upper and lower case do not matter, part of the name is enough. At most 10 words of at most 32 bytes. |
| `lines` | `true`, `false` | `true` | Dotted lines between the sections. |
| `band` | `true`, `false` | `true` | Name the bins in the sentence of the band. |

## Origin

This widget is based on the garbage collection widget by
[juju1337](https://github.com/juju1337/kitchendisplay) (GPL-3.0-or-later).
