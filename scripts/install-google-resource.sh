#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Use the fixed Akonadi Google resource (built by scripts/build-google-resource.sh)
# instead of the system one, without touching system files: the program goes to
# ~/.local/lib/akonadi-google-resource-reimagined, and an agent file in
# ~/.local/share/akonadi/agents (read before /usr/share) points Akonadi at it.
# Accounts, settings and passwords stay as they are.
#   scripts/install-google-resource.sh              install, restart Akonadi
#   scripts/install-google-resource.sh --uninstall  back to the system resource
set -euo pipefail
cd "$(dirname "$0")/.."
. scripts/lib.sh

DEST="$HOME/.local/lib/akonadi-google-resource-reimagined"
AGENTS="${XDG_DATA_HOME:-$HOME/.local/share}/akonadi/agents"
AGENT="$AGENTS/googleresource.desktop"
SYSTEM_AGENT=/usr/share/akonadi/agents/googleresource.desktop
BIN=_build/google-resource/stage/bin/akonadi_google_resource

restart_akonadi() {
    info "Restarting Akonadi so it starts the resource from the new place"
    # Through systemd-cat: Akonadi and its resources keep logging to the journal
    # (started from a script, their output would otherwise go nowhere).
    systemd-cat -t akonadi akonadictl restart || die "akonadictl restart failed; run it by hand and check 'akonadictl status'"
    for _ in $(seq 1 90); do
        akonadictl status 2>/dev/null | grep -q "Akonadi Server: running" && return 0
        sleep 1
    done
    die "Akonadi did not come back within 90 s; see 'akonadictl status' and the journal"
}

# Akonadi already starts the resource from $DEST: a new build only needs that
# one resource restarted, not all of Akonadi.
restart_resource() {
    local ids
    ids=$(qdbus6 org.freedesktop.Akonadi.Control /AgentManager org.freedesktop.Akonadi.AgentManager.agentInstances 2>/dev/null | grep '^akonadi_google_resource_' || true)
    [ -n "$ids" ] || die "no Google account found in Akonadi"
    for id in $ids; do
        info "Restarting $id with the new build"
        qdbus6 org.freedesktop.Akonadi.Control /AgentManager org.freedesktop.Akonadi.AgentManager.restartAgentInstance "$id" >/dev/null \
            || die "restarting $id failed; 'akonadictl restart' does it too"
    done
}

if [ "${1:-}" = "--uninstall" ]; then
    rm -f "$AGENT"
    rm -rf "$DEST" "$DEST.previous"
    restart_akonadi
    ok "Removed $AGENT and $DEST; Akonadi uses the system Google resource again"
    exit 0
fi

[ -x "$BIN" ] || die "nothing built, run scripts/build-google-resource.sh first"
[ -f "$SYSTEM_AGENT" ] || die "$SYSTEM_AGENT not found: is kdepim-runtime installed?"
installed=$(dpkg-query -W -f '${Version}' kdepim-runtime 2>/dev/null || echo unknown)
case "$installed" in
    *24.12.3*) ;;
    *) warn "kdepim-runtime here is $installed, the fix is built from 24.12.3; check that it still matches" ;;
esac

already=0
if [ -f "$AGENT" ] && pgrep -f "$DEST/bin/akonadi_google_resource" >/dev/null; then
    already=1
fi

if [ -d "$DEST" ]; then
    rm -rf "$DEST.previous"
    mv "$DEST" "$DEST.previous"
    dim "previous install kept in $DEST.previous"
fi
mkdir -p "$DEST/bin" "$AGENTS"
cp -a "$BIN" "$DEST/bin/"

# The system agent file with its translations, only Exec changed.
{
    echo "# Written by calendar-events-reimagined scripts/install-google-resource.sh:"
    echo "# the Google resource with the cancelled-occurrence fix. Remove with --uninstall."
    sed "s|^Exec=.*|Exec=$DEST/bin/akonadi_google_resource|" "$SYSTEM_AGENT"
} > "$AGENT"

if [ "$already" = 1 ]; then
    restart_resource
else
    restart_akonadi
fi
sleep 5
if pgrep -af "$DEST/bin/akonadi_google_resource" >/dev/null; then
    ok "The fixed Google resource runs: $(pgrep -af "$DEST/bin/akonadi_google_resource" | head -1)"
else
    warn "the fixed resource is not running yet; 'pgrep -af akonadi_google_resource' shows which one runs"
fi
info "On its first sync it reads each Google calendar in full once (see the journal: org.kde.pim.google.calendar)."
