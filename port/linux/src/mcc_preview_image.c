/* MCC metadata and PNG interpretation, independently implemented from the
 * public PNG specification. No downloaded code, assets or image libraries. */
#include "mcc_preview_image.h"
#include "mcc_manifest.h"
#include "mcc_menu_metadata.h"
#include "png_decode.h"
#include "posix.h"
#include <ctype.h>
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

static int read_preview(const char *root, const char *path, int folder, unsigned char *bytes, struct mcc_preview_image *image)
{
    const char *prefix = "assets/";
    int length;

    /* (steam_workshop_read_map normalizes both path separators to '/') */
    if (folder) {
        unsigned i;
        for (i = 0; prefix[i]; i++)
            if (tolower((unsigned char)path[i]) != prefix[i]) return 0;
    }
    length = posix_mcc_preview_read(root,path,bytes,MCC_PREVIEW_FILE_LIMIT);
    return length > 0 && mcc_preview_png(bytes,(unsigned)length,image);
}

/* resolve the package from the map so a local override never borrows Steam artwork */
int mcc_preview_image_load(const char *level, int campaign, int folder, struct mcc_preview_image *image)
{
    char root[1024];
    struct mcc_menu_metadata *metadata;
    const struct steam_workshop_map_text *selected;
    const char *name;
    unsigned char *bytes = NULL;
    int valid = 0;
    memset(image,0,sizeof(*image));
    if (!mcc_manifest_package_root(level,root) || !(name = strrchr(level,'\\'))) return 0;
    name++;
    metadata = malloc(sizeof(*metadata));
    if (!metadata) return 0;
    if (!mcc_menu_metadata_load(root,campaign,metadata) || !metadata->count) goto done;
    /* (use the package's first listed map, independent of the browser's sort order) */
    if (folder) name = metadata->maps[0].name;
    selected = mcc_menu_metadata_find(metadata,name);
    if (!selected) goto done;
    bytes = malloc(MCC_PREVIEW_FILE_LIMIT);
    if (!bytes) goto done;
    valid = read_preview(root,selected->large,folder,bytes,image) ||
        read_preview(root,selected->thumbnail,folder,bytes,image);
done:
    free(bytes); free(metadata); return valid;
}
