cmake_minimum_required(VERSION 3.16)
project(helix VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(HELIX_BUILD_TESTS "Build unit tests" ON)
option(HELIX_BUILD_GUI "Build native desktop GUI (ImGui)" ON)

find_package(Threads REQUIRED)

add_library(helix_core
  src/timer_engine.cpp
  src/screen_navigator.cpp
  src/settings.cpp
  src/session_store.cpp
  src/app_controller.cpp
  src/http_api.cpp
  src/tones.cpp
)
target_include_directories(helix_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(helix_core PUBLIC Threads::Threads)
target_compile_definitions(helix_core PUBLIC HELIX_VERSION="${PROJECT_VERSION}")

add_executable(helix src/main.cpp)
target_link_libraries(helix PRIVATE helix_core)

if(WIN32)
  target_compile_definitions(helix_core PUBLIC HELIX_PLATFORM_WINDOWS)
elseif(APPLE)
  target_compile_definitions(helix_core PUBLIC HELIX_PLATFORM_MACOS)
else()
  target_compile_definitions(helix_core PUBLIC HELIX_PLATFORM_LINUX)
endif()

if(HELIX_BUILD_GUI)
  include(FetchContent)
  set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  # Prefer X11 on Linux CI — Wayland needs wayland-scanner which is often missing.
  set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
  FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
  )
  FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
  )
  # Only switches that keep struct layouts identical for our code: miniaudio's
  # other NO_* options are private to its target.
  set(MINIAUDIO_INSTALL OFF CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_EXTRA_NODES ON CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_LIBVORBIS ON CACHE BOOL "" FORCE)
  set(MINIAUDIO_NO_LIBOPUS ON CACHE BOOL "" FORCE)
  FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.26
  )
  FetchContent_MakeAvailable(glfw imgui miniaudio)

  add_library(helix_gui
    src/gui/desktop_app.cpp
    src/gui/chime_player.cpp
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
  )
  target_include_directories(helix_gui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
  )
  target_link_libraries(helix_gui PUBLIC helix_core glfw PRIVATE miniaudio)
  if(UNIX AND NOT APPLE)
    # miniaudio loads its backends at runtime and does not link these itself.
    target_link_libraries(helix_gui PRIVATE ${CMAKE_DL_LIBS} Threads::Threads m)
  endif()
  find_package(OpenGL REQUIRED)
  target_link_libraries(helix_gui PUBLIC OpenGL::GL)
  if(APPLE)
    target_link_libraries(helix_gui PUBLIC "-framework Cocoa" "-framework IOKit" "-framework CoreVideo")
  endif()
  target_compile_definitions(helix PRIVATE HELIX_HAS_GUI=1)
  target_link_libraries(helix PRIVATE helix_gui)

  # Native desktop app packaging (unsigned).
  if(APPLE)
    set_target_properties(helix PROPERTIES
      MACOSX_BUNDLE TRUE
      MACOSX_BUNDLE_BUNDLE_NAME "Helix"
      MACOSX_BUNDLE_GUI_IDENTIFIER "app.helix.focus"
      MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
      MACOSX_BUNDLE_INFO_STRING "Helix Focus Timer"
      MACOSX_BUNDLE_LONG_VERSION_STRING "Helix Focus Timer ${PROJECT_VERSION}"
      MACOSX_BUNDLE_COPYRIGHT "Helix"
      OUTPUT_NAME "Helix"
    )
  elseif(WIN32)
    set_target_properties(helix PROPERTIES OUTPUT_NAME "Helix")
  else()
    set_target_properties(helix PROPERTIES OUTPUT_NAME "helix")
  endif()
endif()

if(HELIX_BUILD_TESTS)
  enable_testing()
  include(FetchContent)
  FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.7.1
  )
  FetchContent_MakeAvailable(Catch2)
  list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
  add_executable(helix_tests
    tests/test_timer_engine.cpp
    tests/test_screen_navigator.cpp
    tests/test_settings.cpp
    tests/test_session_store.cpp
    tests/test_app_controller.cpp
    tests/test_alerts.cpp
    tests/test_tones.cpp
  )
  target_link_libraries(helix_tests PRIVATE helix_core Catch2::Catch2WithMain)
  include(CTest)
  include(Catch)
  catch_discover_tests(helix_tests)
endif()

install(TARGETS helix
  BUNDLE DESTINATION .
  RUNTIME DESTINATION bin
)

if(UNIX AND NOT APPLE)
  install(FILES packaging/helix.desktop DESTINATION share/applications)
  install(FILES packaging/helix.svg DESTINATION share/icons/hicolor/scalable/apps)
endif()

# Unsigned desktop archives for CI artifacts.
set(CPACK_PACKAGE_NAME "Helix")
set(CPACK_PACKAGE_VENDOR "Helix")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Helix Focus Timer desktop app")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_GENERATOR "TGZ")
if(WIN32)
  set(CPACK_GENERATOR "ZIP")
elseif(APPLE)
  set(CPACK_GENERATOR "DragNDrop;TGZ")
  set(CPACK_DMG_VOLUME_NAME "Helix")
endif()
include(CPack)
