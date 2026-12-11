include(BuildVeyonPlugin)

build_veyon_plugin(builtindirectory
	NAME BuiltinDirectory
	SOURCES
	BuiltinDirectoryPlugin.cpp
	BuiltinDirectoryConfigurationPage.cpp
	BuiltinDirectoryConfigurationPage.ui
	NetworkDiscoveryDialog.cpp
	NetworkDiscoveryDialog.ui
	BuiltinDirectory.cpp
	BuiltinDirectoryPlugin.h
	BuiltinDirectoryConfiguration.h
	BuiltinDirectoryConfigurationPage.h
	NetworkDiscoveryDialog.h
	BuiltinDirectory.h
	builtindirectory.qrc
	)

# Windows network management API used by workgroup discovery.
if(WIN32)
	target_link_libraries(builtindirectory PRIVATE netapi32)
endif()
