set(MAILFS_LIB_SOURCES
    config/config.cpp
    imap/client.cpp
    imap/retry.cpp
    imap/folder.cpp
    imap/uid_ops.cpp
    imap/append.cpp
    imap/fetch.cpp
    mime/builder.cpp
    mime/parser.cpp
    store/db.cpp
    store/block_store.cpp
    store/sync_state.cpp
    store/account_store.cpp
    fs/splitter.cpp
    fs/merger.cpp
    sync/syncer.cpp
    upload/uploader.cpp
    download/downloader.cpp
    dedup/dedup.cpp
    http/file_list.cpp
    http/file_download.cpp
    http/file_upload.cpp
    http/config_api.cpp
    http/server.cpp
)

# Static library shared between the executable and tests
add_library(mailfs_lib STATIC ${MAILFS_LIB_SOURCES})

target_include_directories(mailfs_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(NOT WIN32)
    find_package(OpenSSL REQUIRED)
    target_link_libraries(mailfs_lib PUBLIC OpenSSL::SSL OpenSSL::Crypto)
endif()

target_link_libraries(mailfs_lib PUBLIC
    CURL::libcurl
    SQLiteCpp
    nlohmann_json::nlohmann_json
    yaml-cpp::yaml-cpp
    httplib::httplib
)

if(WIN32)
    target_link_libraries(mailfs_lib PUBLIC ws2_32 crypt32)
    target_compile_definitions(mailfs_lib PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# Executable
add_executable(mailfs main.cpp)
target_link_libraries(mailfs PRIVATE mailfs_lib)

install(TARGETS mailfs RUNTIME DESTINATION bin)
