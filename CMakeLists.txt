cmake_minimum_required(VERSION 3.16)
project(DontKillMe VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(DontKillMe WIN32
    src/main.c
    src/app.c
    src/tray.c
    src/settings.c
    src/battery.c
    src/policy.c
    src/model.c
    src/backends/controller.c
    src/backends/null_backend.c
    src/backends/vendor_stub.c
)

target_compile_definitions(DontKillMe PRIVATE
    _WIN32_WINNT=0x0600
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if(MSVC)
    target_compile_options(DontKillMe PRIVATE /W4)
else()
    target_compile_options(DontKillMe PRIVATE -Wall -Wextra -Wpedantic)
endif()

target_link_libraries(DontKillMe PRIVATE user32 shell32 advapi32)
