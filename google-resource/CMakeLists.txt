# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: BSD-3-Clause
#
# The Akonadi Google resource of kdepim-runtime 24.12.3 (resources/google-groupware,
# sources in src/), built on its own with one fix: cancelled occurrences of
# recurring events are kept (see ../docs/decisions.md). Only the resource program
# is built; its settings dialog stays the system one.
cmake_minimum_required(VERSION 3.16)
project(akonadi-google-resource-reimagined VERSION 6.3.3)

set(KF_MIN_VERSION "6.6.0")
find_package(ECM ${KF_MIN_VERSION} CONFIG REQUIRED)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMQtDeclareLoggingCategory)

find_package(Qt6 6.7.0 CONFIG REQUIRED Core DBus Gui Widgets)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS Config CalendarCore Contacts I18n WindowSystem Notifications)
find_package(KPim6Akonadi 6.3.0 CONFIG REQUIRED)
find_package(KPim6AkonadiCalendar 6.3.0 CONFIG REQUIRED)
find_package(KPim6GAPI 6.3.0 CONFIG REQUIRED)
find_package(Qt6Keychain CONFIG REQUIRED)

add_definitions(-DTRANSLATION_DOMAIN=\"akonadi_google_resource\")
# Upstream code as it is: no stricter warnings or casts than upstream builds with.
remove_definitions(-DQT_NO_CAST_FROM_ASCII -DQT_NO_CAST_TO_ASCII -DQT_NO_CAST_FROM_BYTEARRAY -DQT_NO_KEYWORDS)

set(S ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(common_SRCS ${S}/googlesettings.cpp ${S}/googlescopes.cpp)
ecm_qt_declare_logging_category(common_SRCS HEADER googleresource_debug.h IDENTIFIER GOOGLE_LOG CATEGORY_NAME org.kde.pim.google DEFAULT_SEVERITY Info)
ecm_qt_declare_logging_category(common_SRCS HEADER googlecalendar_debug.h IDENTIFIER GOOGLE_CALENDAR_LOG CATEGORY_NAME org.kde.pim.google.calendar DEFAULT_SEVERITY Info)
ecm_qt_declare_logging_category(common_SRCS HEADER googletasks_debug.h IDENTIFIER GOOGLE_TASKS_LOG CATEGORY_NAME org.kde.pim.google.tasks DEFAULT_SEVERITY Info)
ecm_qt_declare_logging_category(common_SRCS HEADER googlepeople_debug.h IDENTIFIER GOOGLE_PEOPLE_LOG CATEGORY_NAME org.kde.pim.google.people DEFAULT_SEVERITY Info)
kconfig_add_kcfg_files(common_SRCS ${S}/settingsbase.kcfgc)
kcfg_generate_dbus_interface(${S}/settingsbase.kcfg org.kde.Akonadi.Google.Settings)
qt_add_dbus_adaptor(common_SRCS ${CMAKE_CURRENT_BINARY_DIR}/org.kde.Akonadi.Google.Settings.xml ${S}/googlesettings.h GoogleSettings)

add_executable(akonadi_google_resource
    ${S}/googleresource.cpp
    ${S}/defaultreminderattribute.cpp
    ${S}/googleresourcestate.cpp
    ${S}/generichandler.cpp
    ${S}/calendarhandler.cpp
    ${S}/taskhandler.cpp
    ${S}/peopleconversionjob.cpp
    ${S}/personhandler.cpp
    ${common_SRCS}
)
target_include_directories(akonadi_google_resource PRIVATE ${S} ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(akonadi_google_resource
    KPim6::AkonadiCalendar
    KPim6::AkonadiCore
    KPim6::AkonadiAgentBase
    KF6::CalendarCore
    KF6::Contacts
    KF6::I18n
    KF6::WindowSystem
    KF6::Notifications
    KPim6::GAPICalendar
    KPim6::GAPIPeople
    KPim6::GAPICore
    KPim6::GAPITasks
    qt6keychain
)
install(TARGETS akonadi_google_resource DESTINATION bin)
