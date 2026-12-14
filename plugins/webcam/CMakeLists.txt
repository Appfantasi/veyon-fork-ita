find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavcodec
    libavutil
    libswscale
)

set(SOURCES
    WebcamPlugin.cpp
    WebcamH264Encoder.cpp
    WebcamH264Decoder.cpp
    WebcamStreamReceiver.cpp
    WebcamStreamSender.cpp
)

build_veyon_plugin(webcam SOURCES ${SOURCES})

target_link_libraries(webcam PRIVATE
    Qt6::Multimedia
    Qt6::Network
    PkgConfig::FFMPEG
)
