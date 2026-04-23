include(FetchContent)

# ── libcurl ──────────────────────────────────────────────────────────────────
set(BUILD_CURL_EXE       OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS    OFF CACHE BOOL "" FORCE)
set(CURL_USE_LIBPSL      OFF CACHE BOOL "" FORCE)
set(CURL_USE_LIBSSH2     OFF CACHE BOOL "" FORCE)
set(CURL_USE_LIBSSH      OFF CACHE BOOL "" FORCE)
set(CURL_USE_WOLFSSH     OFF CACHE BOOL "" FORCE)
set(USE_LIBIDN2          OFF CACHE BOOL "" FORCE)
set(CURL_ZLIB            OFF CACHE BOOL "" FORCE)
set(CURL_BROTLI          OFF CACHE BOOL "" FORCE)
set(CURL_ZSTD            OFF CACHE BOOL "" FORCE)
set(USE_NGHTTP2          OFF CACHE BOOL "" FORCE)
set(ENABLE_UNICODE       OFF CACHE BOOL "" FORCE)
set(CURL_DISABLE_DICT    ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_FILE    ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_FTP     ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_GOPHER  ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_LDAP    ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_MQTT    ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_POP3    ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_RTSP    ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_SMB     ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_SMTP    ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_TELNET  ON  CACHE BOOL "" FORCE)
set(CURL_DISABLE_TFTP    ON  CACHE BOOL "" FORCE)
set(HTTP_ONLY            OFF CACHE BOOL "" FORCE)

if(WIN32)
    set(CURL_USE_SCHANNEL   ON  CACHE BOOL "" FORCE)
    set(CURL_USE_OPENSSL    OFF CACHE BOOL "" FORCE)
else()
    set(CURL_USE_OPENSSL    ON  CACHE BOOL "" FORCE)
    set(CURL_USE_SCHANNEL   OFF CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(
    curl
    GIT_REPOSITORY https://github.com/curl/curl.git
    GIT_TAG        curl-8_12_1
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(curl)

# ── SQLiteCpp ─────────────────────────────────────────────────────────────────
set(SQLITECPP_RUN_CPPLINT   OFF CACHE BOOL "" FORCE)
set(SQLITECPP_RUN_CPPCHECK  OFF CACHE BOOL "" FORCE)
set(SQLITECPP_BUILD_TESTS   OFF CACHE BOOL "" FORCE)
set(SQLITECPP_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    SQLiteCpp
    GIT_REPOSITORY https://github.com/SRombauts/SQLiteCpp.git
    GIT_TAG        3.3.2
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(SQLiteCpp)

# ── nlohmann/json ─────────────────────────────────────────────────────────────
set(JSON_BuildTests    OFF CACHE BOOL "" FORCE)
set(JSON_Install       OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

# ── yaml-cpp ──────────────────────────────────────────────────────────────────
set(YAML_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(YAML_CPP_BUILD_TESTS   OFF CACHE BOOL "" FORCE)
set(YAML_CPP_BUILD_TOOLS   OFF CACHE BOOL "" FORCE)
set(YAML_CPP_BUILD_CONTRIB OFF CACHE BOOL "" FORCE)
set(YAML_CPP_INSTALL       OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    yaml-cpp
    GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
    GIT_TAG        0.8.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(yaml-cpp)

# ── cpp-httplib (header-only) ─────────────────────────────────────────────────
FetchContent_Declare(
    httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG        v0.18.5
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(httplib)

# ── Google Test ───────────────────────────────────────────────────────────────
set(BUILD_GMOCK            ON  CACHE BOOL "" FORCE)
set(INSTALL_GTEST          OFF CACHE BOOL "" FORCE)
if(MSVC)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(googletest)
