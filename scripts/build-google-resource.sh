#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Build the fixed Akonadi Google resource (google-resource/) in the same Debian 13
# container as the plugin. Result: _build/google-resource/stage/bin/akonadi_google_resource,
# ready for scripts/install-google-resource.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
. scripts/lib.sh

IMAGE=pimevents-reimagined-build:trixie
info "Building build image $IMAGE"
docker build -q -t "$IMAGE" build-env >/dev/null || die "docker build of $IMAGE failed (see build-env/Dockerfile)"
dim "$(docker run --rm "$IMAGE" cat /build-env-versions.txt)"

info "Building the Google resource (kdepim-runtime 24.12.3 with the cancelled-occurrence fix)"
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD:/src" -w /src "$IMAGE" bash -euo pipefail -c "
    cmake -S google-resource -B _build/google-resource/cmake -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX=/ >/dev/null
    cmake --build _build/google-resource/cmake
    rm -rf _build/google-resource/stage
    DESTDIR=/src/_build/google-resource/stage cmake --install _build/google-resource/cmake >/dev/null
" || die "build of the Google resource failed (log above)"
ok "Built _build/google-resource/stage/bin/akonadi_google_resource"
