set(CMAKE_AUTOMOC ON)

# Everything except main(), so the tests can use it
add_library(rawaccel-gui-core STATIC
    MainWindow.cpp
    AccelGUI.cpp
    Calculator.cpp
    SettingsManager.cpp
    IpcClient.cpp
    AccelTypePanel.cpp
    DeviceEntries.cpp
    DeviceMenu.cpp
    Options/NumberField.cpp
    Options/OptionWidget.cpp
    Options/LutEditor.cpp
    Charts/ChartXY.cpp
    Charts/AccelCharts.cpp
    Theming/ColorScheme.cpp

    # Validation and device matching have to agree with the daemon
    ../daemon/SettingsLoader.cpp
    ../daemon/DeviceResolver.cpp
)

target_include_directories(rawaccel-gui-core PUBLIC
    ${RAWACCEL_COMMON_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..        # linux/ — allows #include "shared/compat.hpp"
    ${CMAKE_CURRENT_SOURCE_DIR}/../shared # allows #include "compat.hpp" directly
    ${CMAKE_CURRENT_SOURCE_DIR}           # gui/ — allows #include "AccelGUI.hpp" etc.
)

target_link_libraries(rawaccel-gui-core PUBLIC
    Qt6::Widgets
    Qt6::Charts
    Qt6::Network
    nlohmann_json::nlohmann_json
    pthread
)

target_compile_options(rawaccel-gui-core
    PUBLIC  -Wno-changes-meaning
    PRIVATE -Wall -Wextra -Wno-unused-parameter
)

add_executable(rawaccel-gui main.cpp)
target_link_libraries(rawaccel-gui PRIVATE rawaccel-gui-core)

install(TARGETS rawaccel-gui DESTINATION /usr/local/bin)
