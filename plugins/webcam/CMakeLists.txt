set(SOURCES
    WebcamPlugin.cpp
    WebcamStreamReceiver.cpp
    WebcamStreamSender.cpp
)

build_veyon_plugin(webcam SOURCES ${SOURCES})

target_link_libraries(webcam PRIVATE Qt6::Multimedia Qt6::Network)
