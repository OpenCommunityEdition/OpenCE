/* MCC metadata and PNG interpretation, independently implemented from the
 * public PNG specification. No downloaded code, assets or image libraries. */
#include "mcc_preview_image.h"
#include "mcc_manifest.h"
#include "mcc_menu_metadata.h"
#include "png_decode.h"
#include "posix.h"
#include <stdlib.h>
#include <string.h>

void mcc_preview_image_free(struct mcc_preview_image *image)
{
    free(image->pixels);
    memset(image,0,sizeof(*image));
}

int mcc_preview_png(const unsigned char *data, unsigned size, struct mcc_preview_image *image)
{
    unsigned long width = 0, height = 0, count, i;
    unsigned char *rgba;
    memset(image,0,sizeof(*image));
    rgba = png_decode_rgba(data,size,MCC_PREVIEW_FILE_LIMIT,MCC_PREVIEW_DIMENSION_LIMIT,0,&width,&height);
    if (!rgba) return 0;
    count = width*height;
    for (i = 0; i < count; i++) {
        const unsigned char *p = rgba + i*4;
        uint32_t word = (uint32_t)p[3]<<24 | (uint32_t)p[0]<<16 | (uint32_t)p[1]<<8 | p[2];
        memcpy((uint32_t *)rgba + i,&word,sizeof(word));
    }
    image->width = (unsigned)width;
    image->height = (unsigned)height;
    image->pixels = (uint32_t *)rgba;
    return 1;
}

int mcc_preview_fit(unsigned width, unsigned height, int box_width, int box_height, int *w, int *h)
{
    if (!width || !height || width > MCC_PREVIEW_DIMENSION_LIMIT || height > MCC_PREVIEW_DIMENSION_LIMIT ||
        box_width <= 0 || box_height <= 0 || box_width > 32767 || box_height > 32767) return 0;
    *w = box_width; *h = (int)(height*(unsigned)box_width/width);
    if (*h > box_height) { *h=box_height; *w=(int)(width*(unsigned)box_height/height); }
    if (*w < 1) *w=1;
    if (*h < 1) *h=1;
    return 1;
}

/* Only explicitly listed mission/map JSON can supply images. The actual map
 * resolution supplies the root, so a local override never borrows Steam art. */
int mcc_preview_image_load(const char *level, int campaign, struct mcc_preview_image *image)
{
    char root[1024];
    struct mcc_menu_metadata *metadata;
    const struct steam_workshop_map_text *selected;
    const char *name;
    unsigned char *bytes = NULL;
    int length, valid = 0;
    memset(image,0,sizeof(*image));
    if (!mcc_manifest_package_root(level,root) || !(name = strrchr(level,'\\'))) return 0;
    name++;
    metadata = malloc(sizeof(*metadata));
    if (!metadata) return 0;
    if (!mcc_menu_metadata_load(root,campaign,metadata) || !(selected=mcc_menu_metadata_find(metadata,name))) goto done;
    bytes = malloc(MCC_PREVIEW_FILE_LIMIT);
    if (!bytes) goto done;
    length = posix_mcc_preview_read(root,selected->large,bytes,MCC_PREVIEW_FILE_LIMIT);
    valid = mcc_preview_png(bytes,(unsigned)length,image);
    if (!valid) {
        length = posix_mcc_preview_read(root,selected->thumbnail,bytes,MCC_PREVIEW_FILE_LIMIT);
        valid = mcc_preview_png(bytes,(unsigned)length,image);
    }
done:
    free(bytes); free(metadata); return valid;
}
