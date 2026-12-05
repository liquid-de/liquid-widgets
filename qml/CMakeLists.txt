# The QML module org.kde.liquidcalendar, used by the calendar widget and the Liquid Shell top bar.
ecm_add_qml_module(liquidcalendarplugin URI org.kde.liquidcalendar GENERATE_PLUGIN_SOURCE)
target_sources(liquidcalendarplugin PRIVATE calendarmodel.cpp calendarmodel.h)
target_link_libraries(liquidcalendarplugin PRIVATE liquidcalendar_common
    Qt6::Core Qt6::Qml Qt6::DBus KF6::ConfigCore)
ecm_finalize_qml_module(liquidcalendarplugin DESTINATION ${KDE_INSTALL_QMLDIR})
add_subdirectory(weather)
