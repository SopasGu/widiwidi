cmake_minimum_required(VERSION 3.21)
file(READ "share/omarchy-plugin/widiwidi-panel/manifest.json" manifest)
string(JSON version GET "${manifest}" version)
project(widiwidi VERSION ${version} LANGUAGES CXX)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  share/omarchy-plugin/widiwidi-panel/manifest.json TINYASR_COMMIT MODEL_COMMIT)
file(STRINGS TINYASR_COMMIT tinyasr_commit LIMIT_COUNT 1)
file(STRINGS MODEL_COMMIT model_commit LIMIT_COUNT 1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)
find_package(LayerShellQt REQUIRED)
find_package(Threads REQUIRED)

set(TINYASR_ROOT ${CMAKE_SOURCE_DIR}/third_party/tinyasr)
set(TINYASR_LIBRARY ${TINYASR_ROOT}/target/release/libtinyasr.a)
if(NOT EXISTS ${TINYASR_LIBRARY})
  message(FATAL_ERROR "Missing ${TINYASR_LIBRARY}. Run bin/fetch-tinyasr, then cargo build --release --features c-api in third_party/tinyasr.")
endif()

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB widiwidi_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM widiwidi_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(widiwidi_core STATIC ${widiwidi_sources})
target_include_directories(widiwidi_core PUBLIC src ${TINYASR_ROOT}/include)
target_link_libraries(widiwidi_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus
  LayerShellQt::Interface
  Threads::Threads
  ${TINYASR_LIBRARY}
  ${CMAKE_DL_LIBS}
  m
  z)
target_compile_definitions(widiwidi_core PRIVATE
  WIDIWIDI_VERSION="${PROJECT_VERSION}" TINYASR_COMMIT="${tinyasr_commit}" MODEL_COMMIT="${model_commit}")
target_compile_options(widiwidi_core PUBLIC -Wall -Wextra)

add_executable(widiwidi src/main.cpp src/resources.qrc)
target_link_libraries(widiwidi PRIVATE widiwidi_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(widiwidi_tests tests/widiwidi_tests.cpp src/resources.qrc)
target_link_libraries(widiwidi_tests PRIVATE widiwidi_core Qt6::Test)
add_test(NAME widiwidi_tests COMMAND widiwidi_tests)
set_tests_properties(widiwidi_tests PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1"
  TIMEOUT 600)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS widiwidi RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/widiwidi.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/widiwidi.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(DIRECTORY licenses/ DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/widiwidi)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/widiwidi)
install(PROGRAMS
  share/omarchy/omarchy-dictation-widiwidi
  share/omarchy/omarchy-install-dictation-widiwidi
  share/omarchy/omarchy-remove-dictation-widiwidi
  DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/widiwidi.service DESTINATION ${CMAKE_INSTALL_DATADIR}/widiwidi)
install(DIRECTORY share/omarchy-plugin/widiwidi-panel/
  DESTINATION ${CMAKE_INSTALL_DATADIR}/widiwidi/omarchy-plugin/widiwidi-panel)
