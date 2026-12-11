#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Calendar Events Reimagined contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Build pimevents-reimagined inside a Debian 13 slim container and run the tests.
# Result: _build/stage/ holds plugins/ and qml/ ready for scripts/install.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
. scripts/lib.sh

IMAGE=pimevents-reimagined-build:trixie
REV=$(git rev-parse --short HEAD 2>/dev/null || echo unknown)
git diff --quiet HEAD -- src CMakeLists.txt 2>/dev/null || REV="$REV-dirty"

info "Building build image $IMAGE"
docker build -q -t "$IMAGE" build-env >/dev/null || die "docker build of $IMAGE failed (see build-env/Dockerfile)"
dim "$(docker run --rm "$IMAGE" cat /build-env-versions.txt)"

mkdir -p _build
info "Configuring and building revision $REV"
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD:/src" -w /src "$IMAGE" bash -euo pipefail -c "
    cmake -S . -B _build/cmake -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=ON \
          -DPIMEVENTS_GIT_REVISION=$REV \
          -DCMAKE_INSTALL_PREFIX=/ -DKDE_INSTALL_PLUGINDIR=plugins -DKDE_INSTALL_QMLDIR=qml >/dev/null
    cmake --build _build/cmake
    QT_QPA_PLATFORM=offscreen ctest --test-dir _build/cmake --output-on-failure
    rm -rf _build/stage
    DESTDIR=/src/_build/stage cmake --install _build/cmake >/dev/null
" || die "build or tests failed for revision $REV (log above)"

ok "Built $REV into _build/stage"
dim "$(cd _build/stage && find . -type f | sort)"
