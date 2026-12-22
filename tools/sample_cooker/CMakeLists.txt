cmake_minimum_required(VERSION 3.24)
project(BedlamSampleCooker LANGUAGES CXX)
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(BEDLAM_RECIPES "${root}/content/cues.rb" CACHE FILEPATH "Trusted sound recipe source")
find_program(BEDLAM_HOST_RUBY NAMES ruby REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(header "${CMAKE_CURRENT_BINARY_DIR}/generated/cues.hpp")
add_custom_command(OUTPUT "${header}"
  COMMAND "${BEDLAM_HOST_RUBY}" "${root}/tools/generate_cues.rb" "${BEDLAM_RECIPES}" "${header}"
  DEPENDS "${root}/tools/generate_cues.rb" "${BEDLAM_RECIPES}" VERBATIM)
add_executable(bedlam_sample_cooker "${root}/src/main.cpp"
  "${root}/src/bedlam_core/bedlam_core.cpp" "${root}/src/bedlam_core/catalog.cpp" "${header}")
target_include_directories(bedlam_sample_cooker PRIVATE "${root}/include" "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_features(bedlam_sample_cooker PRIVATE cxx_std_20)
