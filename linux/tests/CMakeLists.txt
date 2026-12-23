add_executable(test_settings
    test_settings.cpp
    ../daemon/SettingsLoader.cpp
    ../daemon/DeviceResolver.cpp
)

target_include_directories(test_settings PRIVATE
    ${RAWACCEL_COMMON_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../daemon
)

target_link_libraries(test_settings PRIVATE nlohmann_json::nlohmann_json)
target_compile_options(test_settings PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-changes-meaning)

add_test(NAME settings COMMAND test_settings)
