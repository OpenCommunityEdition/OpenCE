/* The MCC canvas is 960p, while native UI/HUD coordinates are 480p.
 * Keep full-resolution texture samples and convert only screen geometry. */
#include "cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "game/players.h"
#include "game/game.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/weapon_hud_interface_definition.h"
#include "interface/unit_hud_interface_definition.h"
#include "units/units.h"
#include "units/unit_definitions.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/xbox/rasterizer_xbox_hardware_bitmaps.h"
#include "mcc_cache.h"
#include "mcc_hud_draw.h"
#include "custom_edition_cache.h"
#include "custom_edition_hud_scale.h"
#include "hud_button_layout.h"
#include "controller_glyphs.h"
#include <string.h>

long halo_screen_width(void);
int config_boolean(char const *name);
long hud_hires_asset_count(void);
char const *hud_hires_asset_tag(long asset);
void hud_hires_register_placeholder(long asset, unsigned long const *texture);
void xgpu_mcc_texture_unbind(unsigned long const *resource);

static struct {
    struct bitmap_data *bitmap;
    long asset;
    boolean attempted;
} mcc_buttons[14];
static short mcc_buttons_style;
static short mcc_weapon_frame=NONE;
static boolean mcc_native_view;
static struct bitmap_data const *mcc_hud_mask;
static real mcc_hud_mask_scale=1.0f;

/* A recognized unit HUD establishes the safe frame of this player's view.
 * Its messages and ammunition panels share that origin even when their
 * contents/offsets have been customized. Keep every authored offset and
 * child anchor; unknown unit layouts retain the existing component policy.
 * This is per draw, since players and vehicle occupants can use different HUDs. */
void mcc_hud_view_begin(long unit_index)
{
    struct unit_datum const *unit;
    struct unit_definition const *definition;
    struct unit_hud_interface_definition const *hud;
    long index;
    mcc_native_view=FALSE;
    if (!mcc_cache_tags_loaded()) return;
    unit=unit_try_and_get(unit_index);
    if (!unit) return;
    definition=unit_definition_get(unit->definition_index);
    index=unit_definition_get_active_hud_index(definition,local_player_count()>1);
    if (index==NONE) return;
    hud=tag_get('unhi',index);
    if (mcc_cache_contains(hud,sizeof(*hud)))
        mcc_native_view=hud->absolute_placement.pad==MCC_HUD_NATIVE_FRAME;
}

void mcc_hud_view_end(void)
{
    mcc_native_view=FALSE;
}

/* The outermost populated parent owns the inherited layout. A weapon can
 * replace its ammunition artwork without relocating that parent's counter.
 * Empty/crosshair-only parents cannot override an authored child layout.
 * Scope the choice to this draw, never to the shared tag or another player. */
void mcc_hud_weapon_frame_begin(long hud_index)
{
    struct weapon_hud_interface_definition const *hud;
    short depth,frame=FALSE,corner=NONE;
    mcc_weapon_frame=NONE;
    if (!mcc_cache_tags_loaded()) return;
    mcc_weapon_frame=FALSE;
    for (depth=0;hud_index!=NONE && depth<16;depth++) {
        hud=tag_get('wphi',hud_index);
        if (!mcc_cache_contains(hud,sizeof(*hud))) return;
        if (hud->statics.count || hud->meters.count || hud->numbers.count || hud->overlays.count) {
            /* A hierarchy spanning distinct authored anchors keeps the MCC
             * frame; only a common inherited corner uses stock safe margins. */
            if (corner!=NONE && corner!=hud->absolute_placement.corner) return;
            corner=hud->absolute_placement.corner;
            frame=hud->absolute_placement.pad==MCC_HUD_NATIVE_FRAME;
        }
        hud_index=hud->parent_hud.index;
    }
    if (hud_index==NONE) mcc_weapon_frame=frame;
}

void mcc_hud_weapon_frame_end(void)
{
    mcc_weapon_frame=NONE;
}

void mcc_hud_glyphs_dispose(void)
{
    long i;
    for (i=0;i<14;i++) if (mcc_buttons[i].bitmap) {
        hud_hires_register_placeholder(mcc_buttons[i].asset,NULL);
        xgpu_mcc_texture_unbind(mcc_buttons[i].bitmap->hardware_format);
        bitmap_delete(mcc_buttons[i].bitmap);
    }
    memset(mcc_buttons,0,sizeof(mcc_buttons));
}

