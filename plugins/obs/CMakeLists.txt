cmake_minimum_required(VERSION 3.28)
project(ZLLinkObs VERSION 0.1.0 LANGUAGES C CXX)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Windows x64 only")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
find_package(libobs CONFIG REQUIRED)
find_package(obs-frontend-api CONFIG REQUIRED)
set(ZL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(ZL_NDI_DLL "${ZL_ROOT}/third_party/ndi/runtime/Processing.NDI.Lib.x64.dll" CACHE FILEPATH "Runtime NDI x64")

add_library(zl-link MODULE source.cpp "${ZL_ROOT}/shared/ndi_audio.cpp")
set_target_properties(zl-link PROPERTIES PREFIX "")
target_link_libraries(zl-link PRIVATE OBS::libobs OBS::obs-frontend-api avrt)

add_executable(zllink-obs-test tests/source_test.cpp "${ZL_ROOT}/shared/ndi_audio.cpp")
target_link_libraries(zllink-obs-test PRIVATE OBS::libobs avrt)

foreach(target zl-link zllink-obs-test)
    target_include_directories(${target} PRIVATE "${ZL_ROOT}/shared" "${ZL_ROOT}/third_party/ndi/include")
    target_compile_features(${target} PRIVATE cxx_std_17)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00
        PROCESSINGNDILIB_STATIC NDILIB_CPP_DEFAULT_CONSTRUCTORS=0 ZL_VERSION="${PROJECT_VERSION}")
    target_compile_options(${target} PRIVATE /W3 /utf-8 /EHsc)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ZL_NDI_DLL}" "$<TARGET_FILE_DIR:${target}>")
endforeach()
