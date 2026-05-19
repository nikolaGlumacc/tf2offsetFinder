cmake_minimum_required(VERSION 3.10)
project(TF2_Memory_Reader CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Define the source files
set(TF2_SOURCES
    src/main.cpp
    src/memory/memory.cpp
    src/memory/scanner.cpp
    src/overlay/overlay.cpp
    # ImGui Core
    src/imgui/imgui.cpp
    src/imgui/imgui_draw.cpp
    src/imgui/imgui_widgets.cpp
    src/imgui/imgui_tables.cpp
    src/imgui/imgui_demo.cpp
    src/imgui/imgui_internal.h
    # ImGui Backends
    src/imgui/backends/imgui_impl_win32.cpp
    src/imgui/backends/imgui_impl_dx11.cpp
)

# Create the executable with the source list
add_executable(TF2_Memory_Reader ${TF2_SOURCES})

# Add include directories for your project and ImGui
target_include_directories(TF2_Memory_Reader PRIVATE
    src
    src/memory
    src/overlay
    src/math
    src/tf2
    src/imgui
    src/imgui/backends
)

# Link necessary libraries for overlay and ImGui (adjust as needed for your overlay implementation)
target_link_libraries(TF2_Memory_Reader PRIVATE
    kernel32.lib user32.lib gdi32.lib winspool.lib shell32.lib ole32.lib oleaut32.lib uuid.lib comdlg32.lib advapi32.lib
    d3d11.lib # Required for DirectX 11 backend
    dxgi.lib  # Required for DirectX 11 backend
)