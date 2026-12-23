add_subdirectory(Common)
add_subdirectory(Model)
add_subdirectory(MainWindow)
add_subdirectory(App)

if(BUILD_TESTING)
    add_subdirectory(Tests)
endif()
