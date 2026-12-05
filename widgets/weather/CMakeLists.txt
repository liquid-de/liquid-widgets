# The desktop weather widget (Add Widgets → "Liquid Weather").
plasma_add_applet(org.kde.liquidwidgets.weather
    QML_SOURCES
        main.qml
        SkyBackground.qml
    GENERATE_APPLET_CLASS
)
# The generated plugin class reads metadata.json from here.
target_include_directories(org.kde.liquidwidgets.weather PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