/* Identify the controller entry, not its sequence: custom weapon/pickup
 * icons can use the same sequence numbers and must retain their artwork. */
static short mcc_hud_button_index(struct icon_hud_element_definition const *icon)
{
    short i;
    struct icon_hud_element_definition const *buttons;
    if (!hud_globals) return NONE;
    buttons=hud_globals->messaging.button_icons.address;
    if (!buttons) return NONE;
    for (i=0;i<18 && i<hud_globals->messaging.button_icons.count;i++)
        if (icon==buttons+i) return i<6 ? i :
            config_boolean("display.high_res_hud") ? hud_button_control_slot(i,
                icon->frame_rate>0 ? game_time_get()/icon->frame_rate : 0) : NONE;
    return NONE;
}

static struct bitmap_data const *mcc_hud_button_bitmap(short index)
{
    static char const *names[]={"ui\\shell\\bitmaps\\a_butn","ui\\shell\\bitmaps\\b_butn",
        "ui\\shell\\bitmaps\\x_butn","ui\\shell\\bitmaps\\y_butn",
        "mcc\\buttons\\black","mcc\\buttons\\white"};
    static char const *classic_names[]={"ui\\hud\\buttons\\classic_a","ui\\hud\\buttons\\classic_b",
        "ui\\hud\\buttons\\classic_x","ui\\hud\\buttons\\classic_y",
        "ui\\hud\\buttons\\classic_black","ui\\hud\\buttons\\classic_white"};
    static char const *gem_names[]={"ui\\hud\\buttons\\gem_a","ui\\hud\\buttons\\gem_b",
        "ui\\hud\\buttons\\gem_x","ui\\hud\\buttons\\gem_y",
        "mcc\\buttons\\black","mcc\\buttons\\white"};
    long asset;
    struct bitmap_data *bitmap;
    short style;
    if (index<0 || index>=14 || (index>=6 && !config_boolean("display.high_res_hud"))) return NULL;
    /* Keep the established MCC low-res path; the style belongs to High-Res HUD. */
    style=config_boolean("display.high_res_hud") ? controller_glyph_style() : 2;
    if (style>=3) style=0;
    if (style!=mcc_buttons_style) {
        mcc_hud_glyphs_dispose();
        mcc_buttons_style=style;
    }
    if (mcc_buttons[index].attempted) return mcc_buttons[index].bitmap;
    mcc_buttons[index].attempted=TRUE;
    for (asset=0;asset<hud_hires_asset_count();asset++) {
        if (strcmp(hud_hires_asset_tag(asset),index>=6 ? hud_button_control_name(index) : style==0 ? classic_names[index] :
            style==1 ? gem_names[index] : names[index])) continue;
        /* Reuse OpenCE's embedded hand-drawn buttons. The placeholder has
         * the embedded layout, independent of the MCC sprite sheet. */
        bitmap=bitmap_2d_new(index>=6 ? 64 : 32,index>=6 ? 64 : 32,0,11);
        if (!bitmap) return NULL;
        if (!rasterizer_bitmap_new(bitmap)) {bitmap_delete(bitmap);return NULL;}
        hud_hires_register_placeholder(asset,bitmap->hardware_format);
        mcc_buttons[index].asset=asset;
        mcc_buttons[index].bitmap=bitmap;
        return bitmap;
    }
    return NULL;
}

/* Menu artwork has straight alpha; the gameplay HUD's multiply-add blend
 * would expose RGB stored under transparent pixels around the button. */
