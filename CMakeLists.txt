cmake_minimum_required(VERSION 3.10)

project(Aello_Edit)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(CMakeFiles/doxygen.cmake)

add_doxygen_input(
    "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/"
)

if(NOT TARGET Aello::Aello)
    find_package(Aello CONFIG QUIET)
    if(Aello_FOUND)
        message(STATUS "Aello_Edit: using installed Aello package (${Aello_DIR})")
    else()
        message(STATUS "Aello_Edit: Aello package not found, building submodules/Aello from source")
        add_subdirectory(submodules/Aello)
    endif()
endif()

if(NOT TARGET Aello::GUI)
    find_package(Aello_GUI CONFIG QUIET)
    if(Aello_GUI_FOUND)
        message(STATUS "Aello_Edit: using installed Aello_GUI package (${Aello_GUI_DIR})")
    else()
        message(STATUS "Aello_Edit: Aello_GUI package not found, building submodules/Aello_GUI from source")
        add_subdirectory(submodules/Aello_GUI)
    endif()
endif()

if(NOT TARGET Aello::Physics)
    find_package(Aello_Physics CONFIG QUIET)
    if(Aello_Physics_FOUND)
        message(STATUS "Aello_Edit: using installed Aello_Physics package (${Aello_Physics_DIR})")
    else()
        message(STATUS "Aello_Edit: Aello_Physics package not found, building submodules/Aello_Physics from source")
        add_subdirectory(submodules/Aello_Physics)
    endif()
endif()

include_directories(include)

file(GLOB_RECURSE SOURCES "source/*.cpp")

add_executable(Aello_Edit ${SOURCES})
target_link_libraries(Aello_Edit PUBLIC Aello::Aello Aello::GUI Aello::Physics)

# ImGuizmo - the in-viewport translate/rotate/scale manipulator. Two files, both
# depending only on imgui.h + imgui_internal.h, which Aello::GUI already exports.
target_sources(Aello_Edit PRIVATE submodules/ImGuizmo/src/ImGuizmo.cpp)
target_include_directories(Aello_Edit PRIVATE submodules/ImGuizmo/src)

set(AELLO_EDIT_LOCAL_RPATH_ORIGIN "$ORIGIN")
if(APPLE)
    set(AELLO_EDIT_LOCAL_RPATH_ORIGIN "@loader_path")
endif()
set_target_properties(Aello_Edit PROPERTIES
    BUILD_RPATH "${AELLO_EDIT_LOCAL_RPATH_ORIGIN}"
    INSTALL_RPATH "${AELLO_EDIT_LOCAL_RPATH_ORIGIN}"
)

aello_gui_add_shaders(Aello_Edit)

# AelloEdit's own reference-grid shader (SceneViewportLayer's grid floor plane) -
# a fixed asset bundled with the editor itself, not something an opened project
# provides, so it's compiled the same way as the engine's own demo shaders
# (AelloTest/CMakeLists.txt's aello_add_shaders() call), not through the
# runtime ShaderCompiler an opened project's own materials use.
aello_add_shaders(Aello_Edit ${CMAKE_CURRENT_SOURCE_DIR}/shaders)

aello_add_fonts(Aello_Edit ${CMAKE_CURRENT_SOURCE_DIR}/fonts)

# Baked at configure time for ShaderEditorPanel's runtime glslc/dxc invocation -
# mirrors AelloEngine/CMakeFiles/shaders.cmake's own compiler discovery/selection,
# since a live editor tool can't re-run CMake's find_program() itself. Empty
# string (not unset) when a compiler isn't found, so the .cpp can check with a
# plain runtime string-emptiness test instead of #ifdef.
find_program(AELLO_EDIT_GLSLC_EXECUTABLE glslc)
find_program(AELLO_EDIT_DXC_EXECUTABLE dxc)
if(NOT AELLO_EDIT_GLSLC_EXECUTABLE)
    set(AELLO_EDIT_GLSLC_EXECUTABLE "")
endif()
if(NOT AELLO_EDIT_DXC_EXECUTABLE)
    set(AELLO_EDIT_DXC_EXECUTABLE "")
endif()
set(AELLO_EDIT_SHADER_INCLUDE_DIR "")
if(DEFINED AELLO_ENGINE_SHADER_INCLUDE_DIR AND EXISTS "${AELLO_ENGINE_SHADER_INCLUDE_DIR}")
    set(AELLO_EDIT_SHADER_INCLUDE_DIR "${AELLO_ENGINE_SHADER_INCLUDE_DIR}")
endif()
target_compile_definitions(Aello_Edit PRIVATE
    AELLO_EDIT_GLSLC_PATH="${AELLO_EDIT_GLSLC_EXECUTABLE}"
    AELLO_EDIT_DXC_PATH="${AELLO_EDIT_DXC_EXECUTABLE}"
    AELLO_EDIT_SHADER_INCLUDE_DIR="${AELLO_EDIT_SHADER_INCLUDE_DIR}"
)

finalize_doxygen_input()
