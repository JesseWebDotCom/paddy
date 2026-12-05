idf_component_register(
    SRCS "paddy_ui.c" "font_idf.c"
    INCLUDE_DIRS "."
    EMBED_FILES "fonts/Montserrat-Medium.ttf"
    REQUIRES paddy_core lvgl__lvgl
)
