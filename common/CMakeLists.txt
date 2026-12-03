# Shared by the daemon, the QML module and the tests: event JSON, Google parsing, agenda rules.
add_library(liquidcalendar_common STATIC calendarevent.cpp calendarevent.h)
set_target_properties(liquidcalendar_common PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(liquidcalendar_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(liquidcalendar_common PUBLIC Qt6::Core KF6::I18n)