static void mcc_hud_button_draw(struct bitmap_data const *bitmap, real x, real bottom,
    real scale, pixel32 color, short index)
{
    struct rasterizer_dynamic_screen_geometry_parameters parameters;
    struct dynamic_screen_vertex vertices[4];
    short i;
    real y=bottom-26.0f*scale;
    real width=21.0f*scale, height=26.0f*scale;
    real u=21.0f/32.0f,v=26.0f/32.0f;
    if (index>=6) {
        width=(index<8 ? 44.0f : 32.0f)*scale;
        height=(index<8 ? 33.0f : 34.0f)*scale;
        y=bottom-13.0f*scale-height*0.5f;
        u=(index<8 ? 50.0f : 36.0f)/64.0f;v=(index<8 ? 35.0f : 40.0f)/64.0f;
        hud_button_control_bounds(index,&x,&y,&width,&height);
    }
    if (config_boolean("display.high_res_hud"))
        hud_button_face_bounds(mcc_buttons_style,index,&x,&y,&width,&height);
    memset(&parameters,0,sizeof(parameters));
    parameters.map[0]=(struct bitmap_data *)bitmap;
    parameters.map_texture_scale[0].i=parameters.map_texture_scale[0].j=1.0f;
    parameters.map_scale[0].i=parameters.map_scale[0].j=1.0f;
    parameters.framebuffer_blend_function=index>=6 ? 7 : 0; /* HUD blend for sticks/triggers */
    for (i=0;i<4;i++) {
        boolean right=((i+1)&2)!=0, bottom=i>1;
        vertices[i].position.x=x+(right ? width : 0.0f);
        vertices[i].position.y=y+(bottom ? height : 0.0f);
        vertices[i].texture_coordinates.x=right ? u : 0.0f;
        vertices[i].texture_coordinates.y=bottom ? v : 0.0f;
        vertices[i].color=index>=6 ? color : (color&0xFF000000UL)|0xFFFFFFUL;
    }
    rasterizer_psuedo_dynamic_screen_quad_draw(&parameters,vertices);
}

/* MCC child anchors are 0=inherited, 1..9=the nine absolute anchors.
 * The field occupies offset 6 in a weapon HUD element header (native pad).
 * Resolve into caller-owned storage, never into the shared parent tag. */
struct hud_absolute_placement_definition const *mcc_hud_child_placement(
    struct hud_absolute_placement_definition const *parent, void const *element,
    struct hud_absolute_placement_definition *storage)
{
    unsigned short child;
    if (!mcc_cache_tags_loaded()) return parent;
    memcpy(&child,(unsigned char const *)element+6,sizeof(child));
    if (!child || child>9) return parent;
    *storage=*parent;
    storage->corner=(short)(child-1);
    return storage;
}

real mcc_hud_canvas_scale(void)
{
    return mcc_cache_tags_loaded() ? 0.5f : 1.0f;
}

real mcc_hud_bitmap_scale(long bitmap_group_index)
{
    struct bitmap_group const *group;
    if (!mcc_cache_tags_loaded() || bitmap_group_index==NONE) return 1.0f;
    group=bitmap_group_get(bitmap_group_index);
    return group->flags&(0x10|0x80) ? 0.25f : 0.5f;
}

/* Screen-effect masks have no HUD placement: their coordinates are native
 * screen pixels. Apply the bitmap's half-size flag, not the placement canvas
 * factor. Borrow the mask only during this view's synchronous HUD effect;
 * cinematic masks and the renderer's viewport fallback retain their units.
 * A Custom Edition map's mask takes its Halo PC HUD scale flags the same way:
 * the halopc-restored sniper scope's, four times the stock one's pixels, at
 * a quarter (custom_edition_hud_scale.c). */
void mcc_hud_mask_begin(struct bitmap_data const *bitmap)
{
    boolean custom_edition = custom_edition_cache_tags_loaded();

    mcc_hud_mask=(mcc_cache_tags_loaded() || custom_edition) && bitmap && bitmap->tag_index!=NONE ? bitmap : NULL;
    if (!mcc_hud_mask)
        mcc_hud_mask_scale=1.0f;
    else if (custom_edition)
        mcc_hud_mask_scale=custom_edition_hud_bitmap_scale(bitmap->tag_index);
    else
        mcc_hud_mask_scale=mcc_hud_bitmap_scale(bitmap->tag_index)/mcc_hud_canvas_scale();
}

void mcc_hud_mask_end(void)
{
    mcc_hud_mask=NULL;
    mcc_hud_mask_scale=1.0f;
}

void mcc_hud_mask_transform(struct bitmap_data const *bitmap,
    real_vector2d *size,real_vector2d *texture_scale)
{
    if (!bitmap || bitmap!=mcc_hud_mask) return;
    size->i*=mcc_hud_mask_scale;
    size->j*=mcc_hud_mask_scale;
    /* Both linear pixel coordinates and normalized texture coordinates
     * already have their base transform; preserve it while changing units. */
    texture_scale->i/=mcc_hud_mask_scale;
    texture_scale->j/=mcc_hud_mask_scale;
}

