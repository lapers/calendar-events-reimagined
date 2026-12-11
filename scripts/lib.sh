# Shared helpers: coloured messages only on a terminal, NO_COLOR honoured.
# SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
# SPDX-License-Identifier: GPL-2.0-or-later
if { [ -t 1 ] || [ -n "${FORCE_COLOR:-}" ]; } && [ -z "${NO_COLOR:-}" ]; then
    C_RED=$'\e[31m'; C_YEL=$'\e[33m'; C_GRN=$'\e[32m'; C_DIM=$'\e[2m'; C_OFF=$'\e[0m'
else
    C_RED=; C_YEL=; C_GRN=; C_DIM=; C_OFF=
fi
info() { printf '%s\n' "$*"; }
dim()  { printf '%s%s%s\n' "$C_DIM" "$*" "$C_OFF"; }
ok()   { printf '%s%s%s\n' "$C_GRN" "$*" "$C_OFF"; }
warn() { printf '%swarning: %s%s\n' "$C_YEL" "$*" "$C_OFF" >&2; }
die()  { printf '%serror: %s%s\n' "$C_RED" "$*" "$C_OFF" >&2; exit 1; }
