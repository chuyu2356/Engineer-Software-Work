add_library(TASModel STATIC
    ModelImporter.h
    ModelImporter.cpp
    ModelService.h
    ModelService.cpp
    TrussModelView.h
    TrussModelView.cpp
    ModelManagerPage.h
    ModelManagerPage.cpp
)

target_include_directories(TASModel PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(TASModel PUBLIC
    TASCore
    Qt5::Widgets
    Qt5::Gui
    Qt5::Core
)
