cmake_minimum_required(VERSION 3.28)
project(ZLLink VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(ZL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(ZL_NDI_DLL "${ZL_ROOT}/third_party/ndi/runtime/Processing.NDI.Lib.x64.dll" CACHE FILEPATH "Runtime NDI x64")
if(NOT EXISTS "${ZL_NDI_DLL}")
  message(FATAL_ERROR "Runtime NDI ausente: ${ZL_NDI_DLL}")
endif()

include(FetchContent)
FetchContent_Declare(JUCE URL https://codeload.github.com/juce-framework/JUCE/tar.gz/3fb5cbc0340758596dac39f7c8de47d562b4896e)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ZLLink
  PRODUCT_NAME "ZL Link"
  COMPANY_NAME "1Byte Labs"
  COMPANY_WEBSITE "https://1bytelabs.com.br"
  BUNDLE_ID "com.1bytelabs.zllink"
  PLUGIN_MANUFACTURER_CODE 1byL
  PLUGIN_CODE ZlLk
  FORMATS VST3
  VST3_CATEGORIES Fx Network)

target_sources(ZLLink PRIVATE processor.cpp editor.cpp "${ZL_ROOT}/shared/ndi_audio.cpp")
target_include_directories(ZLLink PRIVATE "${ZL_ROOT}/shared" "${ZL_ROOT}/third_party/ndi/include")
target_compile_definitions(ZLLink PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  NOMINMAX ZL_VERSION="${PROJECT_VERSION}")
target_compile_options(ZLLink PUBLIC /utf-8)
target_link_libraries(ZLLink PRIVATE juce::juce_audio_utils avrt
  PUBLIC juce::juce_recommended_config_flags)

# O runtime NDI precisa ficar ao lado do binário, dentro do pacote .vst3.
add_custom_command(TARGET ZLLink_VST3 POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ZL_NDI_DLL}" "$<TARGET_FILE_DIR:ZLLink_VST3>")

# Ida e volta com o runtime NDI real, na própria máquina.
juce_add_console_app(zllink-loopback PRODUCT_NAME "zllink-loopback")
target_sources(zllink-loopback PRIVATE tests/loopback_test.cpp)
target_link_libraries(zllink-loopback PRIVATE ZLLink juce::juce_audio_utils)
target_include_directories(zllink-loopback PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${ZL_ROOT}/shared")
add_custom_command(TARGET zllink-loopback POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ZL_NDI_DLL}" "$<TARGET_FILE_DIR:zllink-loopback>")
enable_testing()
add_test(NAME zllink-loopback COMMAND zllink-loopback)

juce_add_console_app(zllink-stability PRODUCT_NAME "zllink-stability")
target_sources(zllink-stability PRIVATE tests/stability_test.cpp)
target_link_libraries(zllink-stability PRIVATE ZLLink juce::juce_audio_utils winmm)
target_include_directories(zllink-stability PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${ZL_ROOT}/shared")
add_custom_command(TARGET zllink-stability POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ZL_NDI_DLL}" "$<TARGET_FILE_DIR:zllink-stability>")

juce_add_binary_data(zllink-brand SOURCES "${ZL_ROOT}/marca/ZL-Link-ZL.svg" "${ZL_ROOT}/marca/1Byte-Labs-simbolo.svg")
set_target_properties(zllink-brand PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
target_link_libraries(ZLLink PRIVATE zllink-brand)

# Gera imagens das telas para conferir o desenho.
juce_add_console_app(zllink-snapshot PRODUCT_NAME "zllink-snapshot")
target_sources(zllink-snapshot PRIVATE tests/snapshot.cpp)
target_link_libraries(zllink-snapshot PRIVATE ZLLink juce::juce_audio_utils)
target_include_directories(zllink-snapshot PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${ZL_ROOT}/shared")
