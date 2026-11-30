cmake_minimum_required(VERSION 3.20)
project(cg LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT cg_week13)

# --- GLFW және GLM: CMake оларды GitHub-тан өзі жүктейді ---
include(FetchContent)

set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND  OFF CACHE BOOL "" FORCE)  # қосымша пакеттер керек болмасын

FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4 GIT_SHALLOW TRUE)
FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(glfw glm)

find_package(OpenGL REQUIRED)

# --- Әр апта — бөлек бағдарлама: week01/main.cpp -> cg_week01 ---
#   cmake -B build && cmake --build build
#   ./build/bin/cg_week01 ... ./build/bin/cg_week13
foreach(WEEK week01 week02 week03 week04 week05 week06 week07 week08 week09 week10 week11 week12 week13)
    add_executable(cg_${WEEK}
        ${WEEK}/main.cpp
        external/glad/src/gl.c
    )
    target_include_directories(cg_${WEEK} PRIVATE
        external/glad/include
        external/stb
    )
    target_link_libraries(cg_${WEEK} PRIVATE OpenGL::GL glfw glm::glm)
    # Ассеттерді кодта табу үшін (11-аптадан бастап керек)
    target_compile_definitions(cg_${WEEK} PRIVATE
        ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
    )
endforeach()
