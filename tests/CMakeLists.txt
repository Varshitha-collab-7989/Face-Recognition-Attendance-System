add_executable(fas_tests
    test_main.cpp
)

target_include_directories(fas_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(fas_tests PRIVATE
    fas_core
)

add_test(NAME FaceAttendanceCoreTests COMMAND fas_tests)

add_executable(fas_benchmark
    benchmark_recognition.cpp
)

target_include_directories(fas_benchmark PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(fas_benchmark PRIVATE
    fas_core
)

add_executable(fas_registration_ui_test
    test_registration_ui.cpp
    ${CMAKE_SOURCE_DIR}/ui/RegistrationPage.cpp
    ${CMAKE_SOURCE_DIR}/ui/RegistrationPage.h
)

target_include_directories(fas_registration_ui_test PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/ui
)

target_link_libraries(fas_registration_ui_test PRIVATE
    fas_core
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

add_test(NAME RegistrationButtonIntegrationTest COMMAND fas_registration_ui_test)
set_tests_properties(RegistrationButtonIntegrationTest PROPERTIES
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
