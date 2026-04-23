add_executable(mailfs_unit_tests
    test_crypto.cpp
    test_mime.cpp
    test_fs.cpp
)

target_link_libraries(mailfs_unit_tests PRIVATE
    mailfs_lib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(mailfs_unit_tests
    DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT 30
)
