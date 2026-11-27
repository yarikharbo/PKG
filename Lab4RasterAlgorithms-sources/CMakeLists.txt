cmake_minimum_required(VERSION 3.16)

project(Lab4RasterAlgorithms VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Concurrent)

# ---------------------------------------------------------------------------
# Model: чистые растровые алгоритмы и виртуальный растр.
# Никакого Qt/QPainter/QImage здесь нет — это требование изоляции рендеринга.
# ---------------------------------------------------------------------------
add_library(rasterengine STATIC
    model/IRasterTarget.h
    model/VirtualGrid.h
    model/VirtualGrid.cpp
    model/RasterEngine.h
    model/RasterEngine.cpp
    model/DemoScenes.h
    model/DemoScenes.cpp
    model/Benchmark.h
    model/Benchmark.cpp
)
target_include_directories(rasterengine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/model)

# ---------------------------------------------------------------------------
# ViewModel: параметры, запуск алгоритмов, фоновый бенчмарк.
# ---------------------------------------------------------------------------
add_library(rasterviewmodel STATIC
    viewmodel/RasterController.h
    viewmodel/RasterController.cpp
)
target_include_directories(rasterviewmodel PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/viewmodel)
target_link_libraries(rasterviewmodel PUBLIC rasterengine Qt6::Core Qt6::Gui Qt6::Concurrent)

# ---------------------------------------------------------------------------
# View: Qt Widgets, GridPainter (RasterCanvas), графики, отчёт.
# ---------------------------------------------------------------------------
add_executable(Lab4RasterAlgorithms WIN32
    view/main.cpp
    view/MainWindow.h
    view/MainWindow.cpp
    view/RasterCanvas.h
    view/RasterCanvas.cpp
    view/ChartWidget.h
    view/ChartWidget.cpp
)
target_include_directories(Lab4RasterAlgorithms PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/view)
target_link_libraries(Lab4RasterAlgorithms PRIVATE rasterviewmodel Qt6::Widgets)
