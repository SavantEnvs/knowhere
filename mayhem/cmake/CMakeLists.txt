# Builds the mayhem harnesses + selftest against the already-built (sanitized) libknowhere.so, using the
# conan-generated toolchain/config files of the knowhere build. Invoked by mayhem/build.sh.
cmake_minimum_required(VERSION 3.26.4)
project(knowhere_mayhem CXX C)

set(KNOWHERE_SRC "$ENV{SRC}" CACHE PATH "knowhere checkout")
set(KNOWHERE_BUILD "${KNOWHERE_SRC}/build/Release" CACHE PATH "knowhere conan build dir")
set(OUT_DIR "${KNOWHERE_SRC}" CACHE PATH "where binaries land")
separate_arguments(SAN_FLAGS UNIX_COMMAND "$ENV{SANITIZER_FLAGS} $ENV{DEBUG_FLAGS}")
set(CMAKE_CXX_STANDARD 20)

list(APPEND CMAKE_PREFIX_PATH "${KNOWHERE_BUILD}/generators")
find_package(glog REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(folly REQUIRED)
find_package(fmt REQUIRED)
find_package(Boost REQUIRED)
find_package(prometheus-cpp REQUIRED)
find_package(xxHash REQUIRED)
find_package(simde REQUIRED)

find_library(KNOWHERE_LIB knowhere PATHS "${KNOWHERE_BUILD}" NO_DEFAULT_PATH REQUIRED)
find_library(MILVUS_COMMON_LIB milvus-common PATHS "${KNOWHERE_BUILD}" NO_DEFAULT_PATH REQUIRED)

add_library(mh_deps INTERFACE)
target_include_directories(mh_deps INTERFACE "${KNOWHERE_SRC}/include" "${KNOWHERE_SRC}/mayhem"
  "${KNOWHERE_SRC}/src" "$ENV{MILVUS_COMMON_SRC}/include")
target_link_libraries(mh_deps INTERFACE "${KNOWHERE_LIB}" "${MILVUS_COMMON_LIB}" glog::glog
  nlohmann_json::nlohmann_json folly::folly fmt::fmt Boost::boost prometheus-cpp::core xxHash::xxhash simde::simde)
# libknowhere.so's shared conan deps (folly, glog, ...) live in the conan cache; the executables need
# them on their own (DT_RPATH, which unlike DT_RUNPATH is also searched for indirect dependencies).
file(GLOB CONAN_LIB_DIRS "$ENV{CONAN_HOME}/p/*/p/lib")
set(CMAKE_BUILD_RPATH "${KNOWHERE_BUILD}" ${CONAN_LIB_DIRS})
add_link_options(-Wl,--disable-new-dtags)

# LLVM's run-once driver, compiled as C so LLVMFuzzerTestOneInput keeps C linkage.
add_library(standalone_main OBJECT "$ENV{STANDALONE_FUZZ_MAIN}")
target_compile_options(standalone_main PRIVATE ${SAN_FLAGS})
add_library(lsan_off OBJECT "${LSAN_OFF_SRC}")
target_compile_options(lsan_off PRIVATE ${SAN_FLAGS})

foreach(h fuzz_deserialize_float fuzz_deserialize_binary fuzz_deserialize_sparse fuzz_build_search_config)
  set(src "${CMAKE_CURRENT_SOURCE_DIR}/../${h}.cc")
  add_executable(${h} ${src} $<TARGET_OBJECTS:lsan_off>)
  target_link_libraries(${h} PRIVATE mh_deps)
  target_compile_options(${h} PRIVATE ${SAN_FLAGS})
  target_link_options(${h} PRIVATE ${SAN_FLAGS} $ENV{LIB_FUZZING_ENGINE})
  set_target_properties(${h} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}")
  add_executable(${h}-standalone ${src} $<TARGET_OBJECTS:lsan_off> $<TARGET_OBJECTS:standalone_main>)
  target_link_libraries(${h}-standalone PRIVATE mh_deps)
  target_compile_options(${h}-standalone PRIVATE ${SAN_FLAGS})
  target_link_options(${h}-standalone PRIVATE ${SAN_FLAGS})
  set_target_properties(${h}-standalone PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}")
endforeach()

# The oracle: plain compile flags (it only needs the ASan runtime because libknowhere.so carries it).
add_executable(knowhere_selftest "${CMAKE_CURRENT_SOURCE_DIR}/../selftest.cc")
target_link_libraries(knowhere_selftest PRIVATE mh_deps)
target_link_options(knowhere_selftest PRIVATE ${SAN_FLAGS})
set_target_properties(knowhere_selftest PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}")
