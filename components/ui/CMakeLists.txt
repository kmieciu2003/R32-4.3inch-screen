file(GLOB fonts "fonts/*.c")
idf_component_register(SRCS "ui.c" "theme.c" "widgets.c" "pages.c" "picker.c" "panel.c" "faults.c" "chart.c" "choice.c" "param.c" ${fonts} INCLUDE_DIRS "." REQUIRES app car settings lvgl)
