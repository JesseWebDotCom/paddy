idf_component_register(
    SRCS "paddy_ui.c" "paddy_help.c" "paddy_guide.c" "paddy_guide_ui.c" "paddy_qr.c" "paddy_mascot.c" "font_idf.c"
    INCLUDE_DIRS "."
    EMBED_FILES "fonts/Montserrat-Medium.ttf" "fonts/Montserrat-Bold.ttf"
    REQUIRES paddy_core lvgl__lvgl
)

# LVGL 9.6 marks lv_obj_add_flag and lv_obj_remove_flag deprecated but still supports them; the simulator
# renders the same calls. Move to the new setters when the project pins a newer LVGL.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-deprecated-declarations)
