cmake_minimum_required(VERSION 3.21)
project(ScreenShift VERSION 1.0.0 LANGUAGES CXX RC)
add_executable(ScreenShift WIN32
    native.cpp native.rc app.rc system_theme.cpp displays.cpp audio.cpp
    devices.h language.h amd.h system_theme.h profile_devices.h device_editor.h
    appearance.h controls.h glyphs.h paint_buffer.h profile_editor.h traymenu.h)
set_property(TARGET ScreenShift PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
string(REPLACE "/O2" "/O1" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
set_property(SOURCE app.rc PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/icons/ScreenShift.ico;${CMAKE_CURRENT_SOURCE_DIR}/icons/ScreenShift-Tray.ico")
target_compile_features(ScreenShift PRIVATE cxx_std_20)
target_compile_definitions(ScreenShift PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(ScreenShift PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/W4;/permissive->")
target_link_libraries(ScreenShift PRIVATE comctl32 shell32 advapi32 gdi32 gdiplus runtimeobject ole32 uuid user32 dwmapi)
enable_testing()
add_executable(amd_test amd_test.cpp)
target_compile_features(amd_test PRIVATE cxx_std_20)
add_test(NAME amd_freesync COMMAND amd_test)
add_test(NAME smoke COMMAND ScreenShift --test)
set_tests_properties(smoke PROPERTIES TIMEOUT 20)
