# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: BSD-3-Clause

add_definitions (-DTRANSLATION_DOMAIN=\"pimeventsplugin\")
if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
ecm_qt_declare_logging_category(loggingcategory_SRCS
    HEADER pimeventsplugin_debug.h
    IDENTIFIER PIMEVENTSPLUGIN_LOG
    CATEGORY_NAME org.kde.pim.pimeventsreimagined
    DEFAULT_SEVERITY Info
    DESCRIPTION "Calendar Events Reimagined (Plasma calendar plugin)"
)

kcoreaddons_add_plugin(pimeventsreimagined INSTALL_NAMESPACE plasmacalendarplugins)
target_sources(pimeventsreimagined PRIVATE
    pimeventsplugin.cpp
    akonadipimdatasource.cpp
    eventdatavisitor.cpp
    settingschangenotifier.cpp
    eventmodel.cpp
    diagnostics.cpp
    demopimdatasource.cpp
    ${loggingcategory_SRCS}
    pimeventsplugin.h
    akonadipimdatasource.h
    eventdatavisitor.h
    settingschangenotifier.h
    eventmodel.h
    diagnostics.h
)

if(COMPILE_WITH_UNITY_CMAKE_SUPPORT)
    set_target_properties(pimeventsreimagined PROPERTIES UNITY_BUILD ON)
endif()

target_link_libraries(pimeventsreimagined
    Qt::Core
    KPim6::AkonadiCore
    KPim6::AkonadiCalendar
    KF6::CalendarCore
    KF6::CalendarEvents
    KF6::ConfigCore
    KF6::KIOCore
)



######################### NEXT TARGET #######################33

add_library(pimcalendarsreimaginedplugin SHARED)

target_sources(pimcalendarsreimaginedplugin PRIVATE
    pimcalendarsplugin.cpp
    pimcalendarsmodel.cpp
    settingschangenotifier.cpp
    taskactions.cpp
    accountwatch.cpp
    diagnostics.cpp
    ${loggingcategory_SRCS}
    pimcalendarsmodel.h
    accountwatch.h
    accountproblems.h
    dateformats.h
    settingschangenotifier.h
    taskactions.h
    taskregistry.h
    itemedits.h
    meetinglinks.h
    descriptiontext.h
    entrytext.h
    quickadd.h
)
target_link_libraries(pimcalendarsreimaginedplugin
    Qt::Core
    Qt::DBus
    Qt::Qml
    KF6::I18n
    KF6::Notifications
    KPim6::AkonadiCore
    KPim6::AkonadiCalendar
    KPim6::CalendarUtils
    KF6::CalendarCore
    KF6::ConfigCore
)
if(COMPILE_WITH_UNITY_CMAKE_SUPPORT)
    set_target_properties(pimcalendarsreimaginedplugin PROPERTIES UNITY_BUILD ON)
endif()
install(TARGETS pimcalendarsreimaginedplugin
    DESTINATION ${KDE_INSTALL_QMLDIR}/org/kde/plasma/PimCalendarsReimagined
)
install(FILES qmldir
    DESTINATION ${KDE_INSTALL_QMLDIR}/org/kde/plasma/PimCalendarsReimagined
)
install(FILES PimEventsConfig.qml
    DESTINATION ${KDE_INSTALL_PLUGINDIR}/plasmacalendarplugins/pimeventsreimagined
)
