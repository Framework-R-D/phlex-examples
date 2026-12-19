if(mode STREQUAL write)
  file(REMOVE ../complete.root ../hits.root ../wires.root)
  foreach(spill RANGE 0 4)
    file(REMOVE "../wire_hit_pairs_${spill}.txt" "../snapshot_wire_contents_${spill}.dat")
  endforeach()
elseif(mode STREQUAL write_foreign)
  file(REMOVE ../foreign.root)
else()
  foreach(spill RANGE 0 4)
    file(REMOVE "restored_${mode}_${spill}.txt" "${mode}_wire_contents_${spill}.dat")
  endforeach()
endif()

execute_process(
  COMMAND "${phlex}" -c "${job}" --stage recotest
  RESULT_VARIABLE result
  OUTPUT_VARIABLE output
  ERROR_VARIABLE errors
)

if(mode STREQUAL missing)
  if(
    NOT result STREQUAL "1"
    OR
      NOT
        "${output}${errors}"
          MATCHES
          "Declared left association target: .*hits[.]root' do not list a matching product for 'wires'"
    OR output MATCHES "Entered resolved wire-hit observer"
  )
    message(
      FATAL_ERROR
      "Expected the missing-wire diagnostic, got ${result}:\n${output}\n${errors}"
    )
  endif()
elseif(mode STREQUAL foreign)
  if(
    NOT result STREQUAL "1"
    OR NOT "${output}${errors}" MATCHES "left target .* has an origin mismatch"
    OR output MATCHES "Entered resolved wire-hit observer"
  )
    message(FATAL_ERROR "Expected a foreign-wire rejection, got ${result}:\n${output}\n${errors}")
  endif()
elseif(NOT result STREQUAL "0" OR errors MATCHES "finalize\\(\\) failed")
  message(FATAL_ERROR "Phlex failed (${result}):\n${output}\n${errors}")
elseif(mode STREQUAL write OR mode STREQUAL write_foreign)
  if(mode STREQUAL write)
    set(files complete.root hits.root wires.root)
  else()
    set(files foreign.root)
  endif()
  foreach(file IN LISTS files)
    if(NOT EXISTS "../${file}")
      message(FATAL_ERROR "Missing output ${file}")
    endif()
  endforeach()
else()
  set(
    counts
    10468
    6
    1382
    6266
    661
  )
  foreach(spill RANGE 0 4)
    list(GET counts ${spill} count)
    if(NOT output MATCHES "Matched ${count} stored wire-hit identities in spill ${spill}")
      message(FATAL_ERROR "Missing pair verification for spill ${spill}:\n${output}")
    endif()
    if(mode STREQUAL complete OR mode STREQUAL split)
      execute_process(
        COMMAND
          "${CMAKE_COMMAND}" -E compare_files "snapshot_wire_contents_${spill}.dat"
          "${mode}_wire_contents_${spill}.dat"
        RESULT_VARIABLE diff
      )
      if(NOT diff STREQUAL "0")
        message(FATAL_ERROR "Restored wire contents differ for spill ${spill}")
      endif()
    endif()
    if(mode STREQUAL complete OR mode STREQUAL split OR mode STREQUAL hits)
      if(mode STREQUAL hits)
        set(expected "Resolved ${count} hit-only pairs in spill ${spill}")
      else()
        set(expected "Checked ${count} wire-hit pairs in spill ${spill}")
      endif()
      if(NOT output MATCHES "${expected}")
        message(FATAL_ERROR "Missing resolution check for spill ${spill}:\n${output}")
      endif()
      set(restored "restored_${mode}_${spill}.txt")
      set(art "${art_dir}/art_hits_${spill}.txt")
      if(system STREQUAL Darwin)
        execute_process(
          COMMAND "${python}" "${compare}" "${art}" "${restored}"
          RESULT_VARIABLE diff
        )
      else()
        execute_process(
          COMMAND "${CMAKE_COMMAND}" -E compare_files "${art}" "${restored}"
          RESULT_VARIABLE diff
        )
      endif()
      if(NOT diff STREQUAL "0")
        message(FATAL_ERROR "Restored hits fail the art comparison for spill ${spill}")
      endif()
    endif()
  endforeach()
endif()
