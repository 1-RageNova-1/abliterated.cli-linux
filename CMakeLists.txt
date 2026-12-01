cmake_minimum_required(VERSION 3.16)
project(abliterated.cli LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Dependencies
find_package(PkgConfig REQUIRED)
pkg_check_modules(GLFW3 REQUIRED glfw3)
find_package(OpenGL REQUIRED)

# ImGui (bundled or fetch)
set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
if(NOT EXISTS ${IMGUI_DIR}/imgui.h)
  message(STATUS "Fetching Dear ImGui...")
  include(FetchContent)
  FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.6
  )
  FetchContent_MakeAvailable(imgui)
  set(IMGUI_DIR ${imgui_SOURCE_DIR})
endif()

set(IMGUI_SOURCES
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
  ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

add_executable(abliterated
  src/main.cpp
  src/host.cpp
  src/settings.cpp
  chat/session.cpp
  chat/json.cpp
  ui/ui.cpp
  ${IMGUI_SOURCES}
)

target_include_directories(abliterated PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${CMAKE_SOURCE_DIR}/chat
  ${CMAKE_SOURCE_DIR}/ui
  ${IMGUI_DIR}
  ${IMGUI_DIR}/backends
  ${GLFW3_INCLUDE_DIRS}
)

target_link_libraries(abliterated PRIVATE
  ${GLFW3_LIBRARIES}
  OpenGL::GL
  pthread
  dl
)

target_compile_options(abliterated PRIVATE -Wall -Wextra -Wno-unused-parameter)

# Install
install(TARGETS abliterated DESTINATION bin)
install(FILES assets/jb.md DESTINATION share/abliterated.cli)
install(DIRECTORY assets/fonts DESTINATION share/abliterated.cli OPTIONAL)

# Copy assets next to binary for local runs
add_custom_command(TARGET abliterated POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:abliterated>/assets
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/assets/jb.md
    $<TARGET_FILE_DIR:abliterated>/assets/jb.md
)
