add_executable(ft_server
    src/main.cpp
    src/MsgNode.cpp
    src/ConfigMgr.cpp
    src/AsioIOServicePool.cpp
    src/CServer.cpp
    src/CSession.cpp
    src/UserMgr.cpp
    src/LogicSystem.cpp
    src/base64.cpp
    src/UploadPath.cpp
    src/LogicWorker.cpp
    src/FileWorker.cpp
    src/FileSystem.cpp
)

target_include_directories(ft_server
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(ft_server
    PRIVATE
        FileTransfer::Common
        Boost::system
)

set(FT_SERVER_RUNTIME_CONFIG_DIR "${CMAKE_BINARY_DIR}/bin/config")

add_custom_command(TARGET ft_server POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${FT_SERVER_RUNTIME_CONFIG_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/config/config.ini"
        "${FT_SERVER_RUNTIME_CONFIG_DIR}/config.ini"
    COMMENT "Copying server configuration"
    VERBATIM
)
