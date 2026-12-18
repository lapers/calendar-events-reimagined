<div align="center">

# Calendar Events Reimagined

**See your whole month in the KDE Plasma clock.**
Meetings and tasks, right where you look for the time.

🇬🇧 **English** · [🇺🇦 Українська](README.uk.md)

[![License: GPL-2.0-or-later](https://img.shields.io/badge/license-GPL--2.0--or--later-blue)](LICENSES/GPL-2.0-or-later.txt)
[![KDE Plasma 6](https://img.shields.io/badge/KDE%20Plasma-6.3-1d99f3?logo=kde&logoColor=white)](https://kde.org/plasma-desktop/)
[![Tested on Debian 13](https://img.shields.io/badge/tested%20on-Debian%2013-a80030?logo=debian&logoColor=white)](https://www.debian.org/)

<img src="docs/screenshots/month.png" alt="The clock popup showing a month with event and task titles" width="820">

</div>

---

## Why

The standard clock shows a dot on a busy day. Nothing more.

This shows what is behind the dot:

- **Titles in the month.** See your week at a glance.
- **Tick off tasks.** Right in the calendar.
- **Plan your day.** As a list or as a timeline.
- **Details in one click.** Time, place, people, the meeting link.
- **Quick changes.** Edit, move or delete without opening another app.

---

## Quick start

You need **KDE Plasma 6** and calendars in **Kontact, KOrganizer or Merkuro**.

**1. Get it and build it**

```bash
git clone https://github.com/lapers/calendar-events-reimagined.git
cd calendar-events-reimagined
scripts/build.sh
```

**2. Install it**

```bash
scripts/install.sh
```

The panel restarts. That is normal.

**3. Turn it on**

1. Right-click the clock.
2. Choose **Configure Digital Clock…**
3. Open **Calendar**.
4. Untick **Calendar Events**.
5. Tick **Calendar Events Reimagined**.
6. Open its page and tick your calendars.

Done. Click the clock.

> **Tip:** keep only one of the two plugins ticked. Otherwise every entry shows twice.

---

## What you get

<table>
<tr>
<td width="50%"><img src="docs/screenshots/list.png" alt="Day list"></td>
<td width="50%"><img src="docs/screenshots/timeline.png" alt="Day timeline"></td>
</tr>
<tr>
<td align="center"><b>Day list</b></td>
<td align="center"><b>Timeline</b></td>
</tr>
<tr>
<td width="50%"><img src="docs/screenshots/card.png" alt="Card of a meeting over the month"></td>
<td width="50%"><img src="docs/screenshots/details.png" alt="Entry open for editing in the day list"></td>
</tr>
<tr>
<td align="center"><b>Card</b></td>
<td align="center"><b>Change in place</b></td>
</tr>
</table>

### The month

- **Today stands out.** Its cell is tinted and says *Today*.
- **Next meeting on top.** The header shows the meeting running now or next today, *in 12 min*, with a **Join** button.
- **Colours match your calendars.** The same colours as on your phone, made darker or lighter where needed so text stays readable.
- **All-day entries** and **tasks** sit on a light fill of their calendar's colour.
- **Trips and conferences** that last several days are one bar across the week.
- **Tasks have a box.** Click it to mark the task done.
- **Cancelled meetings are gone**, a single cancelled one from a series too. **Done tasks** are struck through.
- **Repeating meetings are dimmed.** One-off things come first and stand out.
- **Late tasks** sit on today as one line: *3 overdue tasks*.
- **Fresh when you look.** Opening the clock asks your calendars to sync (at most every 5 minutes), so a change made on the phone shows up without waiting for the next scheduled sync.
- **An account stopped syncing?** A bar on top says so, for example *Google Groupware (me@example.com) is not updating. Since 12/12: Failed to refresh tokens*, with **Sign in again…**. You also get one desktop notification. The bar goes away by itself after the next good sync; one failed sync (a network hiccup) says nothing.

### A day

Click a day. A panel opens.

- **Add:** type *Lunch 13:00* or *Call 9am tomorrow*, pick Event or Task, press Enter. The line under the field says what Enter will do. The calendar you used last is picked for you.
- **List:** everything on that day, the start time on a pill of the calendar's colour. Late tasks have their own group with **To today** and **Tomorrow** on hover, and **Move all to today**.
- **Timeline:** the hours of the day, from the first meeting to the last. Meetings are drawn to scale.
- **Open tasks:** an optional line on top, like *3 tasks open today*.

The panel can also sit left of the month and stay open, like in the standard clock. See [Settings](#settings).

### An entry

Click an entry in the month. A card opens next to it.

- **When and how often.** *Recurs weekly on Tue*.
- **Join.** One button for Teams, Google Meet, Zoom, Jitsi, Webex and Whereby links, with *in 4 days* next to it. Found wherever the calendar keeps the link, Google's own meeting field included. **By phone** when Google adds dial-in numbers.
- **Place** with a link to the map.
- **Description** with working links and e-mail addresses. Formatting from Google or Outlook is kept; images and scripts are not.
- **Links and attachments** of the entry.
- **People** and their answers: ✓ yes, ? maybe, ✕ no, · no answer yet. The first six are shown; *+N more* shows the rest. The full address is in the tooltip.
- **Reminders.**

Click **Edit…** to change it. The entry opens in the day list, lights up for a moment, and its title is ready to type:

- Click a value to change it: title, time, place, description, reminders, calendar, priority.
- It is saved when you leave the field. Esc cancels.
- For a repeating meeting you choose first: **Only** that date or **All of them**.

Prefer no card? Turn it off in the settings. Then a click opens the entry right in the day list.

### Right-click anything

Or hover a row in the day list and click **⋯**.

- **Edit…:** change it in the day list.
- **Mark done** or **Mark not done**.
- **Postpone to tomorrow.**
- **Move to today**, **tomorrow** or **a date** for late tasks.
- **Delete.** For repeating meetings: one time or all of them.
- **Undo.** A bar says what happened (*Moved “Renew passport” to tomorrow*) and has Undo, for deletes, done, moves and new entries. If saving fails, it has **Retry**.
- **Open in Merkuro** for everything else.

### Keyboard

| Key | Does |
|---|---|
| ← → ↑ ↓ | Move between days |
| Enter | Open the day |
| Esc | Close the day |
| Menu key | Open the menu of an entry |
| Ctrl+Z | Undo a delete |

---

## Settings

Right-click the clock → **Configure Digital Clock…** → **Calendar Events Reimagined**.

| Setting | Default |
|---|---|
| Calendars to show | none ticked |
| Days a late task stays on today | 7 (0 turns it off) |
| Day panel | Over the month, opens on a click (or: left of the month, always shown) |
| Weeks in the month | As many as the month needs, 4 to 6 (or: always 6) |
| Text in the month | Normal (or: small, for more lines per day; large, easier to read) |
| Dates | As the system (or: 17 Dec, Dec 17, 17.12, 17/12, 12/17, ISO 12-17, or your own format). The year is shown only for another year |
| A day opens as | List |
| Dim repeating meetings | on |
| Show a card when an entry is clicked | on |
| Show what is next | off |

The first day of the week comes from the clock itself: **Configure Digital Clock…** → **Calendar** → **First day of week**.

---

## Try it without your data

Want to look first? Use the sample calendar:

```bash
scripts/install.sh --demo demo/december-2026.ics
```

Back to your own calendars:

```bash
scripts/install.sh
```

---

## Remove it

```bash
scripts/install.sh --uninstall
```

Then tick **Calendar Events** again in the clock settings.

---

## Something is wrong?

**The clock shows nothing new.**
Check that **Calendar Events Reimagined** is ticked, and that you ticked your calendars on its page.

**Every entry shows twice.**
Untick the old **Calendar Events**.

**After a Plasma update the popup looks like the old one.**
Run `scripts/install.sh` again.

**Still stuck?** Look at the log:

```bash
journalctl --user -u plasma-plasmashell -b | grep pimeventsreimagined
```

It says what went wrong and with which entry. Add it to your issue report.

---

<details>
<summary><b>Build without Docker</b></summary>

`scripts/build.sh` builds inside a Debian 13 container. Nothing gets installed on your system.

To build directly instead, install the build tools first:

```bash
sudo apt install --no-install-recommends cmake ninja-build g++ extra-cmake-modules qt6-base-dev qt6-declarative-dev libakonadi-dev libakonadicalendar-dev libkcalendarutils-dev libkf6calendarcore-dev libkf6config-dev libkf6coreaddons-dev libkf6kio-dev libkf6declarative-dev
```

Then build:

```bash
cmake -S . -B _build/cmake -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX=/ -DKDE_INSTALL_PLUGINDIR=plugins -DKDE_INSTALL_QMLDIR=qml
cmake --build _build/cmake
DESTDIR="$PWD/_build/stage" cmake --install _build/cmake
```

Now run `scripts/install.sh`.

</details>

<details>
<summary><b>What gets installed, and where</b></summary>

Everything stays in your home folder. No system files change.

| What | Where |
|---|---|
| The calendar plugin | `~/.local/lib/pimevents-reimagined` |
| The new clock popup | `~/.local/share/plasma/plasmoids/org.kde.plasma.digitalclock` |
| A note telling Plasma about both | `~/.config/systemd/user/plasma-plasmashell.service.d/` |

The new popup is made from the clock already on your system. It is only used when that clock is the exact version it was written for. Otherwise you get the standard popup, and the log tells you so.

</details>

<details>
<summary><b>Fixes over the original plugin</b></summary>

- **Colours stay put.** The original wrote random colours into your calendars. CalDAV and Google then changed them on every device.
- **No double meetings.** A moved meeting in a series showed twice. Now it shows once; a cancelled one not at all.
- **No empty clock.** Re-added calendars get new IDs. The old plugin then showed nothing. Now it shows all calendars and logs which IDs are gone.
- **Clear errors.** Every failure is logged with what was being done and on which entry.

</details>

<details>
<summary><b>Tested with</b></summary>

- Debian 13 (trixie)
- KDE Plasma 6.3.6
- KDE PIM 24.12.3
- Qt 6.8
- Calendars from CalDAV (Radicale) and Google

</details>

---

## License

[GPL-2.0-or-later](LICENSES/GPL-2.0-or-later.txt), like the code it builds on.

Based on **Calendar Events** from [KDE PIM](https://invent.kde.org/pim/kdepim-addons) by Daniel Vrátil, and the **Digital Clock** from [KDE Plasma](https://invent.kde.org/plasma/plasma-workspace). Their copyright notes are kept in the files.

This is an independent project. It is not made or endorsed by KDE.