boolean mcc_hud_icon_draw(long bitmap_group_index, struct bitmap_data const *bitmap,
    real_rectangle2d const *clip, rectangle2d *cursor, pixel32 color,
    struct icon_hud_element_definition const *icon, boolean menu)
{
    real viewport_scale, pixel_scale, offset_scale, advance;
    point2d point;
    if (!mcc_cache_tags_loaded()) return FALSE;
    viewport_scale=!menu && local_player_count()>1 ? 0.75f : 1.0f;
    if (!menu) {
        short button_index;
        struct bitmap_data const *button;
        /* MCC identifies its own entries; authored pickup/weapon icons retain
         * their map artwork. The optional glyph service owns only new styles. */
        if (config_boolean("display.high_res_hud") && hud_globals &&
            hud_globals->messaging.button_icons.address) {
            short entry;
            struct icon_hud_element_definition const *buttons=hud_globals->messaging.button_icons.address;
            for (entry=0;entry<18 && entry<hud_globals->messaging.button_icons.count;entry++)
                if (icon==buttons+entry && controller_glyph_draw_with_release(controller_glyph_style(),entry,icon,cursor,color,xgpu_mcc_texture_unbind))
                    return TRUE;
        }
        button_index=mcc_hud_button_index(icon);
        button=mcc_hud_button_bitmap(button_index);
        if (button) {
            /* Match the native High-Res HUD's 21x26 face, capital center
             * and text advance. Low-res MCC retains its existing geometry. */
            boolean high_res=config_boolean("display.high_res_hud");
            real button_scale=viewport_scale*(high_res ? 1.0f : 20.0f/26.0f);
            real x=cursor->x0+(high_res ? 4.0f : 2.0f)*viewport_scale;
            real bottom=draw_unicode_string_capital_middle(cursor,L"")+
                (high_res ? 13.0f : 10.0f)*viewport_scale;
            if (!high_res) {x=(short)x;bottom=(short)bottom;}
            /* Preserve the icon opacity override used by the bitmap path. */
            mcc_hud_button_draw(button,x,bottom,button_scale,icon->flags&2 ? icon->color : color,button_index);
            if (high_res)
                cursor->x0+=(short)((button_index<4 ? 22.0f : button_index<6 ? 20.0f :
                    button_index<8 ? 45.0f : 33.0f)*viewport_scale);
            else
                cursor->x0=(short)(x+21.0f*button_scale-3.0f*viewport_scale);
            return TRUE;
        }
    }
    pixel_scale=viewport_scale*mcc_hud_bitmap_scale(bitmap_group_index);
    /* Native gameplay icons use bitmap units for offsets and text advance,
     * truncating each scaled offset before adding it to the text cursor. */
    offset_scale=menu ? viewport_scale : pixel_scale;
    if (menu) {
        point.x=(short)(cursor->x0+icon->offset.x*offset_scale+1.0f);
        point.y=(short)(cursor->y1-icon->offset.y*offset_scale-2.0f);
    } else {
        point.x=cursor->x0+(short)(icon->offset.x*offset_scale);
        point.y=cursor->y1-(short)(icon->offset.y*offset_scale);
    }
    if (menu) {
        /* A map's HUD icon baseline may be custom-authored for its messages.
         * Native pause labels use the selected UI font instead. Align their
         * glyphs to its capitals, without resizing or changing the font. The
         * empty string measures this same line without introducing wrapping. */
        real height=(clip ? clip->y1-clip->y0 : 1.0f)*bitmap->height*pixel_scale;
        point.y=(short)(draw_unicode_string_capital_middle(cursor,L"")+height*0.5f);
    }
    hud_draw_bitmap_direct(bitmap,_hud_anchor_bottom_left,&point,clip,pixel_scale,0.0f,
        icon->flags&2 ? icon->color : color,FALSE);
    advance=icon->width_offset*offset_scale;
    if (!(icon->flags&4)) {
        real width=(clip ? clip->x1-clip->x0 : 1.0f)*bitmap->width;
        advance=menu ? advance+width*pixel_scale : (width+icon->width_offset)*pixel_scale;
    }
    cursor->x0=(short)(point.x+advance);
    return TRUE;
}

/* The four edge-center anchors are H1A additions (5..8). Keep them in
 * MCC tags and handle them here instead of changing the native enum. */
static boolean mcc_hud_edge(short anchor)
{
    return mcc_cache_tags_loaded() && anchor>=5 && anchor<=8;
}

static short mcc_hud_frame_inset(short gap,long maximum)
{
    return gap>4 ? (short)MIN(gap-gap/3,maximum) : 0;
}

