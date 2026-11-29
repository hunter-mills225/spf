if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/plot_sine.cpp")
    message(FATAL_ERROR "SPF_BUILD_PLOTS requires examples/plot_sine.cpp")
endif()

include(FetchContent)
find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)

set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "Build GLFW examples")
set(GLFW_BUILD_TESTS OFF CACHE BOOL "Build GLFW tests")
set(GLFW_BUILD_DOCS OFF CACHE BOOL "Build GLFW documentation")

FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.3.8
    GIT_SHALLOW TRUE
)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.93.0
    GIT_SHALLOW TRUE
)
FetchContent_Declare(implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG 72de27832d1e6299bcc930ce01073d899d420392
)
FetchContent_MakeAvailable(glfw imgui implot)

add_library(imgui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp"
)
target_include_directories(imgui PUBLIC
    "${imgui_SOURCE_DIR}"
    "${imgui_SOURCE_DIR}/backends"
)
target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

add_library(implot STATIC
    "${implot_SOURCE_DIR}/implot.cpp"
    "${implot_SOURCE_DIR}/implot_items.cpp"
)
target_include_directories(implot PUBLIC "${implot_SOURCE_DIR}")
target_link_libraries(implot PUBLIC imgui)

foreach(plot_example IN ITEMS plot_sine plot_decimation)
    add_executable(${plot_example} ${plot_example}.cpp)
    target_link_libraries(${plot_example} PRIVATE spf_headers implot Threads::Threads)
    if(APPLE)
        target_compile_definitions(${plot_example} PRIVATE GL_SILENCE_DEPRECATION)
    endif()
endforeach()
