cmake_minimum_required(VERSION 3.20)
project(FaceAttendanceSystem VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Export compile commands for tooling
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(BUILD_TESTS "Build automated tests and benchmark executable" ON)

# Find required dependencies
find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Charts Concurrent Svg)
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs videoio objdetect dnn)
find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

# Compiler warnings
if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Core library (shared between GUI app, tests, and benchmark)
set(CORE_SOURCES
    src/Logger.cpp
    src/Security.cpp
    src/DatabaseManager.cpp
    src/AuthManager.cpp
    src/UserManager.cpp
    src/FaceDetector.cpp
    src/FaceRecognizer.cpp
    src/AttendanceManager.cpp
)

set(CORE_HEADERS
    include/Types.h
    include/Logger.h
    include/Security.h
    include/DatabaseManager.h
    include/AuthManager.h
    include/UserManager.h
    include/FaceDetector.h
    include/FaceRecognizer.h
    include/AttendanceManager.h
)

add_library(fas_core STATIC ${CORE_SOURCES} ${CORE_HEADERS})

target_include_directories(fas_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${OpenCV_INCLUDE_DIRS}
    ${SQLite3_INCLUDE_DIRS}
)

target_link_libraries(fas_core PUBLIC
    ${OpenCV_LIBS}
    SQLite3::SQLite3
    OpenSSL::Crypto
    Threads::Threads
)

# Desktop GUI Application
set(UI_SOURCES
    src/CameraWorker.cpp
    ui/ThemeManager.cpp
    ui/LoginDialog.cpp
    ui/DashboardPage.cpp
    ui/RecognitionPage.cpp
    ui/RegistrationPage.cpp
    ui/UserManagementPage.cpp
    ui/AttendanceRecordsPage.cpp
    ui/ReportsPage.cpp
    ui/SettingsPage.cpp
    ui/MainWindow.cpp
    src/main.cpp
)

set(UI_HEADERS
    include/CameraWorker.h
    ui/ThemeManager.h
    ui/LoginDialog.h
    ui/DashboardPage.h
    ui/RecognitionPage.h
    ui/RegistrationPage.h
    ui/UserManagementPage.h
    ui/AttendanceRecordsPage.h
    ui/ReportsPage.h
    ui/SettingsPage.h
    ui/MainWindow.h
)

if(WIN32)
    add_executable(${PROJECT_NAME} WIN32 ${UI_SOURCES} ${UI_HEADERS})
else()
    add_executable(${PROJECT_NAME} ${UI_SOURCES} ${UI_HEADERS})
endif()

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/ui
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    fas_core
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Charts
    Qt6::Concurrent
    Qt6::Svg
)

# Copy runtime assets next to executable (database schema & models directory reference)
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${PROJECT_NAME}>/database"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/database/schema.sql"
        "$<TARGET_FILE_DIR:${PROJECT_NAME}>/database/schema.sql"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${PROJECT_NAME}>/models"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${PROJECT_NAME}>/exports"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${PROJECT_NAME}>/data"
)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/models/yunet.onnx")
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/models/yunet.onnx"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/models/yunet.onnx"
    )
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/models/sface.onnx")
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/models/sface.onnx"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/models/sface.onnx"
    )
endif()

# Tests and benchmarks
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
