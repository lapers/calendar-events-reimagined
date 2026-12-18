#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Install the staged build into ~/.local/lib/pimevents-reimagined and point
# plasmashell at it with a systemd user drop-in. System files are not touched.
#   scripts/install.sh            install and restart plasmashell
#   scripts/install.sh --no-restart
#   scripts/install.sh --uninstall
#   scripts/install.sh --demo demo/december-2026.ics   show a made-up calendar instead of Akonadi
set -euo pipefail
cd "$(dirname "$0")/.."
. scripts/lib.sh

DEST="$HOME/.local/lib/pimevents-reimagined"
CLOCK_SYS=/usr/share/plasma/plasmoids/org.kde.plasma.digitalclock
CLOCK_COPY="$HOME/.local/share/plasma/plasmoids/org.kde.plasma.digitalclock"
DROPIN_DIR="$HOME/.config/systemd/user/plasma-plasmashell.service.d"
DROPIN="$DROPIN_DIR/pimevents-reimagined.conf"
RESTART=1
DEMO=

while [ $# -gt 0 ]; do
    case "$1" in
        --no-restart) RESTART=0 ;;
        --uninstall)
            rm -rf "$DEST" "$DROPIN" "$CLOCK_COPY"
            systemctl --user daemon-reload
            systemctl --user restart plasma-plasmashell.service
            ok "Removed $DEST, $DROPIN and $CLOCK_COPY, plasmashell restarted"
            exit 0 ;;
        --demo)
            [ -f "${2:-}" ] || die "--demo needs an .ics file"
            DEMO="$(realpath "$2")"
            shift ;;
        *) die "unknown option: $1" ;;
    esac
    shift
done

[ -f _build/stage/plugins/plasmacalendarplugins/pimeventsreimagined.so ] || die "nothing staged, run scripts/build.sh first"

# Keep the previous install next to the new one for a quick rollback.
if [ -d "$DEST" ]; then
    rm -rf "$DEST.previous"
    mv "$DEST" "$DEST.previous"
    dim "previous install kept in $DEST.previous"
fi
mkdir -p "$DEST"
cp -a _build/stage/. "$DEST/"

mkdir -p "$DROPIN_DIR"
cat > "$DROPIN" <<CONF
# Written by calendar-events-reimagined scripts/install.sh. Remove with scripts/install.sh --uninstall.
[Service]
Environment=QT_PLUGIN_PATH=$DEST/plugins
Environment=QML_IMPORT_PATH=$DEST/qml
CONF
if [ -n "$DEMO" ]; then
    echo "Environment=PIMEVENTS_REIMAGINED_DEMO=$DEMO" >> "$DROPIN"
    warn "demo mode: the clock shows $DEMO instead of your calendars; run scripts/install.sh again to leave it"
fi
systemctl --user daemon-reload
ok "Installed into $DEST"

# Copy of the digital clock with the fork's event list (task checkboxes).
# Made from the system clock only if its CalendarView.qml is the one the
# patch was written against; otherwise the stock clock stays in use.
if [ "$(sha256sum < "$CLOCK_SYS/contents/ui/CalendarView.qml")" = "$(sha256sum < clock/CalendarView.orig.qml)" ]; then
    rm -rf "$CLOCK_COPY"
    mkdir -p "$(dirname "$CLOCK_COPY")"
    cp -a "$CLOCK_SYS" "$CLOCK_COPY"
    sed "s/@BASE_VERSION@/$(cat clock/base-version)/" clock/CalendarView.qml > "$CLOCK_COPY/contents/ui/CalendarView.qml"
    cp clock/EventCard.qml clock/EventCardBody.qml clock/EntryDetails.qml clock/EntryLinks.qml clock/JoinButton.qml clock/QuickAdd.qml clock/AttendeeChips.qml clock/TimeEditor.qml "$CLOCK_COPY/contents/ui/"
    python3 - "$CLOCK_COPY/metadata.json" "$(sha256sum < clock/CalendarView.orig.qml | cut -d' ' -f1)" <<'PY'
import json, sys
path, sha = sys.argv[1], sys.argv[2]
data = json.load(open(path))
data["X-Reimagined-BasedOnSha256"] = sha
json.dump(data, open(path, "w"), ensure_ascii=False, indent=4)
PY
    ok "Clock copy with task checkboxes installed into $CLOCK_COPY"
else
    rm -rf "$CLOCK_COPY"
    warn "the system digital clock changed (Plasma upgrade?); clock/CalendarView.qml must be rebased on it. Using the stock clock until then."
fi

if [ "$RESTART" = 1 ]; then
    systemctl --user restart plasma-plasmashell.service
    ok "plasmashell restarted"
fi
