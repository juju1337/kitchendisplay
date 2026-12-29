# Garbage collection (Müllabfuhr)

When your bins are emptied next: one row per bin with its next date, the
soonest first. Widget ID `muellabfuhr`. Made for the iCal files of the
collection calendar of the AWM Munich, but any iCal file with one event per
collection works.

## Setting it up

1. Get the address of the iCal file of your collection calendar. At the AWM
   Munich it is the `ICS` download of the *Abfuhrkalender* for your street;
   copy the address of that download. It starts with `https://` and covers
   one year.
2. On the settings page, put **Müllabfuhr** / **Garbage Collection** into a
   column on the page **Layout**.
3. On its page paste the address into **Kalender 1**. A second bin with a
   calendar of its own (the yellow bin) goes into **Kalender 2**. **Kalender 3**
   and **4** take more: the calendars are merged, so the address of next year
   can be entered before the year changes.
4. Save; the display restarts and reads the calendars.

The address names your street and house number but holds no password, so it
is an ordinary setting (in `config.json`, also in a backup of the settings).

## The column

One row per bin: a small symbol and the name on top, below it when it is
emptied. The symbol follows the name: a banana for the organic waste bin
("Bio"), a newspaper for the paper bin ("Papier"), the recycling symbol for the
yellow bin ("Gelb", "Wertstoff", "Verpack"), the plain bin for the rest and for
every name that is not known. The symbols are drawn by
`tools/icongen/muellabfuhr_icons.py`.

| Days to go | Shown as |
|---|---|
| 0 | `Heute` |
| 1 | `Morgen` |
| 2 | `Übermorgen` |
| 3 to 6 | `Mittwoch (in 3 Tagen)` |
| 7 and more (the same weekday as today in the next week) | `Dienstag, 05.01.2027 (in 8 Tagen)` |

On the day itself the bin stays "Heute" until midnight. English: `Today`,
`Tomorrow`, `Day after tomorrow`, `Wednesday (in 3 days)`. The date
changes at midnight without a new fetch.

The name of a bin is the title of its events up to the first comma
("Restmülltonne, Dresdner Str. 68" becomes "Restmülltonne"). Notices of the
AWM about holidays (titles starting with "Achtung") are no collections and
are left out. If the calendar has no date left for any bin the column says
"Keine Termine bekannt": enter the calendar of the new year.

## Settings

Section `widgets.muellabfuhr` of `config.json`
([configuration.md](../configuration.md)):

```json
"muellabfuhr": {
  "url": "https://www.awm-muenchen.de/…",
  "url2": "https://…",
  "exclude": ["Papier"]
}
```

| Key | Values | Default | Meaning |
|---|---|---|---|
| `url`, `url2`, `url3`, `url4` | `https://` or `webcal://` address | – | iCal files, merged. Empty ones are skipped. |
| `exclude` | list of words | `[]` | Bins whose name contains one of the words are left out. Upper and lower case do not matter. At most 10 words of at most 32 bytes. |

## Fetching

The files cover a year and hardly change, so they are fetched once after the
start and then once a day, not oftener. An address that the server rejects or
that is no iCal file (e.g. next year's before the AWM has published it) is
skipped with a note in the system log; if all addresses fail the column shows
"Abfuhrkalender prüfen". If the server cannot be reached, the dates of the
last fetch stay. Series (`RRULE`) with excluded dates (`EXDATE`) and single
moved dates are read like in the [calendar](calendar.md#what-is-read).
