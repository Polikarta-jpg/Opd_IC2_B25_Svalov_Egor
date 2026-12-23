cmake_minimum_required(VERSION 3.16)
project(ExamSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_PREFIX_PATH "C:/Qt/6.11.0/mingw_64")

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)

add_executable(ExamSystem
        main.cpp
        DatabaseManager.h
        DatabaseManager.cpp
        MainWindow.h
        MainWindow.cpp
        ApplicantWidgets.h
        ApplicantWidgets.cpp
        ExaminerWidgets.h
        ExaminerWidgets.cpp
        AdminWidgets.h
        AdminWidgets.cpp
)

target_link_libraries(ExamSystem PRIVATE
        Qt6::Widgets
        Qt6::Sql
)