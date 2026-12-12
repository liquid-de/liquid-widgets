# The desktop clock widget (Add Widgets → "Liquid Clock"): the lock screen's glass clock.
plasma_add_applet(org.kde.liquidwidgets.clock
    QML_SOURCES
        main.qml
        ClockFace.qml
        GlassText.qml
        GlassMaterial.qml
    GENERATE_APPLET_CLASS
)
# The generated plugin class reads metadata.json from here.
target_include_directories(org.kde.liquidwidgets.clock PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
