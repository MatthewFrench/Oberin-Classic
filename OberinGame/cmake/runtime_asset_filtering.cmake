include_guard(GLOBAL)

# Shared runtime asset filtering for native packaging and runtime staging.
# The repo keeps extracted/debug/reference artifacts beside the canonical assets,
# but shipped/runtime trees should only contain files the game can actually open.

function(_oberin_runtime_asset_matches_filter stage_kind file_name out_var)
  if(NOT DEFINED stage_kind OR "${stage_kind}" STREQUAL "")
    message(FATAL_ERROR "_oberin_runtime_asset_matches_filter requires stage_kind")
  endif()
  if(NOT DEFINED file_name OR "${file_name}" STREQUAL "")
    message(FATAL_ERROR "_oberin_runtime_asset_matches_filter requires file_name")
  endif()

  set(_matches FALSE)

  if(stage_kind STREQUAL "graphics")
    if(file_name MATCHES [[\.pxt$]]
       OR file_name STREQUAL "General.pxt.rsrc"
       OR file_name STREQUAL "Emblems.pxt.rsrc")
      set(_matches TRUE)
    endif()
  elseif(stage_kind STREQUAL "sounds")
    if(file_name STREQUAL "Sounds.sds"
       OR file_name STREQUAL "Sounds.sds.rsrc"
       OR file_name MATCHES [[^music [0-9]+$]]
       OR file_name MATCHES [[^music [0-9]+\.(aif|aifc|aiff|mp3)$]]
       OR file_name MATCHES [[^music_[0-9][0-9]\.(aif|aifc|aiff|mp3)$]])
      set(_matches TRUE)
    endif()
  else()
    message(FATAL_ERROR "Unsupported runtime asset stage kind: ${stage_kind}")
  endif()

  set(${out_var} "${_matches}" PARENT_SCOPE)
endfunction()

function(oberin_collect_runtime_stage_inputs stage_kind source_dir out_list_var)
  if(NOT DEFINED source_dir OR "${source_dir}" STREQUAL "")
    message(FATAL_ERROR "oberin_collect_runtime_stage_inputs requires source_dir")
  endif()
  if(NOT IS_DIRECTORY "${source_dir}")
    message(FATAL_ERROR "Runtime asset source directory does not exist: ${source_dir}")
  endif()

  if(DEFINED CMAKE_SCRIPT_MODE_FILE)
    file(GLOB _oberin_stage_candidates
      LIST_DIRECTORIES FALSE
      RELATIVE "${source_dir}"
      "${source_dir}/*"
    )
  else()
    file(GLOB _oberin_stage_candidates
      CONFIGURE_DEPENDS
      LIST_DIRECTORIES FALSE
      RELATIVE "${source_dir}"
      "${source_dir}/*"
    )
  endif()

  set(_oberin_stage_inputs)
  foreach(_oberin_candidate IN LISTS _oberin_stage_candidates)
    _oberin_runtime_asset_matches_filter("${stage_kind}" "${_oberin_candidate}" _oberin_should_stage)
    if(_oberin_should_stage)
      list(APPEND _oberin_stage_inputs "${source_dir}/${_oberin_candidate}")
    endif()
  endforeach()

  set(${out_list_var} ${_oberin_stage_inputs} PARENT_SCOPE)
endfunction()

function(oberin_stage_runtime_assets stage_kind source_dir dest_dir)
  if(NOT DEFINED dest_dir OR "${dest_dir}" STREQUAL "")
    message(FATAL_ERROR "oberin_stage_runtime_assets requires dest_dir")
  endif()

  oberin_collect_runtime_stage_inputs("${stage_kind}" "${source_dir}" _oberin_stage_inputs)

  file(REMOVE_RECURSE "${dest_dir}")
  file(MAKE_DIRECTORY "${dest_dir}")

  foreach(_oberin_source_path IN LISTS _oberin_stage_inputs)
    file(COPY "${_oberin_source_path}" DESTINATION "${dest_dir}")
  endforeach()
endfunction()
