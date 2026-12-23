add_library(TASGui STATIC
    TASMainWindow.h
    TASMainWindow.cpp
    ProjectOverviewPage.h
    ProjectOverviewPage.cpp
    NewProjectDialog.h
    NewProjectDialog.cpp
    ModulePlaceholderPage.h
    ModulePlaceholderPage.cpp
)

target_include_directories(TASGui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(TASGui PUBLIC
    TASCore
    TASModel
    Qt5::Widgets
    Qt5::Gui
    Qt5::Core
)
