add_executable(mailfs_integration_tests
    test_upload.cpp
    test_download.cpp
    test_sync.cpp
    test_list.cpp
    test_delete.cpp
    test_dedup.cpp
    test_http.cpp
)

target_link_libraries(mailfs_integration_tests PRIVATE
    mailfs_lib
    GTest::gtest_main
)

# CTest fixtures for Greenmail lifecycle
add_test(NAME StartGreenmail
    COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/start-greenmail.sh
)
set_tests_properties(StartGreenmail PROPERTIES
    FIXTURES_SETUP   GreenMailFixture
    LABELS           "integration"
)

add_test(NAME StopGreenmail
    COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/stop-greenmail.sh
)
set_tests_properties(StopGreenmail PROPERTIES
    FIXTURES_CLEANUP GreenMailFixture
    LABELS           "integration"
)

include(GoogleTest)
# PRE_TEST discovery avoids the post-build cmake invocation (which breaks on Windows
# when ENVIRONMENT property contains semicolons that are misinterpreted as cmake list separators).
gtest_discover_tests(mailfs_integration_tests
    DISCOVERY_MODE PRE_TEST
    PROPERTIES
        LABELS            "integration"
        FIXTURES_REQUIRED GreenMailFixture
        ENVIRONMENT       "IMAP_HOST=localhost\;IMAP_PORT=3993\;IMAP_USER=test\;IMAP_PASS=password"
    DISCOVERY_TIMEOUT 60
)
