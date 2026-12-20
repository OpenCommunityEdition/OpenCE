/*
MAP_LOAD_MESSAGE.H

The two loaders supply their own labels and reasons. The stock
dismissible dialog has the same limits for both.
*/

#ifndef MAP_LOAD_MESSAGE_H
#define MAP_LOAD_MESSAGE_H

#include <stdio.h>
#include <string.h>

static void map_load_message(char const *family, char const *name, char const *reason, char *out, size_t size)
{
    size_t i;
    size_t length;
    char label[25];
    char summary[81];
    if (!out || !size) return;
    /* Keep both ends of a long name and leave detailed checks in the log. */
    if (!reason) reason="See debug.txt for details.";
    length=strlen(name);
    if (length>24) snprintf(label,sizeof(label),"%.10s...%s",name,name+length-11);
    else snprintf(label,sizeof(label),"%s",name);
    if (strlen(reason)>80) {
        length=sizeof(summary)-sizeof("... See debug.txt.");
        while (length && reason[length]!=' ') --length;
        if (!length) length=sizeof(summary)-sizeof("... See debug.txt.");
        snprintf(summary,sizeof(summary),"%.*s... See debug.txt.",(int)length,reason);
    } else snprintf(summary,sizeof(summary),"%s",reason);
    snprintf(out, size, "%s %s: %s",family,label,summary);
    for (i = 0; out[i]; i++)
        if ((unsigned char)out[i] < 32 || (unsigned char)out[i] >= 127) out[i] = '?';
}

#endif
