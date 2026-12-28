# Make a console program that can build the plugin's processor and editor.
# It links the plugin's library, so the plugin's code and JUCE are not compiled again.
function(zl_add_console_program target)
    add_executable(${target} ${ARGN})

    # The library keeps its settings private. The program needs the same ones, or the classes would differ in size.
    target_include_directories(${target} PRIVATE
            "${PROJECT_SOURCE_DIR}/source"
            $<TARGET_PROPERTY:${PROJECT_NAME},INCLUDE_DIRECTORIES>
    )
    target_compile_definitions(${target} PRIVATE
            $<TARGET_PROPERTY:${PROJECT_NAME},COMPILE_DEFINITIONS>
    )
    target_link_libraries(${target} PRIVATE
            "${PROJECT_NAME}"
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
endfunction()
