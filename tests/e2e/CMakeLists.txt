if(NOT DEFINED ENV{QQ_IMAP_USER})
    message(STATUS "QQ_IMAP_USER not set — skipping e2e tests")
    return()
endif()

add_executable(mailfs_e2e_tests
    test_qq.cpp
)

target_link_libraries(mailfs_e2e_tests PRIVATE
    mailfs_lib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(mailfs_e2e_tests
    PROPERTIES LABELS "e2e"
    DISCOVERY_TIMEOUT 60
)
