cmake_minimum_required(VERSION 3.24)

project(MotionBridge VERSION 2.3.0 LANGUAGES CXX)

option(MOTION_BRIDGE_BUILD_GUI "Build the Qt Quick desktop application" ON)
option(MOTION_BRIDGE_BUILD_TESTS "Build core regression tests" ON)
set(MOTION_BRIDGE_TEST_NAMES)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(motion_bridge_core
    src/core/contact_router.cpp
    src/core/virtual_reference.cpp
    src/core/functional_target_selector.cpp
    src/core/motion_engine.cpp
    src/core/motion_timeline.cpp
    src/core/output_signal_processor.cpp
    src/core/release_version.cpp
    src/core/tcode.cpp
)
target_include_directories(motion_bridge_core PUBLIC include)
target_compile_features(motion_bridge_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(motion_bridge_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(motion_bridge_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MOTION_BRIDGE_BUILD_TESTS)
    enable_testing()
    add_executable(contact_router_tests tests/contact_router_tests.cpp)
    target_link_libraries(contact_router_tests PRIVATE motion_bridge_core)
    add_test(NAME contact_router_tests COMMAND contact_router_tests)
    list(APPEND MOTION_BRIDGE_TEST_NAMES contact_router_tests)
    add_executable(virtual_reference_tests tests/virtual_reference_tests.cpp)
    target_link_libraries(virtual_reference_tests PRIVATE motion_bridge_core)
    add_test(NAME virtual_reference_tests COMMAND virtual_reference_tests)
    list(APPEND MOTION_BRIDGE_TEST_NAMES virtual_reference_tests)
    add_executable(motion_bridge_core_tests tests/core_tests.cpp)
    target_link_libraries(motion_bridge_core_tests PRIVATE motion_bridge_core)
    add_test(NAME motion_bridge_core_tests COMMAND motion_bridge_core_tests)
    list(APPEND MOTION_BRIDGE_TEST_NAMES motion_bridge_core_tests)
    add_executable(vaginal_contact_tests tests/vaginal_contact_tests.cpp)
    target_link_libraries(vaginal_contact_tests PRIVATE motion_bridge_core)
    add_test(NAME vaginal_contact_tests COMMAND vaginal_contact_tests)
    list(APPEND MOTION_BRIDGE_TEST_NAMES vaginal_contact_tests)
    add_executable(contact_model_tests tests/contact_model_tests.cpp)
    target_link_libraries(contact_model_tests PRIVATE motion_bridge_core)
    add_test(NAME contact_model_tests COMMAND contact_model_tests)
    list(APPEND MOTION_BRIDGE_TEST_NAMES contact_model_tests)
    add_executable(motion_timeline_tests tests/motion_timeline_tests.cpp)
    target_link_libraries(motion_timeline_tests PRIVATE motion_bridge_core)
    add_test(NAME motion_timeline_tests COMMAND motion_timeline_tests)
    list(APPEND MOTION_BRIDGE_TEST_NAMES motion_timeline_tests)
    add_executable(release_version_tests tests/release_version_tests.cpp)
    target_link_libraries(release_version_tests PRIVATE motion_bridge_core)
    add_test(NAME release_version_tests COMMAND release_version_tests)
    list(APPEND MOTION_BRIDGE_TEST_NAMES release_version_tests)
endif()

if(MOTION_BRIDGE_BUILD_GUI)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui LinguistTools Network Quick Quick3D SerialPort WebSockets)
    qt_standard_project_setup(REQUIRES 6.8)

    qt_add_executable(MotionBridge
        src/app/main.cpp
        src/app/window_material.hpp
        src/app/window_material.cpp
        src/app/motion_bridge_controller.hpp
        src/app/motion_bridge_controller.cpp
        src/app/motion_bridge_settings.hpp
        src/app/motion_bridge_settings.cpp
        src/app/language_controller.hpp
        src/app/language_controller.cpp
        src/app/realtime_pipeline.hpp
        src/app/realtime_pipeline.cpp
        src/app/device_router.hpp
        src/app/intiface_protocol.hpp
        src/app/intiface_protocol.cpp
        src/app/obj_geometry.hpp
        src/app/obj_geometry.cpp
        src/app/skeleton_stream_input.cpp
        src/app/skeleton_stream_input.hpp
        src/app/device_router.cpp
    )
    if(WIN32)
        # Generate the Windows version resource from the project version so
        # Explorer's file/product version always follows a release bump.
        set(MOTION_BRIDGE_WINDOWS_RESOURCE "${CMAKE_CURRENT_BINARY_DIR}/motion-bridge.rc")
        set(MOTION_BRIDGE_WINDOWS_ICON "${CMAKE_CURRENT_BINARY_DIR}/motion-bridge.ico")
        configure_file(
            assets/icons/motion-bridge.rc
            "${MOTION_BRIDGE_WINDOWS_RESOURCE}"
            @ONLY
        )
        configure_file(
            assets/icons/motion-bridge.ico
            "${MOTION_BRIDGE_WINDOWS_ICON}"
            COPYONLY
        )
    endif()
    if(WIN32 AND MINGW)
        # CMake's default MinGW RC rule passes the absolute source path to
        # windres. windres then loses the quotes while invoking its
        # preprocessor when the workspace path contains spaces. Compile from
        # the icon directory with a relative input name so portable checkout
        # paths remain supported.
        set(MOTION_BRIDGE_ICON_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/motion-bridge-icon.o")
        add_custom_command(
            OUTPUT "${MOTION_BRIDGE_ICON_OBJECT}"
            COMMAND "${CMAKE_RC_COMPILER}"
                    -i motion-bridge.rc
                    -o motion-bridge-icon.o
                    -O coff
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
            DEPENDS
                "${MOTION_BRIDGE_WINDOWS_RESOURCE}"
                "${MOTION_BRIDGE_WINDOWS_ICON}"
            VERBATIM
        )
        set_source_files_properties(
            "${MOTION_BRIDGE_ICON_OBJECT}"
            PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE
        )
        target_sources(MotionBridge PRIVATE "${MOTION_BRIDGE_ICON_OBJECT}")
    elseif(WIN32)
        target_sources(MotionBridge PRIVATE "${MOTION_BRIDGE_WINDOWS_RESOURCE}")
    endif()
    qt_add_qml_module(MotionBridge
        URI MotionBridge.App
        VERSION 1.0
        QML_FILES
            qml/Main.qml
            qml/WorkbenchTheme.qml
            qml/WorkbenchControls.qml
            qml/WorkbenchChoiceBox.qml
            qml/NavigationIcon.qml
            qml/FluentIcon.qml
            qml/AcrylicSurface.qml
            assets/icons/fluent/FluentIcons.js
            qml/WorkbenchText.js
            qml/RuntimePage.qml
            qml/AxisWaveformChart.qml
            qml/SourcePage.qml
            qml/AxesPage.qml
            qml/AxisEditor.qml
            qml/SmartLimitEditor.qml
            qml/DevicePage.qml
            qml/SettingsPage.qml
            qml/PreviewWindow.qml
            qml/PreviewPanel.qml
            qml/ContactControl.qml
            qml/AppScrollBar.qml
            qml/AppToolTip.qml
            qml/LinkRod.qml
            qml/OsrPreview.qml
        RESOURCES
            assets/models/sr6/base.obj
            assets/models/sr6/lid.obj
            assets/models/sr6/receiver.obj
            assets/models/sr6/arm.obj
            assets/models/sr6/left-pitcher.obj
            assets/models/sr6/right-pitcher.obj
            assets/models/sr6/main-arm-servos.obj
            assets/models/sr6/case.obj
            assets/models/sr6/LICENSE-osr-emu.txt
            assets/icons/motion-bridge.svg
            assets/icons/fluent/LICENSE.txt
    )
    target_include_directories(MotionBridge PRIVATE include)
    # Developer-only offline analysis. No DeviceRouter or hardware transport.
    add_executable(motion_capture_replay EXCLUDE_FROM_ALL
        tools/motion_capture_replay.cpp
        src/app/skeleton_stream_input.cpp src/app/skeleton_stream_input.hpp)
    set_target_properties(motion_capture_replay PROPERTIES AUTOMOC ON)
    target_include_directories(motion_capture_replay PRIVATE include src/app)
    target_link_libraries(motion_capture_replay PRIVATE motion_bridge_core Qt6::Core Qt6::Network)
    if(MOTION_BRIDGE_BUILD_TESTS)
        add_executable(development_capture_tests tests/development_capture_tests.cpp)
        target_include_directories(development_capture_tests PRIVATE src/app)
        target_link_libraries(development_capture_tests PRIVATE Qt6::Core)
        add_test(NAME development_capture_tests COMMAND development_capture_tests)
        list(APPEND MOTION_BRIDGE_TEST_NAMES development_capture_tests)
    endif()
    target_link_libraries(MotionBridge PRIVATE
        motion_bridge_core Qt6::Core Qt6::Gui Qt6::Network Qt6::Quick Qt6::Quick3D Qt6::SerialPort Qt6::WebSockets
    )
    target_compile_definitions(MotionBridge PRIVATE MOTION_BRIDGE_VERSION="${PROJECT_VERSION}")
    if(WIN32)
        target_link_libraries(MotionBridge PRIVATE dwmapi)
    endif()
    if(MOTION_BRIDGE_BUILD_TESTS)
        add_executable(portable_settings_tests tests/portable_settings_tests.cpp src/app/motion_bridge_settings.cpp)
        target_include_directories(portable_settings_tests PRIVATE src/app)
        target_link_libraries(portable_settings_tests PRIVATE Qt6::Core)
        add_test(NAME portable_settings_tests COMMAND portable_settings_tests)
        list(APPEND MOTION_BRIDGE_TEST_NAMES portable_settings_tests)
        add_executable(intiface_protocol_tests
            tests/intiface_protocol_tests.cpp
            src/app/intiface_protocol.hpp
            src/app/intiface_protocol.cpp
        )
        target_include_directories(intiface_protocol_tests PRIVATE src/app)
        target_link_libraries(intiface_protocol_tests PRIVATE Qt6::Core)
        add_test(NAME intiface_protocol_tests COMMAND intiface_protocol_tests)
        list(APPEND MOTION_BRIDGE_TEST_NAMES intiface_protocol_tests)
        add_executable(device_router_state_tests
            tests/device_router_state_tests.cpp
            src/app/device_router.hpp
            src/app/device_router.cpp
            src/app/intiface_protocol.hpp
            src/app/intiface_protocol.cpp
        )
        target_include_directories(device_router_state_tests PRIVATE include src/app)
        target_link_libraries(device_router_state_tests PRIVATE
            motion_bridge_core Qt6::Core Qt6::Network Qt6::SerialPort Qt6::WebSockets
        )
        add_test(NAME device_router_state_tests COMMAND device_router_state_tests)
        list(APPEND MOTION_BRIDGE_TEST_NAMES device_router_state_tests)
        add_executable(realtime_pipeline_routing_tests
            tests/realtime_pipeline_routing_tests.cpp
            src/app/realtime_pipeline.hpp
            src/app/realtime_pipeline.cpp
            src/app/skeleton_stream_input.hpp
            src/app/skeleton_stream_input.cpp
            src/app/device_router.hpp
            src/app/device_router.cpp
            src/app/intiface_protocol.hpp
            src/app/intiface_protocol.cpp
            src/app/motion_bridge_settings.hpp
            src/app/motion_bridge_settings.cpp
        )
        target_include_directories(realtime_pipeline_routing_tests PRIVATE include src/app)
        target_link_libraries(realtime_pipeline_routing_tests PRIVATE
            motion_bridge_core Qt6::Core Qt6::Network Qt6::SerialPort Qt6::WebSockets
        )
        add_test(NAME realtime_pipeline_routing_tests COMMAND realtime_pipeline_routing_tests)
        list(APPEND MOTION_BRIDGE_TEST_NAMES realtime_pipeline_routing_tests)
        add_executable(input_protocol_tests
            tests/input_protocol_tests.cpp
            src/app/skeleton_stream_input.hpp
            src/app/skeleton_stream_input.cpp
        )
        target_include_directories(input_protocol_tests PRIVATE include src/app)
        target_link_libraries(input_protocol_tests PRIVATE motion_bridge_core Qt6::Core Qt6::Network)
        target_compile_definitions(input_protocol_tests PRIVATE
            MOTION_BRIDGE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
        add_test(NAME input_protocol_tests COMMAND input_protocol_tests)
        list(APPEND MOTION_BRIDGE_TEST_NAMES input_protocol_tests)
        get_target_property(MOTION_BRIDGE_QMAKE_PATH Qt6::qmake IMPORTED_LOCATION)
        get_filename_component(MOTION_BRIDGE_QT_BIN_DIR "${MOTION_BRIDGE_QMAKE_PATH}" DIRECTORY)
        find_program(MOTION_BRIDGE_QML_TEST_RUNNER NAMES qmltestrunner HINTS "${MOTION_BRIDGE_QT_BIN_DIR}")
        if(MOTION_BRIDGE_QML_TEST_RUNNER)
            add_test(NAME workbench_ui_tests
                COMMAND "${MOTION_BRIDGE_QML_TEST_RUNNER}"
                    -input "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui"
                    -o "${CMAKE_CURRENT_BINARY_DIR}/workbench-ui-results.txt,txt")
            set_tests_properties(workbench_ui_tests PROPERTIES
                WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=FluentWinUI3;QT_FORCE_STDERR_LOGGING=1")
        endif()
    endif()
    if(WIN32)
        target_link_libraries(MotionBridge PRIVATE Dbghelp)
    endif()
    qt_add_translations(
        TARGETS MotionBridge
        IMMEDIATE_CALL
        TS_FILES translations/motion_bridge_zh_CN.ts
        RESOURCE_PREFIX /i18n
        LUPDATE_OPTIONS -no-obsolete
    )
    set_target_properties(MotionBridge PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

if(MOTION_BRIDGE_BUILD_TESTS)
    # Tests use assert for checks and fixture setup; keep them active in Release.
    foreach(test_target IN LISTS MOTION_BRIDGE_TEST_NAMES)
        if(MSVC)
            target_compile_options(${test_target} PRIVATE /UNDEBUG)
        else()
            target_compile_options(${test_target} PRIVATE -UNDEBUG)
        endif()
    endforeach()
endif()

if(MOTION_BRIDGE_BUILD_TESTS AND WIN32 AND MINGW)
    # Make every test self-contained with respect to the compiler and Qt
    # runtimes. CTest can then start binaries without relying on the caller's
    # PATH, which also prevents Windows missing-DLL dialogs.
    get_filename_component(MOTION_BRIDGE_MINGW_RUNTIME_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(MOTION_BRIDGE_TEST_ENVIRONMENT
        "PATH=path_list_prepend:${MOTION_BRIDGE_MINGW_RUNTIME_DIR}"
    )
    if(MOTION_BRIDGE_BUILD_GUI)
        list(APPEND MOTION_BRIDGE_TEST_ENVIRONMENT
            "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        )
    endif()
    set_tests_properties(${MOTION_BRIDGE_TEST_NAMES} PROPERTIES
        ENVIRONMENT_MODIFICATION "${MOTION_BRIDGE_TEST_ENVIRONMENT}"
    )
endif()
