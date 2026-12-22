include_guard(GLOBAL)

# The game links only predecoded sample playback; this separate native host
# project compiles trusted Ruby recipes and offline DSP without SDL or ImGui.
function(bedlam_require_sample_cooker recipes result)
  get_filename_component(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
  get_filename_component(recipes "${recipes}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  if(TARGET bedlam_sample_cooker_host)
    get_target_property(previous bedlam_sample_cooker_host BEDLAM_RECIPES)
    if(NOT "${previous}" STREQUAL "${recipes}")
      message(FATAL_ERROR "Only one Bedlam recipe catalog per consumer build is supported")
    endif()
  else()
    include(ExternalProject)
    set(host "${CMAKE_BINARY_DIR}/bedlam-host")
    ExternalProject_Add(bedlam_sample_cooker_host
      SOURCE_DIR "${root}/tools/sample_cooker"
      BINARY_DIR "${host}"
      CONFIGURE_COMMAND "${CMAKE_COMMAND}" -E env --unset=CC --unset=CXX --unset=CMAKE_TOOLCHAIN_FILE
        "${CMAKE_COMMAND}" -S <SOURCE_DIR> -B <BINARY_DIR> -DCMAKE_BUILD_TYPE=Release
        "-DBEDLAM_RECIPES=${recipes}"
      BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release
      BUILD_ALWAYS TRUE
      BUILD_BYPRODUCTS "${host}/bedlam_sample_cooker"
      INSTALL_COMMAND "")
    set_property(TARGET bedlam_sample_cooker_host PROPERTY BEDLAM_RECIPES "${recipes}")
  endif()
  set(${result} "${CMAKE_BINARY_DIR}/bedlam-host/bedlam_sample_cooker" PARENT_SCOPE)
endfunction()

function(bedlam_add_sample_player)
  if(TARGET bedlam::sample_player)
    return()
  endif()
  if(NOT TARGET SDL3::SDL3)
    message(FATAL_ERROR "Bedlam sample player requires the consumer's SDL3::SDL3 target")
  endif()
  if(NOT TARGET SDL3_mixer::SDL3_mixer)
    message(FATAL_ERROR "Call bedlam_require_mixer before adding the sample player")
  endif()
  get_filename_component(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
  add_library(bedlam_sample_player STATIC "${root}/src/sample_player.cpp")
  add_library(bedlam::sample_player ALIAS bedlam_sample_player)
  target_include_directories(bedlam_sample_player PUBLIC "${root}/include")
  target_compile_features(bedlam_sample_player PUBLIC cxx_std_20)
  target_link_libraries(bedlam_sample_player PRIVATE SDL3::SDL3 SDL3_mixer::SDL3_mixer)
endfunction()

# SAMPLES each identify recipe and number of variants, e.g. rail_impulse:2.
# Each WAV is cooked by Bedlam and embedded as immutable bytes by Manyfold.
# No invented archive format or generated binaries checked into the sources.
function(bedlam_embed_samples)
  cmake_parse_arguments(BS "" "TARGET;RECIPES" "SAMPLES" ${ARGN})
  if(BS_UNPARSED_ARGUMENTS OR BS_KEYWORDS_MISSING_VALUES OR NOT BS_TARGET OR NOT BS_SAMPLES OR NOT TARGET "${BS_TARGET}" OR NOT COMMAND manyfold_embed)
    message(FATAL_ERROR "bedlam_embed_samples requires TARGET, SAMPLES and Manyfold")
  endif()
  get_filename_component(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
  if(NOT BS_RECIPES)
    set(BS_RECIPES "${root}/content/cues.rb")
  endif()
  get_filename_component(recipes "${BS_RECIPES}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  bedlam_require_sample_cooker("${recipes}" cooker)
  bedlam_add_sample_player()
  set(dir "${CMAKE_CURRENT_BINARY_DIR}/bedlam/${BS_TARGET}")
  file(MAKE_DIRECTORY "${dir}")
  set(declarations "#pragma once\n#include <array>\n#include <span>\n#include \"bedlam/sample_player.hpp\"\n")
  set(rows "")
  set(count 0)
  set(seen)
  foreach(entry IN LISTS BS_SAMPLES)
    if(NOT entry MATCHES "^([a-z][a-z0-9_]*):([1-9][0-9]*)$")
      message(FATAL_ERROR "Invalid Bedlam sample selection: ${entry}")
    endif()
    set(id "${CMAKE_MATCH_1}")
    set(variants "${CMAKE_MATCH_2}")
    if(id IN_LIST seen OR variants GREATER 32)
      message(FATAL_ERROR "Duplicate recipe or invalid variant count: ${entry}")
    endif()
    list(APPEND seen "${id}")
    math(EXPR last "${variants}-1")
    foreach(variant RANGE 0 ${last})
      set(symbol "bedlam_${id}_${variant}")
      set(wav "${dir}/${symbol}.wav")
      add_custom_command(OUTPUT "${wav}"
        COMMAND "${cooker}" render "${id}" "${wav}.tmp" "${variant}"
        COMMAND "${CMAKE_COMMAND}" -E rename "${wav}.tmp" "${wav}"
        DEPENDS bedlam_sample_cooker_host "${cooker}" "${recipes}"
          "${root}/tools/generate_cues.rb" VERBATIM)
      manyfold_embed(TARGET "${BS_TARGET}" INPUT "${wav}" NAME "${symbol}"
        PRODUCER bedlam_sample_cooker_host)
      string(APPEND declarations "#include \"${symbol}.hpp\"\n")
      string(APPEND rows "    {\"${id}\", ${variant}U, std::span{${symbol}}},\n")
      math(EXPR count "${count}+1")
    endforeach()
  endforeach()
  string(APPEND declarations "namespace bedlam::embedded {\ninline const std::array<EmbeddedSample, ${count}> samples{{\n${rows}}};\n}\n")
  file(CONFIGURE OUTPUT "${dir}/bedlam_samples.hpp" CONTENT "${declarations}" @ONLY)
  target_include_directories("${BS_TARGET}" PRIVATE "${dir}")
  target_link_libraries("${BS_TARGET}" PRIVATE bedlam::sample_player)
endfunction()
