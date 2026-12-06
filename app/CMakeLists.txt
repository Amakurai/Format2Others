find_package(Qt6 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Qml Svg)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

qt_add_executable(Format2Others
    main.cpp
    bridge/cover_image_provider.hpp
    bridge/cover_image_provider.cpp
    bridge/task_list_model.hpp
    bridge/task_list_model.cpp
    bridge/app_controller.hpp
    bridge/app_controller.cpp
)

qt_add_qml_module(Format2Others
    URI Format2OthersUI
    VERSION 1.0
    QML_FILES
        qml/Theme.qml
        qml/StudioIcon.qml
        qml/StudioSegmented.qml
        qml/StudioSwitch.qml
        qml/StudioSlider.qml
        qml/StudioComboBox.qml
        qml/ToastOverlay.qml
        qml/Main.qml
        qml/DropQueuePane.qml
        qml/ConfigPanel.qml
        qml/TrimAndTargetSection.qml
        qml/MetadataCoverEditor.qml
        qml/MobileNavBar.qml
    RESOURCES
        resources/app_icon.png
)

target_include_directories(Format2Others
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(Format2Others
    PRIVATE
        f2o::core
        Qt6::Core
        Qt6::Gui
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Qml
        Qt6::Svg
        f2o_project_options
)
