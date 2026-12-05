include(ECMAddTests)
ecm_add_tests(agendatest.cpp googleparsetest.cpp weathertest.cpp LINK_LIBRARIES liquidcalendar_common Qt6::Test)
target_compile_definitions(googleparsetest PRIVATE DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
target_compile_definitions(weathertest PRIVATE DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
