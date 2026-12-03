# The desktop calendar widget (Add Widgets → "Calendar").
plasma_add_applet(org.kde.liquidwidgets.calendar
    QML_SOURCES
        main.qml
        AgendaColumn.qml
        MonthGrid.qml
    GENERATE_APPLET_CLASS
)
# The generated plugin class reads metadata.json from here.
target_include_directories(org.kde.liquidwidgets.calendar PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
