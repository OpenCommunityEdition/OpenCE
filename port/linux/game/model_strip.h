/*
MODEL_STRIP.H

A model part's vertex limit and its checked strip of 16-bit indices.
*/

#ifndef MODEL_STRIP_H
#define MODEL_STRIP_H

#include <stdint.h>

/* in ... a b c c d d e f ..., the repeated c and d join two strips
   without drawing a triangle between them. Keep through the first c. */
static int model_strip_missing_vertices(unsigned short const *indices,uint32_t length,
    uint32_t first,uint32_t next_vertex) {
    unsigned short const *last;
    uint32_t i;
    if (first<4 || length-first<4) return 0;
    last=indices+first-4;
    if (last[0]==last[1] || last[0]==last[2] || last[1]==last[2]) return 0;
    if (last[2]!=last[3] || indices[first]!=indices[first+1]) return 0;
    /* (a gap or a return to the part makes the boundary uncertain) */
    for (i=first+1;i<length;i++,next_vertex++)
        if (indices[i]!=next_vertex || indices[i]==0xFFFFu) return 0;
    return 1;
}

#endif
