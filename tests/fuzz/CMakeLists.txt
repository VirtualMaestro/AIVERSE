# libFuzzer targets for engine code that reads untrusted input (fork-only experiment).
# Standalone:  cmake -S tests/fuzz -B build-fuzz -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
# From the root project: -DAIVERSE_BUILD_FUZZERS=ON (clang only).
# Each target compiles the engine sources it tests directly, so they carry the fuzzer instrumentation.
cmake_minimum_required(VERSION 3.20)
if(NOT DEFINED PROJECT_NAME)
    project(aiverse_fuzz C CXX)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(AIVERSE_FUZZ_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(R ${AIVERSE_FUZZ_ROOT})

if(MSVC)
    # clang-cl: libFuzzer + ASan only (local smoke runs on Windows).
    # CMake links through lld-link, which does not add the clang runtimes; ASan is the DLL runtime, the CRT is /MT (libFuzzer is built /MT).
    set(FUZZ_FLAGS -fsanitize=fuzzer -fsanitize=address /Zi /D_DISABLE_STRING_ANNOTATION /D_DISABLE_VECTOR_ANNOTATION)
    get_filename_component(_llvm "${CMAKE_CXX_COMPILER}" DIRECTORY)
    file(GLOB _rt "${_llvm}/../lib/clang/*/lib/windows")
    set(FUZZ_LINK "${_rt}/clang_rt.asan_dynamic-x86_64.lib" "${_rt}/clang_rt.asan_static_runtime_thunk-x86_64.lib"
        "${_rt}/clang_rt.fuzzer-x86_64.lib" /DEBUG)
    set(SEED_FLAGS "")
else()
    set(FUZZ_FLAGS -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g -O1
        -fsanitize-ignorelist=${CMAKE_CURRENT_LIST_DIR}/known.ignorelist)
    set(FUZZ_LINK -fsanitize=fuzzer,address,undefined)
    set(SEED_FLAGS -g -O1)
endif()

# Third-party code: ASan but no coverage, so bad pointers/lengths the engine hands zstd still show up
# while the fuzzer explores engine code. seed_zstd is the plain copy for the seed writer.
add_library(fuzz_zstd STATIC ${R}/third_party/zstd/zstd.c)
add_library(seed_zstd STATIC ${R}/third_party/zstd/zstd.c)
if(MSVC)
    target_compile_options(fuzz_zstd PRIVATE -fsanitize=address)
else()
    target_compile_options(fuzz_zstd PRIVATE -w -O1 -g -fsanitize=address)
    target_compile_options(seed_zstd PRIVATE -w -O2)
endif()

set(FUZZ_CORE ${R}/engine/core/Fixed.cpp ${R}/engine/core/FixedMath.cpp)
set(FUZZ_JSON ${FUZZ_CORE} ${R}/engine/data/Json.cpp)

function(aiverse_fuzzer name)
    cmake_parse_arguments(F "" "" "SOURCES;LIBS" ${ARGN})
    add_executable(${name} ${CMAKE_CURRENT_LIST_DIR}/${name}.cpp ${F_SOURCES})
    target_include_directories(${name} PRIVATE ${R})
    target_compile_options(${name} PRIVATE ${FUZZ_FLAGS})
    target_link_options(${name} PRIVATE ${FUZZ_LINK})
    if(F_LIBS)
        target_link_libraries(${name} PRIVATE ${F_LIBS})
    endif()
endfunction()

aiverse_fuzzer(json_fuzz SOURCES ${FUZZ_JSON})
aiverse_fuzzer(json_compose_fuzz SOURCES ${FUZZ_JSON} ${R}/engine/data/JsonCompose.cpp)
aiverse_fuzzer(pack_fuzz SOURCES ${R}/engine/pack/Pack.cpp LIBS fuzz_zstd)
aiverse_fuzzer(volume_fuzz SOURCES ${FUZZ_JSON} ${R}/engine/pack/Pack.cpp ${R}/engine/pack/Volume.cpp
    ${R}/engine/pack/PackWriter.cpp ${R}/engine/pack/Sha256.cpp LIBS fuzz_zstd)
aiverse_fuzzer(http_response_fuzz SOURCES ${R}/engine/net/PlainHttp.cpp ${R}/engine/net/Socket.cpp)
if(WIN32)
    target_link_libraries(http_response_fuzz PRIVATE ws2_32 iphlpapi)
endif()

# Seed corpus writer (no fuzzer runtime): real packs from PackWriter, a volume index, compose sets.
add_executable(fuzz_seeds ${CMAKE_CURRENT_LIST_DIR}/fuzz_seeds.cpp ${FUZZ_JSON}
    ${R}/engine/pack/Pack.cpp ${R}/engine/pack/Volume.cpp ${R}/engine/pack/VolumeWriter.cpp
    ${R}/engine/pack/PackWriter.cpp ${R}/engine/pack/Sha256.cpp)
target_include_directories(fuzz_seeds PRIVATE ${R})
target_compile_options(fuzz_seeds PRIVATE ${SEED_FLAGS})
target_link_libraries(fuzz_seeds PRIVATE seed_zstd)
find_package(Threads)
if(Threads_FOUND)
    foreach(t pack_fuzz volume_fuzz fuzz_seeds)
        target_link_libraries(${t} PRIVATE Threads::Threads)
    endforeach()
endif()
