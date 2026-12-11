<div align="center">

# Calendar Events Reimagined

**Увесь місяць у годиннику KDE Plasma.**
Зустрічі й задачі там, де ви дивитесь на час.

[🇬🇧 English](README.md) · 🇺🇦 **Українська**

[![License: GPL-2.0-or-later](https://img.shields.io/badge/license-GPL--2.0--or--later-blue)](LICENSES/GPL-2.0-or-later.txt)
[![KDE Plasma 6](https://img.shields.io/badge/KDE%20Plasma-6.3-1d99f3?logo=kde&logoColor=white)](https://kde.org/plasma-desktop/)
[![Tested on Debian 13](https://img.shields.io/badge/tested%20on-Debian%2013-a80030?logo=debian&logoColor=white)](https://www.debian.org/)

<img src="docs/screenshots/month.png" alt="Вікно годинника: місяць з назвами подій і задач" width="820">

</div>

---

## Навіщо

Звичайний годинник ставить крапку на зайнятий день. І все.

А тут видно, що за цією крапкою:

- **Назви в місяці.** Тиждень видно одним поглядом.
- **Задачі можна відмітити.** Прямо в календарі.
- **План дня.** Списком або шкалою.
- **Подробиці одним клацанням.** Час, місце, учасники, посилання на зустріч.
- **Швидкі зміни.** Змінити, перенести чи видалити без іншої програми.

---

## Швидкий старт

Потрібні **KDE Plasma 6** і календарі в **Kontact, KOrganizer або Merkuro**.

**1. Завантажте і зберіть**

```bash
git clone https://github.com/lapers/calendar-events-reimagined.git
cd calendar-events-reimagined
scripts/build.sh
```

**2. Встановіть**

```bash
scripts/install.sh
```

Панель перезапуститься. Так і має бути.

**3. Увімкніть**

1. Клацніть правою кнопкою на годиннику.
2. Виберіть **Configure Digital Clock…**
3. Відкрийте **Calendar**.
4. Зніміть галочку з **Calendar Events**.
5. Поставте галочку на **Calendar Events Reimagined**.
6. Відкрийте його сторінку й відмітьте свої календарі.

Готово. Клацніть на годинник.

> **Порада:** залиште увімкненим лише один з двох плагінів. Інакше кожен запис буде двічі.

---

## Що ви отримаєте

<table>
<tr>
<td width="50%"><img src="docs/screenshots/list.png" alt="Список дня"></td>
<td width="50%"><img src="docs/screenshots/timeline.png" alt="Шкала дня"></td>
</tr>
<tr>
<td align="center"><b>Список дня</b></td>
<td align="center"><b>Шкала дня</b></td>
</tr>
<tr>
<td width="50%"><img src="docs/screenshots/card.png" alt="Картка зустрічі поверх місяця"></td>
<td width="50%"><img src="docs/screenshots/details.png" alt="Запис, відкритий для змін у списку дня"></td>
</tr>
<tr>
<td align="center"><b>Картка</b></td>
<td align="center"><b>Зміни на місці</b></td>
</tr>
</table>

### Місяць

- **Сьогодні помітно.** Клітинка підсвічена й підписана *Today*.
- **Кольори як у ваших календарях.** Ті самі, що на телефоні.
- **Записи на весь день** зафарбовані.
- **У задач є квадратик.** Клацніть, щоб відмітити виконаною.
- **Скасовані зустрічі** й **виконані задачі** закреслені.
- **Повторювані зустрічі бліді.** Разові справи видно краще.
- **Прострочені задачі** зібрані в один рядок на сьогодні: *3 overdue tasks*.

### День

Клацніть на день. Відкриється панель.

- **List:** усе на цей день. Прострочені задачі окремою групою.
- **Timeline:** години дня. Зустрічі в масштабі.
- **Next:** за бажанням рядок угорі, наприклад *Next: Team sync in 35 min*.

Панель може й стояти зліва від місяця постійно, як у звичайному годиннику. Див. [Налаштування](#налаштування).

### Запис

Клацніть на запис у місяці. Поруч відкриється картка.

- **Коли й як часто.** *Recurs weekly on Tue*.
- **Join.** Одна кнопка для посилань Teams, Google Meet, Zoom, Jitsi, Webex і Whereby, поруч *in 4 days*.
- **Місце** з посиланням на мапу.
- **Опис** з робочими посиланнями.
- **Учасники** та їхні відповіді: зелений так, помаранчевий можливо, червоний ні, сірий ще не відповів.
- **Нагадування.**

Щоб змінити, натисніть **Edit…**. Запис відкриється в списку дня:

- Клацніть на значення, щоб змінити: назву, час, місце, опис, нагадування, календар, пріоритет.
- Зміна зберігається, коли ви виходите з поля.
- Для повторюваної зустрічі спершу оберіть: **Only this one** (лише цю) або **All of them** (усі).

Не потрібна картка? Вимкніть її в налаштуваннях. Тоді клацання відкриває запис одразу в списку дня.

### Права кнопка на будь-чому

- **Edit…:** змінити в списку дня.
- **Mark done** або **Mark not done**.
- **Postpone to tomorrow**: перенести на завтра.
- **Move to today**, **tomorrow** або **a date** для прострочених задач.
- **Delete.** Для повторюваних зустрічей: один раз або всі.
- **Undo.** Після видалення з'являється смужка з кнопкою.
- **Open in Merkuro** для всього іншого.

### Клавіатура

| Клавіша | Що робить |
|---|---|
| ← → ↑ ↓ | Перехід між днями |
| Enter | Відкрити день |
| Esc | Закрити день |
| Клавіша меню | Меню запису |
| Ctrl+Z | Скасувати видалення |

---

## Налаштування

Права кнопка на годиннику → **Configure Digital Clock…** → **Calendar Events Reimagined**.

| Налаштування | За замовчуванням |
|---|---|
| Які календарі показувати | жодного |
| Скільки днів прострочена задача лишається на сьогодні | 7 (0 вимикає) |
| Панель дня (Day panel) | поверх місяця, відкривається клацанням (або: зліва від місяця, завжди видно) |
| Тижнів у місяці (Weeks in the month) | скільки потрібно місяцю, від 4 до 6 (або: завжди 6) |
| Як відкривається день | List |
| Бліді повторювані зустрічі | увімкнено |
| Картка при клацанні на запис | увімкнено |
| Рядок «що далі» | вимкнено |

Перший день тижня береться з налаштувань самого годинника: **Configure Digital Clock…** → **Calendar** → **First day of week**.

---

## Спробувати без своїх даних

Хочете спершу подивитись? Увімкніть приклад календаря:

```bash
scripts/install.sh --demo demo/december-2026.ics
```

Повернути свої календарі:

```bash
scripts/install.sh
```

---

## Видалити

```bash
scripts/install.sh --uninstall
```

Потім знову увімкніть **Calendar Events** у налаштуваннях годинника.

---

## Щось не так?

**У годиннику нічого нового.**
Перевірте, що **Calendar Events Reimagined** увімкнено і що на його сторінці відмічено календарі.

**Кожен запис показується двічі.**
Вимкніть старий **Calendar Events**.

**Після оновлення Plasma вікно знову старе.**
Запустіть `scripts/install.sh` ще раз.

**Не допомогло?** Подивіться журнал:

```bash
journalctl --user -u plasma-plasmashell -b | grep pimeventsreimagined
```

Там видно, що пішло не так і з яким записом. Додайте це до звіту про проблему.

---

<details>
<summary><b>Збірка без Docker</b></summary>

`scripts/build.sh` збирає все в контейнері Debian 13. На систему нічого не ставиться.

Щоб зібрати напряму, спершу встановіть інструменти збірки:

```bash
sudo apt install --no-install-recommends cmake ninja-build g++ extra-cmake-modules qt6-base-dev qt6-declarative-dev libakonadi-dev libakonadicalendar-dev libkcalendarutils-dev libkf6calendarcore-dev libkf6config-dev libkf6coreaddons-dev libkf6kio-dev libkf6declarative-dev
```

Потім зберіть:

```bash
cmake -S . -B _build/cmake -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX=/ -DKDE_INSTALL_PLUGINDIR=plugins -DKDE_INSTALL_QMLDIR=qml
cmake --build _build/cmake
DESTDIR="$PWD/_build/stage" cmake --install _build/cmake
```

Далі запустіть `scripts/install.sh`.

</details>

<details>
<summary><b>Що і куди встановлюється</b></summary>

Усе лишається у вашій домашній теці. Системні файли не змінюються.

| Що | Куди |
|---|---|
| Плагін календаря | `~/.local/lib/pimevents-reimagined` |
| Нове вікно годинника | `~/.local/share/plasma/plasmoids/org.kde.plasma.digitalclock` |
| Підказка для Plasma, де їх шукати | `~/.config/systemd/user/plasma-plasmashell.service.d/` |

Нове вікно створюється з годинника, що вже є у вашій системі. Воно вмикається, лише якщо версія годинника точно та, для якої його написано. Інакше буде стандартне вікно, а журнал про це скаже.

</details>

<details>
<summary><b>Що виправлено порівняно з оригінальним плагіном</b></summary>

- **Кольори не змінюються.** Оригінал записував у календарі випадкові кольори. CalDAV і Google потім змінювали їх на всіх пристроях.
- **Зустрічі не дублюються.** Перенесена чи скасована зустріч із серії показувалась двічі. Тепер один раз.
- **Годинник не порожній.** Після повторного додавання календарі отримують нові ID, і старий плагін нічого не показував. Тепер він показує всі календарі й пише в журнал, яких ID більше немає.
- **Зрозумілі помилки.** Кожна помилка пишеться в журнал разом з тим, що робилося і з яким записом.

</details>

<details>
<summary><b>Де перевірено</b></summary>

- Debian 13 (trixie)
- KDE Plasma 6.3.6
- KDE PIM 24.12.3
- Qt 6.8
- Календарі з CalDAV (Radicale) і Google

</details>

---

## Ліцензія

[GPL-2.0-or-later](LICENSES/GPL-2.0-or-later.txt), як і код, на якому проєкт базується.

Основа: **Calendar Events** з [KDE PIM](https://invent.kde.org/pim/kdepim-addons), автор Daniel Vrátil, і **Цифровий годинник** з [KDE Plasma](https://invent.kde.org/plasma/plasma-workspace). Їхні рядки авторства збережено у файлах.

Це незалежний проєкт. Його не створювала і не схвалювала спільнота KDE.
