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
find_package(OpenCV QUIET COMPONENTS core imgproc imgcodecs highgui videoio)

# Если стандартный поиск ничего не нашёл — пробуем типичные расположения установки.
if(NOT OpenCV_FOUND)
    set(_opencv_candidates
        "$ENV{OpenCV_DIR}"
        "$ENV{HOME}/opencv/build/install"
        "$ENV{OPENCV_DIR}"
        "$ENV{ProgramFiles}/opencv/build"
        "$ENV{LOCALAPPDATA}/opencv/build"
        "C:/opencv/build/install"
        # Каталог OpenCVConfig.cmake в конкретной архитектуре — надёжнее
        "D:/opencv/build-mingw/install/x64/mingw/lib"
        "D:/opencv/build-mingw/install"
        "D:/opencv/build"
    )
    foreach(_dir IN LISTS _opencv_candidates)
        if(_dir AND EXISTS "${_dir}")
            set(OpenCV_DIR "${_dir}")
            find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs highgui videoio)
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
    videoprocessor.h videoprocessor.cpp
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

# ---------- Тесты ядра (CTest) ----------
# Тесты не зависят от Qt — проверяют только OpenCV-ядро (ImageProcess).
enable_testing()
add_executable(testImageProcess tests/testimageprocess.cpp imageprocess.cpp)
target_include_directories(testImageProcess PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(testImageProcess PRIVATE ${OpenCV_LIBS})
add_test(NAME core_tests COMMAND testImageProcess)

# DLL OpenCV, нужные при запуске, кладём рядом и с exe, и с тестами.
# Путь берём из импортированных целей OpenCV, а не из строки по шаблону.
set(_opencv_runtime_dlls "")
foreach(_cv_target opencv_core opencv_imgproc opencv_imgcodecs opencv_highgui opencv_videoio)
    if(TARGET ${_cv_target})
        get_property(_cv_loc TARGET ${_cv_target} PROPERTY IMPORTED_LOCATION_RELEASE)
        if(NOT _cv_loc)
            get_property(_cv_loc TARGET ${_cv_target} PROPERTY IMPORTED_LOCATION)
        endif()
        if(_cv_loc)
            get_filename_component(_cv_dir "${_cv_loc}" DIRECTORY)
            file(GLOB _cv_dlls "${_cv_dir}/*.dll")
            foreach(_cv_dll ${_cv_dlls})
                list(APPEND _opencv_runtime_dlls "${_cv_dll}")
            endforeach()
        endif()
    endif()
endforeach()
foreach(_cv_target ImageProcessingStudio testImageProcess)
    foreach(_cv_dll ${_opencv_runtime_dlls})
        add_custom_command(TARGET ${_cv_target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${_cv_dll}" "$<TARGET_FILE_DIR:${_cv_target}>"
        )
    endforeach()
endforeach()

# Копирование файла стилей рядом с exe: пользователь может править
# style.qss без пересборки — приложение подхватит изменения при запуске.
add_custom_command(TARGET ImageProcessingStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/style.qss" "$<TARGET_FILE_DIR:ImageProcessingStudio>"
)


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

