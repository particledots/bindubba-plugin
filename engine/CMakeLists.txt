# The SWITCHYARD engine. Plain C++17, no JUCE, no plugin code.

add_library(switchyard_engine STATIC src/Engine.cpp)
target_include_directories(switchyard_engine PUBLIC include)
target_compile_features(switchyard_engine PUBLIC cxx_std_17)

if(SWITCHYARD_BUILD_TESTS)
    add_executable(switchyard_engine_test tests/engine_test.cpp)
    target_link_libraries(switchyard_engine_test PRIVATE switchyard_engine)
    add_test(NAME engine COMMAND switchyard_engine_test)
endif()
