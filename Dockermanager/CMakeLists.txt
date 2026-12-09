cmake_minimum_required(VERSION 3.16)

project(Dockermanager VERSION 0.1 LANGUAGES CXX)

# Standard C++17 sans extensions spécifiques au compilateur
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Outils automatiques Qt (MOC, UIC, RCC) et base de compilation pour l'IDE
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Dossier des fichiers .ui pour AUTOUIC
set(CMAKE_AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/forms")

# Modules Qt 6 autorisés par le sujet (Core, Gui, Widgets uniquement)
find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets)

# Liste explicite des fichiers sources, en-têtes et formulaires
set(PROJECT_SOURCES
    sources/main.cpp
    forms/mainwindow.ui

    # Vue
    headers/MainWindow.h        sources/MainWindow.cpp

    # Contrôleur et persistance
    headers/ProjectFacade.h     sources/ProjectFacade.cpp
    headers/JsonIO.h            sources/JsonIO.cpp
    headers/DockerfileIO.h      sources/DockerfileIO.cpp
    headers/ComposeExporter.h   sources/ComposeExporter.cpp

    # Moteurs de conteneurs
    headers/IContainerRuntime.h
    headers/SimulatedRuntime.h  sources/SimulatedRuntime.cpp
    headers/DockerCliRuntime.h  sources/DockerCliRuntime.cpp

    # Modèle
    headers/ProjectModel.h      sources/ProjectModel.cpp
    headers/Resource.h          sources/Resource.cpp
    headers/Stack.h             sources/Stack.cpp
    headers/Container.h         sources/Container.cpp
    headers/Image.h             sources/Image.cpp
    headers/Volume.h            sources/Volume.cpp
    headers/Network.h           sources/Network.cpp
    headers/Mount.h             sources/Mount.cpp
    headers/SubElements.h       sources/SubElements.cpp
    headers/Enums.h             sources/Enums.cpp
)

add_executable(Dockermanager ${PROJECT_SOURCES})

set_target_properties(Dockermanager PROPERTIES
    AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/forms"
)

target_include_directories(Dockermanager PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/headers"
    "${CMAKE_CURRENT_SOURCE_DIR}/sources"
    "${CMAKE_CURRENT_BINARY_DIR}/Dockermanager_autogen/include"
)

target_link_libraries(Dockermanager PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

# Activation des avertissements du compilateur (objectif : zéro warning)
if(MSVC)
    target_compile_options(Dockermanager PRIVATE /W4)
else()
    target_compile_options(Dockermanager PRIVATE -Wall -Wextra)
endif()
