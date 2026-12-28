# Interfejs na komputerze: ten sam kod co na płytce, LVGL rysuje do pamięci.
cmake_minimum_required(VERSION 3.16)
project(ui_test C)
set(CMAKE_C_STANDARD 17)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(LV ${ROOT}/managed_components/lvgl__lvgl)

file(GLOB_RECURSE LV_SRC ${LV}/src/*.c)
add_library(lvgl STATIC ${LV_SRC})
target_include_directories(lvgl PUBLIC ${LV} ${LV}/include)
# Jak w sdkconfig.defaults
target_compile_definitions(lvgl PUBLIC LV_CONF_SKIP LV_LVGL_H_INCLUDE_SIMPLE LV_FONT_FMT_TXT_LARGE=1
  LV_USE_STDLIB_MALLOC=LV_STDLIB_CLIB LV_DEF_REFR_PERIOD=16)
target_compile_options(lvgl PRIVATE -O2 -w)

file(GLOB APP_SRC ${ROOT}/components/car/*.c ${ROOT}/components/vag/*.c ${ROOT}/components/settings/settings_default.c
  ${ROOT}/components/settings/settings_valid.c ${ROOT}/components/ui/*.c ${ROOT}/components/ui/fonts/*.c ${ROOT}/main/sim.c)
add_executable(ui_test main.c ${APP_SRC})
target_include_directories(ui_test PRIVATE ${ROOT}/components/car ${ROOT}/components/vag ${ROOT}/components/sdlog ${ROOT}/components/settings
  ${ROOT}/components/ui ${ROOT}/components/app/include ${ROOT}/main ${ROOT}/tests/host)
target_compile_options(ui_test PRIVATE -g -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all)
target_link_options(ui_test PRIVATE -fsanitize=address,undefined)
target_link_libraries(ui_test lvgl m)
