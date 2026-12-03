add_executable(liquid-calendard main.cpp calendarservice.cpp calendarservice.h googleclient.cpp googleclient.h)
target_compile_definitions(liquid-calendard PRIVATE
    LIQUID_GOOGLE_CLIENT_ID="${GOOGLE_CLIENT_ID}"
    LIQUID_GOOGLE_CLIENT_SECRET="${GOOGLE_CLIENT_SECRET}")
target_link_libraries(liquid-calendard PRIVATE liquidcalendar_common
    Qt6::Core Qt6::DBus Qt6::Network Qt6::NetworkAuth KF6::ConfigCore KF6::I18n Qt6Keychain::Qt6Keychain)
install(TARGETS liquid-calendard ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})

# Started on demand when a client first calls org.liquidde.Calendar.
configure_file(org.liquidde.Calendar.service.in ${CMAKE_CURRENT_BINARY_DIR}/org.liquidde.Calendar.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.liquidde.Calendar.service DESTINATION ${KDE_INSTALL_DBUSSERVICEDIR})
