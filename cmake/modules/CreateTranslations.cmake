# CreateTranslations.cmake - Copyright (c) 2020-2026 Tobias Junghans
#
# description: compile maintained Qt translation files
# usage: create_translations(<TS FILES> <SOURCE FILES>)

function(create_translations name ts_files source_files)

	if(NOT WITH_TRANSLATIONS)
		add_custom_target("${name}-translations")
		return()
	endif()

	set(qm_targets "")
	foreach(ts_file ${ts_files})
		string(REPLACE "${CMAKE_CURRENT_SOURCE_DIR}/" "" ts_filename "${ts_file}")
		string(REPLACE ".ts" "" basename "${ts_filename}")
		set(ts_target "${basename}_ts")
		set(qm_target "${basename}_qm")
		set(qm_file "${CMAKE_CURRENT_BINARY_DIR}/${basename}.qm")

		# Translation source files are maintained in the repository. Do not run
		# lupdate automatically as part of a normal build: on Windows, passing
		# the complete Veyon source list exceeds the native command-line limit.
		# The checked-in TS files are still compiled below into QM files.
		add_custom_target(${ts_target} DEPENDS "${ts_file}")

		# Generate the runtime translation from the existing TS source file.
		add_custom_command(OUTPUT ${qm_file}
			COMMAND Qt${QT_MAJOR_VERSION}::lrelease ${ts_file} -qm ${qm_file}
			DEPENDS ${ts_file})
		add_custom_target(${qm_target} DEPENDS ${qm_file})

		list(APPEND qm_targets "${qm_target}")

		install(FILES ${qm_file} DESTINATION ${VEYON_INSTALL_DATA_DIR}/translations)
	endforeach()

	add_custom_target("${name}-translations" ALL DEPENDS "${qm_targets}")

endfunction()
