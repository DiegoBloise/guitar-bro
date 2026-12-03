cmake_minimum_required(VERSION 3.20)

project(guitarbro VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Concurrent Xml)
find_package(ZLIB REQUIRED)

add_executable(guitarbro
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/tabwidget.cpp
    src/tabwidget.h
    src/model/score.h
    src/io/scoreio.h
    src/io/scoreio.cpp
    src/io/gpxdetector.h
    src/io/gpxdetector.cpp
    src/io/gpxfilesystem.h
    src/io/gpxfilesystem.cpp
    src/io/qzipreader_p.h
    src/io/qzipreader_p.cpp
    src/io/gpxreader.h
    src/io/gpxreader.cpp
    src/io/gpifreader.h
    src/io/gpifreader.cpp
    src/io/musicxmlio.h
    src/io/musicxmlio.cpp
    src/io/midio.h
    src/io/midio.cpp
    src/io/asciitabio.h
    src/io/asciitabio.cpp
    src/io/jsonio.h
    src/io/jsonio.cpp
)

target_include_directories(guitarbro PRIVATE src)
target_link_libraries(guitarbro PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Concurrent Qt6::Xml ZLIB::ZLIB)
set_target_properties(guitarbro PROPERTIES OUTPUT_NAME GuitarBro)
