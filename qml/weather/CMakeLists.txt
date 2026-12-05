# The QML module org.kde.liquidweather (WeatherModel), used by the weather widget.
ecm_add_qml_module(liquidweatherplugin URI org.kde.liquidweather GENERATE_PLUGIN_SOURCE)
target_sources(liquidweatherplugin PRIVATE weathermodel.cpp weathermodel.h)
target_link_libraries(liquidweatherplugin PRIVATE liquidcalendar_common
    Qt6::Core Qt6::Qml Qt6::Network KF6::ConfigCore)
ecm_finalize_qml_module(liquidweatherplugin DESTINATION ${KDE_INSTALL_QMLDIR})
