cmake_minimum_required(VERSION 3.21)
project(time_remainder LANGUAGES CXX RC)

if(NOT MSVC)
    message(FATAL_ERROR "Time Remainder builds with the Microsoft C++ compiler.")
endif()

# The C and C++ runtime is linked in, so the program is one file that needs nothing installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CHROME_GUI_BUILD_DEMO OFF)
add_subdirectory(third_party/chrome_gui EXCLUDE_FROM_ALL)

add_library(time_core STATIC
    src/core/audio.cpp
    src/core/audio_backends.cpp
    src/core/i18n.cpp
    src/core/runner.cpp
    src/core/scheduler.cpp
    src/core/store.cpp)
target_compile_definitions(time_core PUBLIC UNICODE _UNICODE)
target_compile_options(time_core PUBLIC /utf-8 /W4 /permissive-)
target_link_libraries(time_core PUBLIC winmm ole32 mfplat mfreadwrite mfuuid delayimp)
# Media Foundation is missing on some editions of Windows, so it is loaded only when used.
target_link_options(time_core PUBLIC /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll)

add_executable(TimeRemainder WIN32
    src/app.cpp
    src/main.cpp
    src/ui/edit_page.cpp
    src/ui/history_page.cpp
    src/ui/home_page.cpp
    src/ui/page.cpp
    src/ui/tour.cpp
    res/app.rc)
target_link_libraries(TimeRemainder PRIVATE time_core chrome::gui comdlg32 shell32 advapi32 ole32)
# The manifest comes from the resource script.
target_link_options(TimeRemainder PRIVATE /MANIFEST:NO)

include(CTest)

if(BUILD_TESTING)
    add_executable(time_tests tests/tests.cpp)
    target_link_libraries(time_tests PRIVATE time_core)
    add_test(NAME time_tests COMMAND time_tests)
endif()
