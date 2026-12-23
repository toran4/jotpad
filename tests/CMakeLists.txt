find_package(Qt6 REQUIRED COMPONENTS Test)

add_executable(notemodeltest
    tst_notemodel.cpp
    ../src/notemodel.cpp
    ../src/notemodel.h
)
target_include_directories(notemodeltest PRIVATE ../src)
target_link_libraries(notemodeltest PRIVATE
    Qt6::Core
    Qt6::Test
    KF6::ConfigCore
)
add_test(NAME notemodel COMMAND notemodeltest)
set_tests_properties(notemodel PROPERTIES TIMEOUT 20)

add_executable(editorintegrationtest
    tst_editor.cpp
    ../src/notemodel.cpp
    ../src/notemodel.h
)
target_include_directories(editorintegrationtest PRIVATE ../src)
target_compile_definitions(editorintegrationtest PRIVATE
    JOTPAD_TEST_MAIN_QML="${CMAKE_SOURCE_DIR}/qml/Main.qml"
)
target_link_libraries(editorintegrationtest PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Test
    KF6::ConfigCore
    KF6::I18n
)
if(TARGET KF6::I18nQml)
    target_link_libraries(editorintegrationtest PRIVATE KF6::I18nQml)
    target_compile_definitions(editorintegrationtest PRIVATE JOTPAD_HAS_KLOCALIZATION)
endif()
add_test(NAME editor-integration COMMAND editorintegrationtest)
set_tests_properties(editor-integration PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    TIMEOUT 30
)

find_program(XVFB_RUN_EXECUTABLE xvfb-run)
find_program(XDOTOOL_EXECUTABLE xdotool)
if(XVFB_RUN_EXECUTABLE AND XDOTOOL_EXECUTABLE)
    add_test(
        NAME single-instance
        COMMAND "${XVFB_RUN_EXECUTABLE}" -a bash "${CMAKE_CURRENT_SOURCE_DIR}/single-instance.sh" "$<TARGET_FILE:jotpad>"
    )
    set_tests_properties(single-instance PROPERTIES TIMEOUT 60)
else()
    message(STATUS "Single-instance test disabled: install xvfb-run and xdotool to enable it")
endif()
