find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Network)

qt_standard_project_setup()

qt_add_executable(ft_client
    WIN32
    include/ClientController.h
    include/mainwindow.h
    src/ClientController.cpp
    src/main.cpp
    src/mainwindow.cpp
    ui/mainwindow.ui
    include/Singleton.h
    include/TcpClient.h
    src/TcpClient.cpp
    include/LogicMgr.h
    src/LogicMgr.cpp

)

target_include_directories(ft_client
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

set_target_properties(ft_client PROPERTIES
    AUTOUIC ON
    AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/ui"
    AUTOMOC ON
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(ft_client
    PRIVATE
        FileTransfer::Common
        Qt6::Network
        Qt6::Widgets
)

install(TARGETS ft_client
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)
