cmake_minimum_required(VERSION 3.12)
project(AudioEngine CXX)

set(CMAKE_CXX_STANDARD 17)

file(GLOB_RECURSE DSP_SOURCES CONFIGURE_DEPENDS dsp/*.cpp)
file(GLOB_RECURSE DECODER_SOURCES decoder/*.cpp)
file(GLOB_RECURSE CORE_SOURCES core/*.cpp)


# === FFmpeg путь ===
set(FFMPEG_DIR "C:/ProgramsRX/ffmpeg" CACHE PATH "FFmpeg installation directory")

include_directories(${FFMPEG_DIR}/include)

include_directories(third_party/json)

link_directories(${FFMPEG_DIR}/lib)

# === библиотека ===
add_library(audio_engine SHARED
    ${CORE_SOURCES}
    ${DSP_SOURCES}
    ${DECODER_SOURCES}
)

if(WIN32)
    foreach(component avcodec avformat avutil swresample)
        file(GLOB runtime_dlls "${FFMPEG_DIR}/bin/${component}-*.dll")
        foreach(runtime_dll IN LISTS runtime_dlls)
            add_custom_command(TARGET audio_engine POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${runtime_dll}" "$<TARGET_FILE_DIR:audio_engine>")
        endforeach()
    endforeach()
endif()

target_include_directories(audio_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/decoder
    ${CMAKE_CURRENT_SOURCE_DIR}/dsp
)

target_link_libraries(audio_engine PUBLIC
    avformat
    avcodec
    avutil
    swresample
)

# === тест ===
add_executable(test_app
    main.cpp
)

target_link_libraries(test_app
    audio_engine
    avformat
    avcodec
    avutil
    swresample
)

# === debug test ===
add_executable(debug_test
    tests/debug_test.cpp
)

target_link_libraries(debug_test
    audio_engine
    avformat
    avcodec
    avutil
    swresample
)

include(CTest)
if(BUILD_TESTING)
    add_executable(dsp_tests tests/test_spectrum.cpp dsp/spectral_analysis.cpp dsp/energy.cpp)
    target_include_directories(dsp_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME dsp_tests COMMAND dsp_tests)
endif()
