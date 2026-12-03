# Liquid Settings pages, loaded as plugins: Internet Accounts and Widgets (→ Calendar).
find_package(KF6 6.0 REQUIRED COMPONENTS CoreAddons I18n)
find_package(Qt6 REQUIRED COMPONENTS Widgets DBus)

foreach(page accounts widgets)
    kcoreaddons_add_plugin(liquidsettings_${page} SOURCES ${page}.cpp INSTALL_NAMESPACE "liquidsettings")
    target_link_libraries(liquidsettings_${page} PRIVATE LiquidSettings::Core KF6::CoreAddons KF6::I18n Qt6::Widgets Qt6::DBus)
endforeach()
