cmake_minimum_required(VERSION 3.22.1)
project("oclock" LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(ANDROID_PROJECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
get_filename_component(PARENT_DIR "${ANDROID_PROJECT_DIR}/.." ABSOLUTE)
set(ENGINE_CPP_DIR "${ANDROID_PROJECT_DIR}/../engine_cpp")
set(SDL2_SRC_DIR "${PARENT_DIR}/SDL2_src")

if(NOT EXISTS "${SDL2_SRC_DIR}/include/SDL.h")
    set(SDL2_SRC_DIR "${ANDROID_PROJECT_DIR}/../SDL2_src")
endif()

# بناء مكتبة SDL2 الساكنة/المشتركة من المصدر
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL2_SRC_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/sdl2_build")

# البحث عن رؤوس مكتبة GLM
set(GLM_CANDIDATE_DIRS
    "${PARENT_DIR}/glm"
    "${ANDROID_PROJECT_DIR}/../glm"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/glm"
    "/usr/include"
)

set(GLM_INCLUDE_DIR "")
foreach(CAND IN LISTS GLM_CANDIDATE_DIRS)
    if(EXISTS "${CAND}/glm/glm.hpp")
        set(GLM_INCLUDE_DIR "${CAND}")
        break()
    endif()
endforeach()

set(ENGINE_SOURCES
    "${ENGINE_CPP_DIR}/main.cpp"
    "${ENGINE_CPP_DIR}/main_menu.cpp"
    "${ENGINE_CPP_DIR}/world.cpp"
    "${ENGINE_CPP_DIR}/world_save.cpp"
    "${ENGINE_CPP_DIR}/shader.cpp"
    "${ENGINE_CPP_DIR}/sky.cpp"
    "${ENGINE_CPP_DIR}/inventory.cpp"
    "${ENGINE_CPP_DIR}/pause_menu.cpp"
    "${ENGINE_CPP_DIR}/renderer_utils.cpp"
    "${ENGINE_CPP_DIR}/hud_buttons.cpp"
    "${ENGINE_CPP_DIR}/pixel_font.cpp"
    "${ENGINE_CPP_DIR}/social_panel.cpp"
    "${ENGINE_CPP_DIR}/network_social.cpp"
)

add_library(main SHARED ${ENGINE_SOURCES})

target_include_directories(main PRIVATE
    "${ENGINE_CPP_DIR}"
    "${SDL2_SRC_DIR}/include"
)

if(GLM_INCLUDE_DIR)
    target_include_directories(main PRIVATE "${GLM_INCLUDE_DIR}")
endif()

target_compile_definitions(main PRIVATE
    __ANDROID__
    USE_GLES3
    ENABLE_TOUCH_UI
    GLM_ENABLE_EXPERIMENTAL
)

find_library(GLESV3_LIB GLESv3)
find_library(EGL_LIB EGL)
find_library(ANDROID_LIB android)
find_library(LOG_LIB log)

target_link_libraries(main PRIVATE
    SDL2::SDL2
    ${GLESV3_LIB}
    ${EGL_LIB}
    ${ANDROID_LIB}
    ${LOG_LIB}
    m
)