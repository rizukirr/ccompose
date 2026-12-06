# date picker on the dropdown's popup: Design

status: approved

## Intent

Add a date picker widget to ccompose, built on the floating popup the dropdown uses, unstyled and configured through an options struct like Button, closing issue #31.

## Goals

1. `DatePicker("id", &date)` shows the date as `YYYY-MM-DD`, toggles a calendar popup on a press over it, and the calendar shows the month of the date: a header with the month name and year between a previous and a next button, a weekday row starting on Sunday, and one cell per day with id `CC_IdI(id, day)`, the first day under its weekday. Criterion: a headless test presses the trigger for 2026-12-06, finds day cells 1 to 31 and not 32, and finds day 1 in the Tuesday column (same x as the "Tu" header cell, below it).
2. A press on a day cell sets the date to that day of the shown month, closes the popup and makes `CC_DatePicker` return true on that frame. Criterion: a headless test presses day 15 and sees `2026-12-15`, the return value true and the popup closed.
3. The previous and next buttons, with ids `CC_IdF("%s.prev", id)` and `CC_IdF("%s.next", id)`, show the month before or after, crossing years, without changing the date. Criterion: a headless test presses next on December 2026 and finds January 2027 (31 cells, the date unchanged), presses a day and gets a January 2027 date.
4. While the calendar is open, Left and Right move a highlight by a day, Up and Down by a week, Page Up and Page Down by a month (the day clamped to the month's length), crossing months and years, and Enter picks the highlighted day. The highlight starts at the date. Criterion: a headless test drives `cc__datepicker_key` from 2026-01-31: Page Down gives 2026-02-28, Left from 2026-03-01 gives 2026-02-28, Down from 2026-12-28 gives 2027-01-04, Enter sets the date and closes.
5. Every colour, size and radius comes from the options struct, with zero meaning a default, and the selected day and the highlighted day are marked by colour. Criterion: a headless test passes custom colours and finds them on the trigger, the popup, the selected cell and the highlighted cell.
6. An invalid date (month outside 1 to 12, day outside the month) does not crash: the calendar opens on the nearest valid date, and NULL arguments return false. Criterion: the headless test opens a picker on 2026-13-40 and on a NULL date.

## Non-goals

- No minimum or maximum date, no range selection, no week start option.
- No keyboard focus, so no opening the picker from the keyboard.
- No locale: English month names and weekday labels.
- No animation.
- No wiki page: pushing the wiki repository is outside this run.

## Constraints

- No new dependency. Public API `CC_*`, internal `cc__*`, 2 space indent, clang-format and cppcheck clean (no function call inside `assert`).
- Presses read Clay's pointer state, so behaviour is testable headless, as the dropdown does.
- One popup open at a time, sharing the dropdown's slot, reset by `CC_Shutdown`.
- Run limits: at most 3 verify rounds, at most $0 on paid runs.

## Approach

Add `CC_Date`, `CC_DatePickerOpts`, `CC_DatePicker` and the `DatePicker` macro to `include/ccompose/popup.h`, and the code to `src/popup.c`, beside the dropdown. The highlight is one static `CC_Date` in `popup.c`, cleared by `cc__popup_reset`, and the shown month is the highlight's month, so prev, next and Page keys all move the highlight. Date math is two small helpers: days in a month (with leap years) and the weekday of a date (Sakamoto's method). The popup id is `CC_IdF("%s.popup", id)`. The grid is six rows of seven fixed cells, blank cells padding the first and last week. Tests drive `cc__datepicker_key` and read `cc__datepicker_highlight` from `src/internal.h`.

### Alternatives considered

- A separate `date_picker.c` module. It would need the popup's private highlight and press logic exposed in `internal.h`, where sitting in `popup.c` reuses `cc__clamp`, `cc__or` and the slot directly.
- A caller-owned shown month. Apps would carry a second piece of state to page months, where the library slot already holds one popup's state.
