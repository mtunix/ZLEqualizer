# Sound tests: they build the DSP and the controller without the plugin's interface.
juce_add_console_app(${PROJECT_NAME}_Tests PRODUCT_NAME "${PROJECT_NAME}_Tests")

file(GLOB TestFiles CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp")
file(GLOB_RECURSE TestedFiles CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/source/dsp/*.cpp")
target_sources(${PROJECT_NAME}_Tests PRIVATE
        ${TestFiles}
        ${TestedFiles}
        "${PROJECT_SOURCE_DIR}/source/zlp/controller.cpp"
)
target_include_directories(${PROJECT_NAME}_Tests PRIVATE "${PROJECT_SOURCE_DIR}/source")
target_compile_features(${PROJECT_NAME}_Tests PRIVATE cxx_std_20)
target_compile_definitions(${PROJECT_NAME}_Tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)
target_link_libraries(${PROJECT_NAME}_Tests PRIVATE
        juce::juce_audio_processors
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
        hwy
)

add_test(NAME ${PROJECT_NAME}_Tests COMMAND ${PROJECT_NAME}_Tests)
