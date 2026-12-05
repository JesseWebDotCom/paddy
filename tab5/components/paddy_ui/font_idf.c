/* The TTF is embedded by CMakeLists.txt (EMBED_FILES). The simulator build makes its own font_data.c. */
#include <stddef.h>

extern const unsigned char font_start[] asm("_binary_Montserrat_Medium_ttf_start");
extern const unsigned char font_end[] asm("_binary_Montserrat_Medium_ttf_end");

const unsigned char *paddy_font_data(size_t *len) {
    *len = (size_t)(font_end - font_start);
    return font_start;
}
