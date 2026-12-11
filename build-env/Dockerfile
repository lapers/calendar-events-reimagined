# Build environment for pimevents-reimagined.
# Debian 13 (trixie) slim base, so the plugin links against exactly the
# library versions the laptop runs. Only build dependencies, no recommends.
FROM debian:trixie-slim
ENV LANG=C.UTF-8

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      ca-certificates cmake ninja-build g++ pkg-config \
      extra-cmake-modules \
      qt6-base-dev qt6-declarative-dev \
      libakonadi-dev libakonadicalendar-dev libkcalendarutils-dev \
      libkf6calendarcore-dev libkf6config-dev libkf6coreaddons-dev \
      libkf6kio-dev libkf6declarative-dev \
 && rm -rf /var/lib/apt/lists/*

# Print the versions that matter, so a build log says what it was built against.
RUN dpkg-query -W -f '${Package} ${Version}\n' libkpim6akonadicore6 libkpim6akonadicalendar6 \
      libkf6calendarcore6 libkf6calendarevents6 libqt6core6t64 > /build-env-versions.txt \
 && cat /build-env-versions.txt
