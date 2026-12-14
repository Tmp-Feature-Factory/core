cmake_minimum_required(VERSION 3.16)
project(helix VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(HELIX_BUILD_TESTS "Build unit tests" ON)
option(HELIX_BUILD_GUI "Build native desktop GUI (ImGui)" ON)

add_library(helix_core
  src/timer_engine.cpp
  src/screen_navigator.cpp
  src/settings.cpp
  src/session_store.cpp
  src/app_controller.cpp
  src/http_api.cpp
)
target_include_directories(helix_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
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
  FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
  )
  FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
  )
  FetchContent_MakeAvailable(glfw imgui)

  add_library(helix_gui
    src/gui/desktop_app.cpp
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
  )
  target_include_directories(helix_gui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
  )
  target_link_libraries(helix_gui PUBLIC helix_core glfw)
  find_package(OpenGL REQUIRED)
  target_link_libraries(helix_gui PUBLIC OpenGL::GL)
  if(APPLE)
    target_link_libraries(helix_gui PUBLIC "-framework Cocoa" "-framework IOKit" "-framework CoreVideo")
  endif()
  target_compile_definitions(helix PRIVATE HELIX_HAS_GUI=1)
  target_link_libraries(helix PRIVATE helix_gui)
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
  )
  target_link_libraries(helix_tests PRIVATE helix_core Catch2::Catch2WithMain)
  include(CTest)
  include(Catch)
  catch_discover_tests(helix_tests)
endif()

install(TARGETS helix RUNTIME DESTINATION bin)
