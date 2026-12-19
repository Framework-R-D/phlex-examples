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
target_link_libraries(find_hits_with_gaussians PRIVATE TBB::tbb fmt::fmt)

add_library(waveform_helper SHARED waveform_helper.cpp)

add_library(cand_hit_standard SHARED cand_hit_standard.cpp)

add_library(cand_hit_derivative SHARED cand_hit_derivative.cpp)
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

if(TARGET phlex::form)
  find_package(ROOT REQUIRED COMPONENTS Core RIO)
  add_library(gauss_hit_finder_form MODULE register_wire_hit_form.cpp)
  target_link_libraries(
    gauss_hit_finder_form
    PRIVATE phlex::module phlex::form find_hits_with_gaussians ROOT::Core ROOT::RIO
  )
  root_generate_dictionary(
    G__gauss_hit_finder_form
    copied_from_larsoft_minor_edits/Hit.h
    copied_from_larsoft_minor_edits/Wire.h
    MODULE gauss_hit_finder_form
    LINKDEF wire_hit_linkdef.hpp
  )
endif()

file(GLOB test_files ${CMAKE_CURRENT_SOURCE_DIR}/*.dat)
file(COPY ${test_files} DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

file(GLOB test_files_art ${CMAKE_CURRENT_SOURCE_DIR}/art_hits_*.txt)
file(COPY ${test_files_art} DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
endif()

if(TARGET gauss_hit_finder_form)
  function(
    add_wire_hit_form_cases
    design
    backend
    creator
    hits
    pairs
  )
    set(
      original
      "${CMAKE_CURRENT_SOURCE_DIR}/test_find_hits_with_gaussians_design${design}.jsonnet"
    )
    set(workdir "${CMAKE_CURRENT_BINARY_DIR}/form_${design}_${backend}")
    file(MAKE_DIRECTORY "${workdir}")
    set(writer_dir "${workdir}/producer")
    file(MAKE_DIRECTORY "${writer_dir}")
    file(COPY ${test_files} DESTINATION "${writer_dir}")
    foreach(
      mode
      IN
      ITEMS write write_foreign complete split hits unresolved missing foreign
    )
      set(name wire_hit_form_${design}_${backend}_${mode})
      set(run_dir "${workdir}")
      if(mode STREQUAL write OR mode STREQUAL write_foreign)
        set(run_dir "${writer_dir}")
      endif()
      set(job "${workdir}/${mode}.jsonnet")
      configure_file(wire_hit_form.jsonnet.in "${job}" @ONLY)
      add_test(
        NAME "${name}"
        COMMAND
          ${CMAKE_COMMAND} "-Dphlex=$<TARGET_FILE:phlex::phlex>" "-Djob=${job}" "-Dmode=${mode}"
          "-Dart_dir=${CMAKE_CURRENT_BINARY_DIR}" "-Dsystem=${CMAKE_SYSTEM_NAME}"
          "-Dcompare=${CMAKE_CURRENT_SOURCE_DIR}/compare_hits.py" "-Dpython=${Python3_EXECUTABLE}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/verify_wire_hit_form.cmake"
        WORKING_DIRECTORY "${run_dir}"
      )
      set_tests_properties(
        "${name}"
        PROPERTIES
          ENVIRONMENT
            "PHLEX_PLUGIN_PATH=${CMAKE_CURRENT_BINARY_DIR}:$<TARGET_FILE_DIR:phlex::form>"
      )
      set(prefix "wire_hit_form_${design}_${backend}")
      if(mode STREQUAL write OR mode STREQUAL write_foreign)
        set_tests_properties("${name}" PROPERTIES FIXTURES_SETUP "${prefix}_${mode}")
      elseif(mode STREQUAL foreign)
        set_tests_properties(
          "${name}"
          PROPERTIES FIXTURES_REQUIRED "${prefix}_write;${prefix}_write_foreign"
        )
      else()
        set_tests_properties("${name}" PROPERTIES FIXTURES_REQUIRED "${prefix}_write")
      endif()
    endforeach()
  endfunction()

  option(GAUSS_HIT_FINDER_TEST_RNTUPLE "Run FORM examples with RNTuple as well as TTree" OFF)
  set(gauss_form_backends ROOT_TTREE)
  if(GAUSS_HIT_FINDER_TEST_RNTUPLE)
    list(APPEND gauss_form_backends ROOT_RNTUPLE)
  endif()
  foreach(backend IN LISTS gauss_form_backends)
    add_wire_hit_form_cases(0 ${backend} find_hits_with_gaussians_design0 hits wire_hits)
    add_wire_hit_form_cases(5 ${backend} fold_roi_hits_into_vector folded_hits folded_wire_hits)
  endforeach()
endif()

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
      bash ${CMAKE_CURRENT_SOURCE_DIR}/run_test.sh $<TARGET_FILE:phlex::phlex>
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
    bash ${CMAKE_CURRENT_SOURCE_DIR}/run_test.sh $<TARGET_FILE:phlex::phlex>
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
