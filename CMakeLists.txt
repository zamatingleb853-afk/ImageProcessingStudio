cmake_minimum_required(VERSION 3.16)

project(ImageProcessingStudio VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets LinguistTools)

# OpenCV: сначала стандартный поиск (OpenCV_DIR из аргумента -D, окружение,
# системная установка). Он не зависит от абсолютных путей конкретного компьютера.
find_package(OpenCV QUIET COMPONENTS core imgproc imgcodecs highgui)

# Если стандартный поиск ничего не нашёл — пробуем типичные расположения установки.
if(NOT OpenCV_FOUND)
    set(_opencv_candidates
        "$ENV{OpenCV_DIR}"
        "$ENV{HOME}/opencv/build/install"
        "$ENV{OPENCV_DIR}"
        "$ENV{ProgramFiles}/opencv/build"
        "$ENV{LOCALAPPDATA}/opencv/build"
        "C:/opencv/build/install"
        "D:/opencv/build-mingw/install"
        "D:/opencv/build"
    )
    foreach(_dir IN LISTS _opencv_candidates)
        if(_dir AND EXISTS "${_dir}")
            set(OpenCV_DIR "${_dir}")
            find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs highgui)
            break()
        endif()
    endforeach()

    if(NOT OpenCV_FOUND)
        message(FATAL_ERROR
            "OpenCV не найден. Укажите путь установки аргументом configure:\n"
            "  cmake -DOpenCV_DIR=<путь к OpenCVConfig.cmake> ...\n"
            "или поместите OpenCV в стандартное место и установите "
            "переменную окружения OpenCV_DIR.")
    endif()
endif()

set(TS_FILES ImageProcessingStudio_ru_RU.ts)

set(PROJECT_SOURCES
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    ${TS_FILES}
    imageprocess.h imageprocess.cpp
    imageview.h imageview.cpp
    analyzeimage.h analyzeimage.cpp
    analysisworker.h analysisworker.cpp
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(ImageProcessingStudio
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
    # For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
else()
    if(ANDROID)
        add_library(ImageProcessingStudio SHARED
            ${PROJECT_SOURCES}
        )
        # For more information, see https://doc.qt.io/qt-6/qmake-manual.html
    else()
        add_executable(ImageProcessingStudio
            ${PROJECT_SOURCES}
        )
    endif()

    qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
endif()

# Исходная директория нужна, чтобы ui_mainwindow.h мог подключить
# "imageview.h" (promoted widget из .ui).
target_include_directories(ImageProcessingStudio PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(ImageProcessingStudio PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    ${OpenCV_LIBS}
)

# Автоматическое копирование DLL OpenCV рядом с исполняемым файлом
set(OpenCV_RUNTIME_BIN "${OpenCV_DIR}/${OpenCV_ARCH}/${OpenCV_RUNTIME}/bin")
file(GLOB OpenCV_RUNTIME_DLLS "${OpenCV_RUNTIME_BIN}/*.dll")
foreach(dll_file ${OpenCV_RUNTIME_DLLS})
    add_custom_command(TARGET ImageProcessingStudio POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll_file}" "$<TARGET_FILE_DIR:ImageProcessingStudio>"
    )
endforeach()


if(${QT_VERSION} VERSION_LESS 6.1.0)
    set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.ImageProcessingStudio)
endif()
set_target_properties(ImageProcessingStudio PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS ImageProcessingStudio
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(ImageProcessingStudio)
endif()

