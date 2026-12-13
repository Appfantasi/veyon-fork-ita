set(SOURCES
	WebcamPlugin.cpp
)

build_veyon_plugin(webcam SOURCES ${SOURCES})

target_link_libraries(webcam PRIVATE Qt6::Multimedia)
