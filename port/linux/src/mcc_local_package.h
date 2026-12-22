/* Local MCC packages retain their virtual identity in either disk layout. */
#ifndef MCC_LOCAL_PACKAGE_H
#define MCC_LOCAL_PACKAGE_H

/* Empty keeps the data root's mcc_maps and mcc_staging folders. */
const char *mcc_local_maps_override(void);

/* Resolve a package-relative file under the selected maps folder.
Direct package files win over nested copies. */
int mcc_local_package_path(const char *request, const char *maps, char *path, unsigned long size);

#endif
