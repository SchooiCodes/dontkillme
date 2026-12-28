cmake_minimum_required(VERSION 3.16)
project(DontKillMe VERSION 0.5.0 LANGUAGES C RC)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# windres resolves the manifest path relative to the build directory.
set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} -I${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(DontKillMe WIN32
    src/main.c
    src/app.c
    src/tray.c
    src/settings.c
    src/selftest.c
    src/autostart.c
    src/battery.c
    src/policy.c
    src/restore_policy.c
    src/write_policy.c
    src/thresholds.c
    src/autostop.c
    src/model.c
    src/snapshot.c
    src/log_policy.c
    src/backends/controller.c
    src/backends/null_backend.c
    src/backends/dell_wmi_backend.c
    src/backends/result.c
    src/backends/params.c
    src/app.rc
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

target_link_libraries(DontKillMe PRIVATE user32 shell32 advapi32 ole32 oleaut32)

enable_testing()

function(add_dkm_test name)
    add_executable(${name} ${ARGN})
    target_compile_definitions(${name} PRIVATE
        _WIN32_WINNT=0x0600
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_dkm_test(test_policy tests/test_policy.c src/policy.c src/model.c)
add_dkm_test(test_write_policy tests/test_write_policy.c src/write_policy.c)
add_dkm_test(test_wmi_result tests/test_wmi_result.c src/backends/result.c)
add_dkm_test(test_params tests/test_params.c src/backends/params.c)
add_dkm_test(test_thresholds tests/test_thresholds.c src/thresholds.c src/policy.c src/model.c)
add_dkm_test(test_autostop tests/test_autostop.c src/autostop.c src/model.c)
add_dkm_test(test_settings tests/test_settings.c src/settings.c src/thresholds.c src/model.c)
add_dkm_test(test_snapshot tests/test_snapshot.c src/snapshot.c src/policy.c src/model.c)
add_dkm_test(test_log_policy tests/test_log_policy.c src/log_policy.c src/autostop.c src/model.c)
add_dkm_test(test_hist_load tests/test_hist_load.c src/autostop.c src/model.c)
add_dkm_test(test_restore
    tests/test_restore.c
    src/restore_policy.c
    src/backends/controller.c
    src/backends/null_backend.c
    src/backends/dell_wmi_backend.c
    src/backends/result.c
    src/backends/params.c
    src/thresholds.c
    src/settings.c
    src/model.c
)
target_link_libraries(test_restore PRIVATE ole32 oleaut32 user32 shell32 advapi32)
add_dkm_test(test_app
    tests/test_app.c
    src/app.c
    src/policy.c
    src/restore_policy.c
    src/write_policy.c
    src/thresholds.c
    src/autostop.c
    src/log_policy.c
    src/snapshot.c
    src/settings.c
    src/model.c
    src/backends/controller.c
    src/backends/null_backend.c
    src/backends/dell_wmi_backend.c
    src/backends/result.c
    src/backends/params.c
)
target_link_libraries(test_app PRIVATE ole32 oleaut32 user32 shell32 advapi32)
