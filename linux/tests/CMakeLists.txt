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

if(TARGET rawaccel-gui-core)
    add_executable(test_gui test_gui.cpp ../daemon/IpcServer.cpp)
    target_include_directories(test_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../daemon)
    target_link_libraries(test_gui PRIVATE rawaccel-gui-core)
    add_test(NAME gui COMMAND test_gui)
    set_tests_properties(gui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
