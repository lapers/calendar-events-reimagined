# Build environment for pimevents-reimagined and the fixed Google resource
# (google-resource/).
# Debian 13 (trixie) slim base, so the plugin links against exactly the
# library versions the laptop runs. Only build dependencies, no recommends.
FROM debian:trixie-slim
ENV LANG=C.UTF-8

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      ca-certificates cmake ninja-build g++ pkg-config xsltproc \
      extra-cmake-modules \
      qt6-base-dev qt6-declarative-dev \
      libakonadi-dev libakonadicalendar-dev libkcalendarutils-dev \
      libkf6calendarcore-dev libkf6config-dev libkf6coreaddons-dev \
      libkf6kio-dev libkf6declarative-dev \
      libkf6i18n-dev libkf6notifications-dev \
      libkgapi-dev qtkeychain-qt6-dev libkf6contacts-dev libkf6windowsystem-dev \
 && rm -rf /var/lib/apt/lists/*

# Print the versions that matter, so a build log says what it was built against.
RUN dpkg-query -W -f '${Package} ${Version}\n' libkpim6akonadicore6 libkpim6akonadicalendar6 \
      libkf6calendarcore6 libkf6calendarevents6 libkpim6gapicalendar6 libqt6core6t64 > /build-env-versions.txt \
 && cat /build-env-versions.txt
