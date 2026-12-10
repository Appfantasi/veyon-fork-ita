function(add_windows_resources TARGET)
	set(args_option REQUIRE_ADMINISTRATOR_PRIVILEGES CONSOLE)
	set(args_single NAME DESCRIPTION WINDOWS_ICON)
	set(args_multi)

	cmake_parse_arguments(PARSE_ARGV 1 arg
		"${args_option}"
		"${args_single}"
		"${args_multi}")

	if (NOT arg_NAME)
		set(arg_NAME "${TARGET}")
	endif()

	if (NOT arg_DESCRIPTION)
		set(arg_DESCRIPTION "Veyon ${arg_NAME}")
	endif()

	# GNU windres requires each FILEVERSION component to be an integer.
	# Git describe may return an empty or non-numeric build suffix when the
	# checkout has no reachable version tag, so normalize every component.
	foreach(_version_part VERSION_MAJOR VERSION_MINOR VERSION_PATCH VERSION_BUILD)
		if(NOT "${${_version_part}}" MATCHES "^[0-9]+$")
			set(${_version_part} 0)
		endif()
	endforeach()

	if (arg_CONSOLE)
		set_target_properties(${TARGET} PROPERTIES LINK_FLAGS -mconsole)
	else()
		set_target_properties(${TARGET} PROPERTIES LINK_FLAGS -mwindows)
	endif()

	get_target_property(target_type ${TARGET} TYPE)
	if (target_type STREQUAL "EXECUTABLE")
		set(FILETYPE "VFT_APP")
		set(SUFFIX "exe")
	else()
		set(FILETYPE "VFT_DLL")
		set(SUFFIX "dll")
	endif()

	string(CONCAT RESOURCE_DATA
		"#include <windows.h>\n"
		"CREATEPROCESS_MANIFEST_RESOURCE_ID RT_MANIFEST ${TARGET}.${SUFFIX}.manifest\n"
		"VS_VERSION_INFO VERSIONINFO\n"
		"\tFILEVERSION   ${VERSION_MAJOR},${VERSION_MINOR},${VERSION_PATCH},${VERSION_BUILD}\n"
		"\tFILEFLAGSMASK 0x0L\n"
		"\tFILEOS        VOS_NT_WINDOWS32\n"
		"\tFILETYPE      ${FILETYPE}\n"
		"\tFILESUBTYPE   VFT2_UNKNOWN\n"
		"BEGIN\n"
		"\tBLOCK \"StringFileInfo\"\n"
		"\tBEGIN\n"
		"\t\tBLOCK \"040904E4\"\n"
		"\t\tBEGIN\n"
		"\t\t\tVALUE \"Comments\",         \"Virtual Eye On Networks (https://veyon.io)\\\\0\"\n"
		"\t\t\tVALUE \"CompanyName\",      \"Veyon Solutions\\\\0\"\n"
		"\t\t\tVALUE \"ProductName\",      \"Veyon\\\\0\"\n"
		"\t\t\tVALUE \"ProductVersion\",   \"${VERSION_STRING}\\\\0\"\n"
		"\t\t\tVALUE \"FileDescription\",  \"${arg_DESCRIPTION}\\\\0\"\n"
		"\t\t\tVALUE \"FileVersion\",      \"${VERSION_STRING}\\\\0\"\n"
		"\t\t\tVALUE \"LegalCopyright\",   \"Copyright (c) 2017-2026 Veyon Solutions / Tobias Junghans\\\\0\"\n"
		"\t\t\tVALUE \"OriginalFilename\", \"${TARGET}.${SUFFIX}\\\\0\"\n"
		"\t\tEND\n"
		"\tEND\n"
		"\tBLOCK \"VarFileInfo\"\n"
		"\tBEGIN\n"
		"\t\tVALUE \"Translation\", 0x0409, 0x04E4\n"
		"\tEND\n"
		"END\n")
	if (arg_WINDOWS_ICON)
		string(APPEND RESOURCE_DATA "icon ICON ${arg_WINDOWS_ICON}\n")
	endif()

	file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.${SUFFIX}.rc "${RESOURCE_DATA}")

	set(MANIFEST_TRUSTINFO "")
	if (arg_REQUIRE_ADMINISTRATOR_PRIVILEGES)
		string(CONCAT MANIFEST_TRUSTINFO "\t<trustInfo xmlns=\"urn:schemas-microsoft-com:asm.v2\">\n"
			"\t\t<security>\n"
			"\t\t\t<requestedPrivileges>\n"
			"\t\t\t\t<requestedExecutionLevel level=\"requireAdministrator\" uiAccess=\"false\"/>\n"
			"\t\t\t</requestedPrivileges>\n"
			"\t\t</security>\n"
			"\t</trustInfo>\n")
	endif()

	string(CONCAT MANIFEST_DATA "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
		"<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\">\n"
		"\t<assemblyIdentity version=\"${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_PATCH}.${VERSION_BUILD}\" name=\"Veyon.${arg_NAME}\" type=\"win32\"/>\n"
		"\t<description>${arg_DESCRIPTION}</description>\n"
		"\t<compatibility xmlns=\"urn:schemas-microsoft-com:compatibility.v1\">\n"
		"\t\t<application>\n"
		"\t\t\t<supportedOS Id=\"{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}\"/>\n"
		"\t\t</application>\n"
		"\t</compatibility>\n"
		"${MANIFEST_TRUSTINFO}"
		"</assembly>")

	file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.${SUFFIX}.manifest "${MANIFEST_DATA}")

	set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.${SUFFIX}.rc PROPERTIES INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR})
	target_sources(${TARGET} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}.${SUFFIX}.rc)
endfunction()
