cmake_minimum_required(VERSION 3.16)
project(OpenthesiaQt LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(Qt6 OPTIONAL_COMPONENTS Test)
find_package(Threads REQUIRED)

# Vendored third-party code (RtMidi, TinySoundFont, miniaudio): compiled without project warnings.
add_library(thirdparty STATIC
  third_party/RtMidi.cpp
  third_party/impl.cpp)
target_include_directories(thirdparty PUBLIC third_party)
target_link_libraries(thirdparty PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
if(WIN32)
  target_compile_definitions(thirdparty PUBLIC __WINDOWS_MM__)
  target_link_libraries(thirdparty PUBLIC winmm)
elseif(APPLE)
  target_compile_definitions(thirdparty PUBLIC __MACOSX_CORE__)
  find_library(COREMIDI CoreMIDI)
  find_library(COREAUDIO CoreAudio)
  find_library(COREFOUNDATION CoreFoundation)
  target_link_libraries(thirdparty PUBLIC ${COREMIDI} ${COREAUDIO} ${COREFOUNDATION})
else()
  find_package(ALSA REQUIRED)
  target_compile_definitions(thirdparty PUBLIC __LINUX_ALSA__)
  target_link_libraries(thirdparty PUBLIC ALSA::ALSA m)
endif()
if(NOT MSVC)
  target_compile_options(thirdparty PRIVATE -w)
endif()

add_library(openthesia_core STATIC
  src/MainWindow.cpp
  src/MidiFile.cpp
  src/MidiInput.cpp
  src/PianoItems.cpp
  src/PianoScene.cpp
  src/PianoView.cpp
  src/Settings.cpp
  src/SettingsDialog.cpp
  src/SynthEngine.cpp
  src/Transport.h)
target_include_directories(openthesia_core PUBLIC src)
target_link_libraries(openthesia_core PUBLIC Qt6::Widgets thirdparty)
if(NOT MSVC)
  target_compile_options(openthesia_core PRIVATE -Wall -Wextra)
endif()

add_executable(OpenthesiaQt src/main.cpp)
target_link_libraries(OpenthesiaQt PRIVATE openthesia_core)

if(Qt6Test_FOUND)
  enable_testing()
  add_executable(tst_openthesia tests/tst_openthesia.cpp)
  target_link_libraries(tst_openthesia PRIVATE openthesia_core Qt6::Test)
  add_test(NAME tst_openthesia COMMAND tst_openthesia)
  set_tests_properties(tst_openthesia PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
