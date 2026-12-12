#ifndef MCC_PAUSE_H
#define MCC_PAUSE_H

enum mcc_pause_layout {
    MCC_PAUSE_FULL,
    MCC_PAUSE_HALF,
    MCC_PAUSE_QUARTER,
    MCC_PAUSE_LAYOUT_COUNT
};

enum mcc_pause_art_kind {
    MCC_PAUSE_ART_PANEL,
    MCC_PAUSE_ART_HIGHLIGHT,
    MCC_PAUSE_ART_DIM,
    MCC_PAUSE_ART_FOOTER_PANEL,
    MCC_PAUSE_ART_OBJECTIVES_PANEL,
    MCC_PAUSE_ART_CAMPAIGN_PANEL,
    MCC_PAUSE_ART_ALERT,
    MCC_PAUSE_ART_BUTTON_A,
    MCC_PAUSE_ART_BUTTON_B,
    MCC_PAUSE_ART_FOOTER_LEFT,
    MCC_PAUSE_ART_FOOTER_CENTER,
    MCC_PAUSE_ART_FOOTER_RIGHT,
    MCC_PAUSE_ART_OBJECTIVES_LEFT,
    MCC_PAUSE_ART_OBJECTIVES_CENTER,
    MCC_PAUSE_ART_OBJECTIVES_RIGHT
};

/* Logical viewport sizes: 640x480, 640x240, 320x240. The art callback owns
 * and deduplicates its resources; highlights have normal/focused frames. */
struct mcc_pause_assets {
    long font[MCC_PAUSE_LAYOUT_COUNT];
    long small_font[MCC_PAUSE_LAYOUT_COUNT];
    long (*art)(short width, short height, enum mcc_pause_art_kind kind);
    boolean settings;
};

struct mcc_pause_tag {
    long group;
    long handle;
    char const *name;
    void *data;
};

/* Builds independent, owned definitions. The caller appends these records
 * to a copied live tag table before selecting/opening any of the widgets. */
boolean mcc_pause_build(long first_index, short first_salt, struct mcc_pause_assets const *assets);
long mcc_pause_tag_count(void);
struct mcc_pause_tag const *mcc_pause_tag_at(long ordinal);
boolean mcc_pause_owns(long handle);
/* Only these owned paragraph widgets need wrapping within their own bounds. */
boolean mcc_pause_text_wrap_needed(long handle);
long mcc_pause_select(boolean campaign, boolean network, boolean host, boolean teams,
    short local_count, boolean first_player);
/* The footer identifies its controller buttons and makes room for keyboard caps. */
short mcc_pause_key_button(long parent, long child);
short mcc_pause_key_offset(long parent, long child, short accept_width, short back_width);
void mcc_pause_dispose(void);
void mcc_pause_friendly_fire(boolean enabled);
void mcc_pause_set_forge_save_callbacks(boolean (*enabled_fn)(void), void (*trigger_fn)(void), void (*trigger_new_fn)(void));
void mcc_pause_trigger_forge_save(void);
void mcc_pause_trigger_forge_save_as_new(void);
boolean mcc_pause_needs_rebuild(void);

#endif
