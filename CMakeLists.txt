cmake_minimum_required(VERSION 3.10)

# 设置交叉编译
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
# 这里指定的路径必须是绝对路径
set(CMAKE_C_COMPILER /usr/local/arm-linux/bin/arm-linux-gcc)
set(CMAKE_CXX_COMPILER /usr/local/arm-linux/bin/arm-linux-g++)

project(lvgl)

set(CMAKE_C_STANDARD 99)#C99 # lvgl officially support C99 and above
set(CMAKE_CXX_STANDARD 17)#C17
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)

add_subdirectory(lvgl)
target_include_directories(lvgl PUBLIC ${PROJECT_SOURCE_DIR})

# 收集 src 目录下所有 .c 文件
file(GLOB SRC_FILES "code/src/*.c")
# 收集 font 目录下所有 .c 文件
file(GLOB FONT_FILES "font/*.c")
#set(FONT_FILES font/app_music.c font/app_video.c font/app_photo.c)

add_executable(main
    main.c
    mouse_cursor_icon.c
    ${SRC_FILES}
    ${FONT_FILES}
)
include_directories(${PROJECT_SOURCE_DIR}/code/include)
include_directories(${PROJECT_SOURCE_DIR}/font)

# 注释掉这行，如果要使用DRM驱动，则需要放开这行
# include(${CMAKE_CURRENT_LIST_DIR}/lvgl/tests/FindLibDRM.cmake)
# include_directories(${Libdrm_INCLUDE_DIRS})

# 注释掉下面三个，这个是在PC端使用的
# find_package(SDL2)
# find_package(SDL2_image)
# include_directories(${SDL2_INCLUDE_DIRS} ${SDL2_IMAGE_INCLUDE_DIRS})

target_link_libraries(main lvgl lvgl::examples lvgl::demos lvgl::thorvg ${SDL2_LIBRARIES} m pthread)
add_custom_target (run COMMAND ${EXECUTABLE_OUTPUT_PATH}/main DEPENDS main)

# ========== 🔽【远程部署 + 启动 gdbserver】==========

# 注意：要安装 sshpass 以及开发板支持 gdbserver（静态版本推荐）
add_custom_command(TARGET main POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E echo "Uploading to target device..."
        # 上传主程序和数据
        COMMAND sshpass -p "1" scp ${EXECUTABLE_OUTPUT_PATH}/main root@172.40.1.122:/home/e_terminal
        COMMENT "Uploading binary and launching gdbserver on embedded device"
)