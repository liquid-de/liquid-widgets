cmake_minimum_required(VERSION 3.25)
project(liquid-widgets VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMQmlModule)
include(FeatureSummary)

find_package(Qt6 6.9 REQUIRED COMPONENTS Core Gui Qml Quick DBus Network NetworkAuth Test)
find_package(KF6 6.0 REQUIRED COMPONENTS Config CoreAddons I18n)
find_package(Qt6Keychain REQUIRED)
find_package(Plasma 6.0 REQUIRED)
# Optional: the Internet Accounts and Widgets pages for Liquid Settings.
find_package(LiquidSettings)
set_package_properties(LiquidSettings PROPERTIES TYPE OPTIONAL
    PURPOSE "Internet Accounts and Widgets pages in Liquid Settings")

# Google's OAuth client for "Desktop app" sign-in (see README). Can also be set at runtime in
# ~/.config/liquidcalendarrc [Google] ClientId/ClientSecret.
set(GOOGLE_CLIENT_ID "" CACHE STRING "Google OAuth client ID (Desktop app)")
set(GOOGLE_CLIENT_SECRET "" CACHE STRING "Google OAuth client secret of that client")

add_compile_definitions(TRANSLATION_DOMAIN="liquid-widgets")

add_subdirectory(common)
add_subdirectory(daemon)
add_subdirectory(qml)
add_subdirectory(widgets/calendar)
add_subdirectory(widgets/weather)
add_subdirectory(widgets/clock)
if(LiquidSettings_FOUND)
    add_subdirectory(settings)
endif()
if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
