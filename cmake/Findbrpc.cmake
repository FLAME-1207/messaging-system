include(FindPackageHandleStandardArgs)

if(NOT IM_BRPC_ROOT)
    message(FATAL_ERROR "IM_BRPC_ROOT must point to the brpc build output directory")
endif()

find_path(BRPC_INCLUDE_DIR
    NAMES brpc/server.h
    PATHS "${IM_BRPC_ROOT}/include"
    NO_DEFAULT_PATH
)

find_library(BRPC_LIBRARY
    NAMES brpc
    PATHS "${IM_BRPC_ROOT}/lib"
    NO_DEFAULT_PATH
)

find_path(GFLAGS_INCLUDE_DIR NAMES gflags/gflags.h)
find_library(GFLAGS_LIBRARY NAMES gflags)
find_path(LEVELDB_INCLUDE_DIR NAMES leveldb/db.h)
find_library(LEVELDB_LIBRARY NAMES leveldb)
find_library(PROTOC_LIBRARY NAMES protoc)

find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)

find_package_handle_standard_args(brpc
    REQUIRED_VARS
        BRPC_INCLUDE_DIR
        BRPC_LIBRARY
        GFLAGS_INCLUDE_DIR
        GFLAGS_LIBRARY
        LEVELDB_INCLUDE_DIR
        LEVELDB_LIBRARY
        PROTOC_LIBRARY
)

if(brpc_FOUND AND NOT TARGET brpc::brpc)
    if(NOT TARGET gflags::gflags)
        add_library(gflags::gflags UNKNOWN IMPORTED)
        set_target_properties(gflags::gflags PROPERTIES
            IMPORTED_LOCATION "${GFLAGS_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${GFLAGS_INCLUDE_DIR}"
        )
    endif()

    add_library(brpc::brpc UNKNOWN IMPORTED)

    set_target_properties(brpc::brpc PROPERTIES
        IMPORTED_LOCATION "${BRPC_LIBRARY}"
        INTERFACE_COMPILE_DEFINITIONS "__const__=__unused__"
        INTERFACE_INCLUDE_DIRECTORIES "${BRPC_INCLUDE_DIR};${LEVELDB_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES "protobuf::libprotobuf;${PROTOC_LIBRARY};${LEVELDB_LIBRARY};gflags::gflags;OpenSSL::SSL;OpenSSL::Crypto;ZLIB::ZLIB;Threads::Threads;${CMAKE_DL_LIBS};rt"
    )
endif()

mark_as_advanced(
    BRPC_INCLUDE_DIR
    BRPC_LIBRARY
    GFLAGS_INCLUDE_DIR
    GFLAGS_LIBRARY
    LEVELDB_INCLUDE_DIR
    LEVELDB_LIBRARY
    PROTOC_LIBRARY
)
