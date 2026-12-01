add_executable(request-context-tests request-context-tests.cc)
target_link_libraries(request-context-tests PRIVATE gtest gmock qbox-common)
add_test(NAME request-context-tests COMMAND request-context-tests)
