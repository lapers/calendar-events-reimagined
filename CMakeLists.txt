# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: BSD-3-Clause
#
# Standalone build of the pimeventsplugin from kdepim-addons (release/24.12),
# forked as "Calendar Events Reimagined".
cmake_minimum_required(VERSION 3.16 FATAL_ERROR)
project(pimevents-reimagined VERSION 24.12.3.1)

set(KF_MIN_VERSION "6.6.0")
find_package(ECM ${KF_MIN_VERSION} CONFIG REQUIRED)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMQtDeclareLoggingCategory)
include(ECMAddTests)
include(FeatureSummary)

find_package(Qt6 6.7.0 CONFIG REQUIRED Core DBus Qml Test)
find_package(KF6CalendarCore ${KF_MIN_VERSION} CONFIG REQUIRED)
find_package(KF6Declarative ${KF_MIN_VERSION} CONFIG REQUIRED) # provides KF6::CalendarEvents
find_package(KF6Config ${KF_MIN_VERSION} CONFIG REQUIRED)
find_package(KF6CoreAddons ${KF_MIN_VERSION} CONFIG REQUIRED)
find_package(KF6KIO ${KF_MIN_VERSION} CONFIG REQUIRED)
find_package(KF6I18n ${KF_MIN_VERSION} CONFIG REQUIRED)
find_package(KF6Notifications ${KF_MIN_VERSION} CONFIG REQUIRED)
find_package(KPim6Akonadi 6.3.0 CONFIG REQUIRED)
find_package(KPim6AkonadiCalendar 6.3.0 CONFIG REQUIRED)
find_package(KPim6CalendarUtils 6.3.0 CONFIG REQUIRED)

# Git revision for the start-up log line; scripts/build.sh passes it in.
set(PIMEVENTS_GIT_REVISION "unknown" CACHE STRING "Git revision of this build")
add_definitions(-DPIMEVENTS_VERSION="${PROJECT_VERSION}" -DPIMEVENTS_GIT_REVISION="${PIMEVENTS_GIT_REVISION}")

add_subdirectory(src)

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
