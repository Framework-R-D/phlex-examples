# Proxies for framework-agnostic experiment libraries
# N.B. The specified library type should be SHARED.
add_library(
  find_hits_with_gaussians
  SHARED
  find_hits_with_gaussians_design0.cpp
  find_hits_with_gaussians_design1.cpp
  find_hits_with_gaussians_design2.cpp
  find_hits_with_gaussians_design3.cpp
  find_hits_with_gaussians_design4.cpp
  find_hits_with_gaussians_design5.cpp
  copied_from_larsoft_minor_edits/Hit.cxx
  copied_from_larsoft_minor_edits/geo_types.cxx
  copied_from_larsoft_minor_edits/CandHitStandard.cxx
  copied_from_larsoft_minor_edits/PeakFitterMrqdt.cxx
  copied_from_larsoft_minor_edits/HitFilterAlg.cxx
  copied_from_larsoft_minor_edits/MarqFitAlg.cxx
  copied_from_larsoft_minor_edits/Wire.cxx
  wire_serialization.cpp
  print_hits_to_file.cpp
)
target_include_directories(
  find_hits_with_gaussians PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
)
target_link_libraries(find_hits_with_gaussians PRIVATE TBB::tbb fmt::fmt)

add_library(waveform_helper SHARED waveform_helper.cpp)
target_include_directories(waveform_helper PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>")

add_library(cand_hit_standard SHARED cand_hit_standard.cpp)
target_include_directories(cand_hit_standard PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>")

add_library(cand_hit_derivative SHARED cand_hit_derivative.cpp)
target_include_directories(cand_hit_derivative PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>")
target_link_libraries(cand_hit_derivative PRIVATE waveform_helper)

# Register providers for data products
add_library(wires_source MODULE wires_source.cpp)
target_link_libraries(wires_source PRIVATE phlex::module find_hits_with_gaussians)

# Iterate over designs
foreach(d RANGE 5)
  add_library(
    find_hits_with_gaussians_design${d}_hof
    MODULE
    register_find_hits_with_gaussians_design${d}.cpp
  )
  target_link_libraries(
    find_hits_with_gaussians_design${d}_hof
    PRIVATE phlex::module find_hits_with_gaussians
  )
endforeach()

target_link_libraries(find_hits_with_gaussians_design3_hof PRIVATE cand_hit_standard)

add_library(unfolds_design4_hof MODULE register_unfolds_design4.cpp)
target_link_libraries(unfolds_design4_hof PRIVATE phlex::module find_hits_with_gaussians)

add_library(unfold_hof MODULE register_unfold.cpp)
target_link_libraries(unfold_hof PRIVATE phlex::module find_hits_with_gaussians)

add_library(cand_hit_standard_hof MODULE register_cand_hit_standard.cpp)
target_link_libraries(cand_hit_standard_hof PRIVATE phlex::module cand_hit_standard)

add_library(cand_hit_derivative_hof MODULE register_cand_hit_derivative.cpp)
target_link_libraries(cand_hit_derivative_hof PRIVATE phlex::module cand_hit_derivative)

add_library(folds_design4_hof MODULE register_folds_design4.cpp)
target_link_libraries(folds_design4_hof PRIVATE phlex::module find_hits_with_gaussians)

add_library(fold_hof MODULE register_fold.cpp)
target_link_libraries(fold_hof PRIVATE phlex::module find_hits_with_gaussians)

add_library(
  find_hits_with_gaussians_cell_id_hof
  MODULE
  register_find_hits_with_gaussians_cell_id.cpp
)
target_link_libraries(find_hits_with_gaussians_cell_id_hof PRIVATE phlex::module)

add_library(print_hits_to_file_hof MODULE register_print_hits_to_file.cpp)
target_link_libraries(print_hits_to_file_hof PRIVATE phlex::module find_hits_with_gaussians)

file(GLOB test_files ${CMAKE_CURRENT_SOURCE_DIR}/*.dat)
file(COPY ${test_files} DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

file(GLOB test_files_art ${CMAKE_CURRENT_SOURCE_DIR}/art_hits_*.txt)
file(COPY ${test_files_art} DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# -----------------------------------------------------------------------
# Integration tests
#
# Each design variant runs phlex with its jsonnet configuration, then
# compares the output hits against reference files (art_hits_N.txt) for
# 5 events (spills 0-4).  The reference files were generated on Linux,
# so on Linux we use exact diff; on macOS we use compare_hits.py for
# approximate comparison; on other platforms the comparison tests always
# fail to flag the need for a new comparison method.
#
# Design variants:
#   design0 - single transform (no unfold)
#   design1 - unfold-transform-fold replaces the single transform
#   design2 - unfold-unfold-transform-fold-fold
#   design3 - like design2 but with a separate transform that finds
#             and merges hit candidates inserted between the second
#             unfold and the Gaussian hit-fitting transform
#   design4 - like design3 except the registration file has been
#             split into one registration for the unfolds, one for
#             each of the two candidate finders, one for the rest
#             of the hit finder, and one for the folds.
#   design5 - like design4 except the two unfolds have been combined
#             into one unfold and the two folds have been combined
#             into one fold.
#
# All variants use a common wrapper script (run_test.sh) that deletes
# stale output files before the running phlex and then verifies all
# expected files were produced. run_test.sh takes 3 arguments, the
# phlex executable, the jsonnet configuration file, and a prefix
# for the output filenames.
# -----------------------------------------------------------------------

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
endif()

set(all_run_tests "")

# Iterate over designs
foreach(d RANGE 5)
  set(run_test "GausHitFinderTestDesign${d}")
  set(fixture "GausHitFinderDesign${d}Fixture")
  set(output_prefix "hits_design${d}")

  # --- Run test ---
  add_test(
    NAME ${run_test}
    COMMAND
      bash ${CMAKE_CURRENT_SOURCE_DIR}/run_test.sh $<TARGET_FILE:phlex>
      ${CMAKE_CURRENT_SOURCE_DIR}/test_find_hits_with_gaussians_design${d}.jsonnet ${output_prefix}
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  )
  set_tests_properties(${run_test} PROPERTIES FIXTURES_SETUP ${fixture})
  list(APPEND all_run_tests ${run_test})

  # --- Comparison tests (one per spill, 0-4) ---
  foreach(n RANGE 4)
    set(compare_test "GausHitFinderCompareDesign${d}_${n}")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      add_test(
        NAME ${compare_test}
        COMMAND
          diff -q -s ${CMAKE_CURRENT_SOURCE_DIR}/art_hits_${n}.txt
          ${CMAKE_CURRENT_BINARY_DIR}/${output_prefix}_${n}.txt
      )
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
      add_test(
        NAME ${compare_test}
        COMMAND
          ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/compare_hits.py
          ${CMAKE_CURRENT_SOURCE_DIR}/art_hits_${n}.txt
          ${CMAKE_CURRENT_BINARY_DIR}/${output_prefix}_${n}.txt
      )
    else()
      add_test(NAME ${compare_test} COMMAND ${CMAKE_COMMAND} -E false)
    endif()
    set_tests_properties(${compare_test} PROPERTIES FIXTURES_REQUIRED ${fixture})
  endforeach()
endforeach()

# --- Design4 with derivative candidate hit finder (run only, no comparison) ---
set(run_test_deriv "GausHitFinderTestDesign4Derivatives")
add_test(
  NAME ${run_test_deriv}
  COMMAND
    bash ${CMAKE_CURRENT_SOURCE_DIR}/run_test.sh $<TARGET_FILE:phlex>
    ${CMAKE_CURRENT_SOURCE_DIR}/test_find_hits_with_gaussians_design4_derivatives.jsonnet
    hits_design4_derivatives
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
list(APPEND all_run_tests ${run_test_deriv})

# We need to include the library directory for 'generate_layers' on the PHLEX_PLUGIN_PATH.
# Unfortunately, phlex does not have a target that easily does this (plugins are not intended
# to be accessible downstream), so we have to work around that.  Right now, the library directory
# for phlex::core is the same as the library directory for the plugins.  So we use the library
# directory of phlex::core as a proxy for the plugin directory.

set_tests_properties(
  ${all_run_tests}
  PROPERTIES
    ENVIRONMENT_MODIFICATION
      "PHLEX_PLUGIN_PATH=path_list_prepend:${CMAKE_CURRENT_BINARY_DIR}:$<TARGET_FILE_DIR:phlex::core>"
)
