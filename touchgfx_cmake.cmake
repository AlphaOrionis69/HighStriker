enable_language(C CXX ASM)

file(GLOB_RECURSE TOUCHGFX_TARGET_SOURCES
    "${CMAKE_SOURCE_DIR}/TouchGFX/App/*.c"
    "${CMAKE_SOURCE_DIR}/TouchGFX/target/*.c"
    "${CMAKE_SOURCE_DIR}/TouchGFX/target/*.cpp"
)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${TOUCHGFX_TARGET_SOURCES})

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    "${CMAKE_SOURCE_DIR}/TouchGFX/App"
    "${CMAKE_SOURCE_DIR}/TouchGFX/target"
    "${CMAKE_SOURCE_DIR}/TouchGFX/target/generated"
)
