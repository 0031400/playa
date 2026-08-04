cmake_minimum_required(VERSION 3.19)
project(playa VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network OpenGL OpenGLWidgets)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavcodec
    libavutil
    libswscale

)
qt_standard_project_setup()
set(CMAKE_AUTORCC ON)
qt_add_executable(playa
    src/main.cpp
    include/mainwindow.hpp
    include/adb_process.hpp
    include/control_socket.hpp
    include/scrcpy_server.hpp
    include/scrcpy_tunnel.hpp
    include/video_stream_reader.hpp
    include/scrcpy_session.hpp
    include/video_decoder.hpp
    include/yuv_opengl_widget.hpp
    include/keymap_overlay_widget.hpp
    include/videowindow.hpp
    src/videowindow.cpp
    src/keymap_overlay_widget.cpp
    src/keymap.cpp
    src/yuv_opengl_widget.cpp
    src/video_decoder.cpp
    src/scrcpy_session.cpp
    src/video_stream_reader.cpp
    src/mainwindow.cpp
    src/control_socket.cpp
    src/adb_process.cpp
    src/control_msg.cpp
    src/scrcpy_server.cpp
    src/scrcpy_tunnel.cpp
)
target_include_directories(playa PRIVATE
    include
)

target_link_libraries(playa PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Network
    PkgConfig::FFMPEG
    Qt6::OpenGL
    Qt6::OpenGLWidgets
)
# set(FFMPEG_DIR D:/file/cpp/ffmpeg)
# target_include_directories(playa PRIVATE
#     ${FFMPEG_DIR}/include
# )

# target_link_directories(playa PRIVATE
#     ${FFMPEG_DIR}/lib
# )


set_target_properties(playa PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)


install(TARGETS playa
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

qt_generate_deploy_app_script(
    TARGET playa
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