boolean mcc_hud_anchor_point(short anchor, struct hud_placement_definition const *placement,
    struct bitmap_data const *bitmap, real scale, rectangle2d const *window,
    rectangle2d const *viewport, point2d *point)
{
    real x,y;
    rectangle2d frame;
    long horizontal_inset;
    if (!mcc_cache_tags_loaded() || anchor<0 || anchor>8 || anchor==4) return FALSE;
    if (anchor<4 && (mcc_native_view || (mcc_weapon_frame!=NONE ? mcc_weapon_frame :
        placement->pad==MCC_HUD_NATIVE_FRAME))) return FALSE;
    horizontal_inset=halo_screen_width()/20;
    /* MCC's 2.5% title-safe frame versus the Xbox's 7.5%. Derive each
     * player's frame from its viewport; leave the small split-screen seam
     * inset alone. Cap the correction at 5% of the 480p screen so zoom
     * layouts retain their extra inset. Centre anchors use the native path. */
    frame=*window;
    frame.x0-=mcc_hud_frame_inset(window->x0-viewport->x0,horizontal_inset);
    frame.x1+=mcc_hud_frame_inset(viewport->x1-window->x1,horizontal_inset);
    frame.y0-=mcc_hud_frame_inset(window->y0-viewport->y0,24);
    frame.y1+=mcc_hud_frame_inset(viewport->y1-window->y1,24);
    if (anchor<4) {
        x=(anchor&1 ? frame.x1 : frame.x0)+placement->offset.x*scale*(anchor&1 ? -1 : 1);
        y=(anchor&2 ? frame.y1 : frame.y0)+placement->offset.y*scale*(anchor&2 ? -1 : 1);
    } else {
        x=(anchor==7 ? frame.x0 : anchor==8 ? frame.x1 : (frame.x0+frame.x1)*0.5f);
        y=(anchor==5 ? frame.y0 : anchor==6 ? frame.y1 : (frame.y0+frame.y1)*0.5f);
        x+=placement->offset.x*scale*(anchor==8 ? -1.0f : 1.0f);
        y+=placement->offset.y*scale*(anchor==6 ? -1.0f : 1.0f);
    }
    x-=viewport->x0;y-=viewport->y0;
    if (bitmap) {
        if (anchor<4) {
            x+=(bitmap->registration_point.x-(anchor&1 ? bitmap->width : 0))*scale;
            y+=(bitmap->registration_point.y-(anchor&2 ? bitmap->height : 0))*scale;
        } else {
            x+=(bitmap->registration_point.x-(anchor==8 ? bitmap->width : anchor<=6 ? bitmap->width*0.5f : 0))*scale;
            y+=(bitmap->registration_point.y-(anchor==6 ? bitmap->height : anchor>=7 ? bitmap->height*0.5f : 0))*scale;
        }
    }
    point->x=(short)x;point->y=(short)y;
    return TRUE;
}

boolean mcc_hud_anchor_bounds(short anchor, real width, real height, real_rectangle2d *bounds)
{
    if (!mcc_hud_edge(anchor)) return FALSE;
    bounds->x0=anchor==8 ? -width : anchor<=6 ? -width*0.5f : 0;
    bounds->y0=anchor==6 ? -height : anchor>=7 ? -height*0.5f : 0;
    bounds->x1=bounds->x0+width;bounds->y1=bounds->y0+height;
    return TRUE;
}

boolean mcc_hud_anchor_number(short anchor, real width, real origin, short *cursor)
{
    if (!mcc_hud_edge(anchor)) return FALSE;
    *cursor=(short)(origin+(anchor<=6 ? width*0.5f : anchor==7 ? width : 0));
    return TRUE;
}

/* Warthog Rally authors centered, non-wrapping titles in a 160-unit box,
 * including trophy messages wider than that box. Keep the authored anchor
 * but give these lines room to reach the screen edge. Wrapping titles keep
 * their authored layout (text flag bit 0); only temporary draw bounds change. */
void mcc_hud_title_bounds(rectangle2d *bounds, short justification, unsigned long flags)
{
    long width, margin;
    if (!mcc_cache_tags_loaded() || (flags&1)) return;
    width=MIN(halo_screen_width(),SHORT_MAX);
    if (bounds->x0<0 || bounds->x1>width || bounds->x0>=bounds->x1) return;
    switch (justification) {
    case 0: bounds->x1=(short)width; break;
    case 1: bounds->x0=0; break;
    case 2:
        margin=MIN(bounds->x0,width-bounds->x1);
        bounds->x0-=(short)margin;
        bounds->x1+=(short)margin;
        break;
    }
}
