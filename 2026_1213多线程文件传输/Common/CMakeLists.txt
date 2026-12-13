add_library(ft_common INTERFACE)
add_library(FileTransfer::Common ALIAS ft_common)

target_sources(ft_common
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include/const.h"
)

target_include_directories(ft_common
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(ft_common
    INTERFACE
        Boost::headers
        nlohmann_json::nlohmann_json
)