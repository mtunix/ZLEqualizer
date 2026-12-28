# Every tests/test_*.cpp is picked up by itself. Each holds a juce::UnitTest with one static instance.
file(GLOB TestFiles CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp")
zl_add_console_program(${PROJECT_NAME}_Tests main.cpp ${TestFiles})
target_compile_definitions(${PROJECT_NAME}_Tests PRIVATE ZL_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
add_test(NAME ${PROJECT_NAME}_Tests COMMAND ${PROJECT_NAME}_Tests)
