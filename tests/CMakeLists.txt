set(LANE_FIXTURE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

# Test executables go to build/bin on every platform. ECM's
# KDECMakeSettings already does this on Linux; macOS builds without ECM,
# where the default is this directory, and then the QML module output
# directories below (tests/<test name>/app/lane) collide with the
# executables of the same name ("ld: open() failed, errno=21 (Is a
# directory)").
if(NOT CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endif()

function(lane_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE lane-core Qt6::Test)
    target_compile_definitions(${name} PRIVATE LANE_FIXTURE_ROOT="${LANE_FIXTURE_ROOT}")
    add_test(NAME ${name} COMMAND ${name})
endfunction()

lane_test(test_url)
lane_test(test_matcher)
lane_test(test_pipeline)
lane_test(test_sandbox)
lane_test(test_discovery)
if(NOT WIN32) # app bundles need the Unix execute bit
    lane_test(test_discovery_mac)
    lane_test(test_profileroots)
endif()
lane_test(test_discovery_win)
lane_test(test_router)
lane_test(test_config)
lane_test(test_hurlimport)
lane_test(test_launcher)
lane_test(test_destination)
lane_test(test_version)
lane_test(test_updatechecker)
lane_test(test_unshorten)
if(NOT WIN32) # built on shell scripts and freedesktop files
    lane_test(test_launch_mac)
    lane_test(test_linux_handler)
endif()

# PickerModel lives in the lane executable, not lane-core, so its test
# compiles the source directly.
add_executable(test_pickermodel test_pickermodel.cpp ${CMAKE_SOURCE_DIR}/src/app/PickerModel.cpp)
target_link_libraries(test_pickermodel PRIVATE lane-core Qt6::Test)
add_test(NAME test_pickermodel COMMAND test_pickermodel)

add_executable(test_targetmodel test_targetmodel.cpp ${CMAKE_SOURCE_DIR}/src/app/TargetModel.cpp)
target_link_libraries(test_targetmodel PRIVATE lane-core Qt6::Test)
add_test(NAME test_targetmodel COMMAND test_targetmodel)

add_executable(test_rulemodel test_rulemodel.cpp ${CMAKE_SOURCE_DIR}/src/app/RuleModel.cpp)
target_link_libraries(test_rulemodel PRIVATE lane-core Qt6::Test)
add_test(NAME test_rulemodel COMMAND test_rulemodel)

if(NOT WIN32) # writes a freedesktop autostart file
    add_executable(test_autostart test_autostart.cpp ${CMAKE_SOURCE_DIR}/src/app/Autostart.cpp)
    target_link_libraries(test_autostart PRIVATE lane-core Qt6::Test)
    add_test(NAME test_autostart COMMAND test_autostart)
endif()

# ClickGate is app-layer ordering logic with no event loop or window, so
# its test compiles the source directly like PickerModel does.
add_executable(test_clickgate test_clickgate.cpp ${CMAKE_SOURCE_DIR}/src/app/ClickGate.cpp)
target_link_libraries(test_clickgate PRIVATE lane-core Qt6::Test)
add_test(NAME test_clickgate COMMAND test_clickgate)

# DefaultBrowserWatcher lives in the lane executable, not lane-core, so
# its test compiles the source directly.
add_executable(test_watchdog test_watchdog.cpp ${CMAKE_SOURCE_DIR}/src/app/DefaultBrowserWatcher.cpp)
target_link_libraries(test_watchdog PRIVATE lane-core Qt6::Test)
add_test(NAME test_watchdog COMMAND test_watchdog)

# SingleInstance lives in the lane executable, so its test compiles the
# source directly. It is cross-platform (XDG_RUNTIME_DIR on Linux,
# confstr temp dir on macOS).
if(LANE_KDE_DESKTOP OR LANE_MAC_DESKTOP OR LANE_WIN_DESKTOP)
    add_executable(test_singleinstance test_singleinstance.cpp ${CMAKE_SOURCE_DIR}/src/app/SingleInstance.cpp
        ${CMAKE_SOURCE_DIR}/src/app/HandoffNotice.cpp)
    target_link_libraries(test_singleinstance PRIVATE lane-core Qt6::Test Qt6::Network Qt6::Widgets)
    add_test(NAME test_singleinstance COMMAND test_singleinstance)

    # UrlEventFilter is a QObject-only filter; the test feeds it fake
    # QFileOpenEvents so it runs on Linux CI too.
    add_executable(test_urlevents test_urlevents.cpp ${CMAKE_SOURCE_DIR}/src/app/UrlEventFilter.cpp)
    target_link_libraries(test_urlevents PRIVATE lane-core Qt6::Test Qt6::Gui)
    add_test(NAME test_urlevents COMMAND test_urlevents)

    add_executable(test_crashlog test_crashlog.cpp ${CMAKE_SOURCE_DIR}/src/app/CrashLog.cpp)
    target_link_libraries(test_crashlog PRIVATE lane-core Qt6::Test)
    add_test(NAME test_crashlog COMMAND test_crashlog)

    add_executable(test_notifymap test_notifymap.cpp)
    target_link_libraries(test_notifymap PRIVATE lane-core Qt6::Test)
    add_test(NAME test_notifymap COMMAND test_notifymap)
    if(LANE_KDE_DESKTOP)
        add_executable(test_kde_actions test_kde_actions.cpp ${CMAKE_SOURCE_DIR}/src/app/DBusActivation.cpp)
        target_link_libraries(test_kde_actions PRIVATE lane-core Qt6::Test Qt6::DBus)
        target_compile_definitions(test_kde_actions PRIVATE LANE_SOURCE_ROOT="${CMAKE_SOURCE_DIR}")
        add_test(NAME test_kde_actions COMMAND test_kde_actions)
    endif()

    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS QuickTest)
    add_executable(test_qml test_qml.cpp)
    target_link_libraries(test_qml PRIVATE laneuiplugin Qt6::QuickTest)
    target_compile_definitions(test_qml PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
    add_test(NAME test_qml COMMAND test_qml)
    set_tests_properties(test_qml PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Fusion")

    # Controller lives in lane-app. These tests construct a real one
    # under offscreen Qt. The app.lane module is compiled into the lane
    # executable, not lane-app, so each test embeds the same QML or
    # Settings/Picker never loads (the build-tree qmldir prefers a qrc
    # path the binary does not have).
    set(_lane_test_qml
        ../src/qml/Picker.qml
        ../src/qml/Hold.qml
        ../src/qml/Settings.qml
        ../src/qml/pages/OverviewPage.qml
        ../src/qml/pages/TargetsPage.qml
        ../src/qml/pages/RulesPage.qml
        ../src/qml/pages/PreferencesPage.qml
    )
    foreach(_qml ${_lane_test_qml})
        get_filename_component(_alias ${_qml} NAME)
        set_source_files_properties(${_qml} PROPERTIES QT_RESOURCE_ALIAS ${_alias})
    endforeach()

    function(lane_add_qml_test name)
        add_executable(${name} ${name}.cpp)
        target_link_libraries(${name} PRIVATE lane-app laneuiplugin Qt6::Test)
        qt_add_qml_module(${name}
            URI app.lane
            VERSION 1.0
            RESOURCE_PREFIX /qt/qml
            OUTPUT_DIRECTORY ${name}/app/lane
            QML_FILES ${_lane_test_qml}
            # The cache would live in "<name>_..", which Windows cannot create.
            NO_CACHEGEN
        )
        if(LANE_KDE_DESKTOP)
            target_link_libraries(${name} PRIVATE Qt6::DBus LayerShellQt::Interface)
        endif()
        if(LANE_MAC_DESKTOP)
            target_link_libraries(${name} PRIVATE
                "-framework AppKit"
                "-framework UserNotifications"
                "-framework ServiceManagement"
                "-framework CoreServices")
        endif()
        add_test(NAME ${name} COMMAND ${name})
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Fusion")
    endfunction()

    # First-run flag + Settings open (#82 area); picker focus/hint
    # gating and Alt+P delegate ids (#57/#83); reload() must never
    # auto-prune dangling remembered hosts (#55).
    lane_add_qml_test(test_firstrun)
    lane_add_qml_test(test_pickerhints)
    lane_add_qml_test(test_remembered)
    # openUrl and argv through routing, picker and hold to a child process.
    lane_add_qml_test(test_clickpath)
    lane_add_qml_test(test_configbackup)
    # Browsers & apps against a real Controller and faked installed browsers.
    # Faked with .desktop files, so not on Windows.
    if(NOT WIN32 AND NOT APPLE) # installs freedesktop browser entries
        lane_add_qml_test(test_targetspage)
    endif()
    lane_add_qml_test(test_rulespage)

    add_executable(test_themeicon test_themeicon.cpp)
    target_link_libraries(test_themeicon PRIVATE lane-app Qt6::Test)
    target_compile_definitions(test_themeicon PRIVATE LANE_SOURCE_ROOT="${CMAKE_SOURCE_DIR}")
    if(LANE_KDE_DESKTOP)
        target_link_libraries(test_themeicon PRIVATE Qt6::DBus LayerShellQt::Interface)
    endif()
    if(LANE_MAC_DESKTOP)
        target_link_libraries(test_themeicon PRIVATE
            "-framework AppKit"
            "-framework UserNotifications"
            "-framework ServiceManagement"
            "-framework CoreServices")
    endif()
    add_test(NAME test_themeicon COMMAND test_themeicon)
    set_tests_properties(test_themeicon PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# Every test above, and any added later, starts unable to see installed browsers.
get_property(_lane_tests DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(_target ${_lane_tests})
    get_target_property(_type ${_target} TYPE)
    if(_type STREQUAL "EXECUTABLE")
        target_sources(${_target} PRIVATE sandbox.cpp)
    endif()
endforeach()
