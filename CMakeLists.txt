cmake_minimum_required(VERSION 3.20)
project(KeaAnalyzer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)
find_package(PkgConfig REQUIRED)
pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)
find_package(PostgreSQL REQUIRED)

add_executable(kea
  src/gui/MainWindow.cpp
  src/gui/MainWindow.h
  src/gui/MainWindow.ui

  src/gui/HistoryDialog.cpp
  src/gui/HistoryDialog.h
  src/gui/HistoryDialog.ui

  src/gui/UnlockDialog.cpp
  src/gui/UnlockDialog.h
  src/gui/UnlockDialog.ui
  src/main.cpp
  src/network/HttpClient.cpp
  src/analysis/PassiveAnalyzer.cpp
  src/analysis/ActiveAnalyzer.cpp
  src/core/ScanEngine.cpp
  src/core/Crawler.cpp
  resources/resources.qrc
  src/storage/Storage.cpp
  src/storage/StorageHistory.cpp
  src/report/ReportExporter.cpp
  src/report/ReportFile.cpp
  sql/queries.qrc
)

target_include_directories(kea PRIVATE src includes)
target_link_libraries(kea PRIVATE Qt6::Widgets Qt6::Concurrent PkgConfig::CURL PostgreSQL::PostgreSQL)
