#ifndef MCC_MENU_PREVIEW_H
#define MCC_MENU_PREVIEW_H
struct mcc_map_browser;
struct rasterizer_dynamic_screen_geometry_parameters;
union rectangle2d;
/* Only the MCC display range on the level-picture tag is intercepted. */
short mcc_menu_preview_index(long bitmap_tag, short frame);
boolean mcc_menu_preview_draw(short index, union rectangle2d const *bounds, union rectangle2d const *clip,
    unsigned long color, struct rasterizer_dynamic_screen_geometry_parameters *parameters);
struct bitmap_data *mcc_menu_preview_bitmap(short index, union rectangle2d *source);
struct bitmap_data *mcc_menu_preview_row(struct mcc_map_browser const *browser, short row, union rectangle2d *source);
void mcc_menu_preview_clear(void);
#endif
