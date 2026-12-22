/* MCC download staging and package file checks.
 * Remote paths are validated before reaching this boundary. Staging
 * refuses existing links and special files again on the host.
 * Exclusive ownership protects against remote senders, not a local process
 * with the same user's authority concurrently replacing the data directory. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "posix.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <stdint.h>
#else
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
#include <sys/file.h>
#endif
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#endif

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
/* The configured directory can have any name. A package or metadata
folder named mcc_maps below it must never move the link checks down. */
static char maps_folder[2048];
static size_t maps_length;

void posix_mcc_share_set_maps(const char *folder)
{
    maps_length=0;
    if (!folder[0]) return;
#ifdef _WIN32
    maps_length=GetFullPathNameA(folder,sizeof(maps_folder),maps_folder,NULL);
    if (maps_length>=sizeof(maps_folder)) { maps_length=0;return; }
#else
    if (strlen(folder)>=sizeof(maps_folder)) return;
    strcpy(maps_folder,folder);
    maps_length=strlen(folder);
#endif
    while (maps_length && (maps_folder[maps_length-1]=='/' || maps_folder[maps_length-1]=='\\'))
        maps_folder[--maps_length]=0;
}

static int under_maps_folder(const char *path)
{
    if (!maps_length) return 0;
#ifdef _WIN32
    if (_strnicmp(path,maps_folder,maps_length)) return 0;
#else
    if (strncmp(path,maps_folder,maps_length)) return 0;
#endif
    return !path[maps_length] || path[maps_length]=='/' || path[maps_length]=='\\';
}

#endif

/* The folders the MCC code manages or reads packages from: links and special
 * files are refused from the first of them down. The folders above it (the
 * data root, the home folder, a Steam root such as ~/.steam/steam, which is a
 * link on Linux) are the user's own layout and are not checked. A path that
 * names none of them is checked from its root. */
static int managed_folder(const char *component, size_t length)
{
    static const char *const names[]={ "mcc_maps", "mcc_staging", "steamapps" };
    size_t i,j;
    for (i=0;i<sizeof(names)/sizeof(names[0]);i++) {
        if (strlen(names[i])!=length) continue;
        for (j=0;j<length;j++) {
            char c=component[j];
            if (c>='A' && c<='Z') c=(char)(c-'A'+'a');
            if (c!=names[i][j]) break;
        }
        if (j==length) return 1;
    }
    return 0;
}

int posix_mcc_share_path_safe(const char *name)
{
    char path[2048];
    size_t i,start,length,checked;
    size_t boundary=0;
    int missing=0;
    if (!name || !*name || strlen(name)>=sizeof(path)) return 0;
#ifdef _WIN32
    length=GetFullPathNameA(name,sizeof(path),path,NULL);
    if (!length || length>=sizeof(path)) return 0;
    /* Only ordinary drive-root paths; device namespaces and UNC roots are not
     * destinations for managed downloads. Installed package reads are separate. */
    if (length<3 || path[1]!=':' || (path[2]!='\\' && path[2]!='/') || strchr(path+2,':')) return 0;
    start=3;
#else
    strcpy(path,name); length=strlen(path); start=path[0]=='/' ? 1 : 0;
    /* (the data root is "." when the game starts next to maps/) */
    if (path[0]=='.' && path[1]=='/' && path[2]) start=2;
#endif
#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
    if (under_maps_folder(path)) boundary=maps_length;
#endif
    /* Stop at the configured library or the first managed folder above it. */
    checked=start;
    for (i=start;i<=length;i++) {
        if (path[i] && path[i]!='/' && path[i]!='\\') continue;
        if (i==boundary) break;
        if (i>checked && managed_folder(path+checked,i-checked)) break;
        checked=i+1;
    }
    if (i>length) checked=start;
    for (i=start;i<=length;i++) {
        char saved;
        if (path[i] && path[i]!='/' && path[i]!='\\') continue;
        if (i==start) { start=i+1; continue; }
        if ((i-start==1 && path[start]=='.') ||
            (i-start==2 && path[start]=='.' && path[start+1]=='.')) return 0;
        saved=path[i]; path[i]=0;
        if (!missing && start>=checked) {
#ifdef _WIN32
            DWORD attributes=GetFileAttributesA(path);
            if (attributes==INVALID_FILE_ATTRIBUTES) {
                DWORD error=GetLastError();
                if (error!=ERROR_FILE_NOT_FOUND && error!=ERROR_PATH_NOT_FOUND) return 0;
                missing=1;
            } else if ((attributes&FILE_ATTRIBUTE_REPARSE_POINT) ||
                (saved && !(attributes&FILE_ATTRIBUTE_DIRECTORY)) || (attributes&FILE_ATTRIBUTE_DEVICE)) return 0;
#else
            struct stat status;
            if (lstat(path,&status)) {
                if (errno!=ENOENT) return 0;
                missing=1;
            } else if (S_ISLNK(status.st_mode) ||
                (saved ? !S_ISDIR(status.st_mode) : !S_ISDIR(status.st_mode) && !S_ISREG(status.st_mode))) return 0;
#endif
        }
        path[i]=saved; start=i+1;
    }
    return 1;
}

int posix_mcc_share_publish(const char *from, const char *to)
{
    if (!posix_mcc_share_path_safe(from) || !posix_mcc_share_path_safe(to)) return 0;
#ifdef _WIN32
    /* MoveFile fails for an existing target; no REPLACE_EXISTING flag. */
    return MoveFileA(from,to)!=0;
#elif defined(__linux__) && defined(SYS_renameat2)
    return syscall(SYS_renameat2,AT_FDCWD,from,AT_FDCWD,to,1 /* RENAME_NOREPLACE */)==0;
#else
    /* OPFS uses the MCC direct-stage commit strategy instead. Never weaken
     * native directory publication to a check followed by replacing rename. */
    errno=ENOTSUP;
    return 0;
#endif
}

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
/* Keep the empty file beside the staging directory. Unlinking a lock file
would let another downloader lock a different inode for the same package. */
int posix_mcc_share_lock(const char *path)
{
    int descriptor;
#ifdef _WIN32
    HANDLE handle;
    BY_HANDLE_FILE_INFORMATION info;
#else
    struct stat status;
#endif

    if (!posix_mcc_share_path_safe(path)) return -1;
#ifdef _WIN32
    handle=CreateFileA(path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if (handle==INVALID_HANDLE_VALUE) return -1;
    if (GetFileType(handle)!=FILE_TYPE_DISK || !GetFileInformationByHandle(handle,&info) ||
        info.nNumberOfLinks!=1 || (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE))) {
        CloseHandle(handle); return -1;
    }
    descriptor=_open_osfhandle((intptr_t)handle,_O_RDWR|_O_BINARY|_O_NOINHERIT);
    if (descriptor<0) CloseHandle(handle);
#else
    descriptor=open(path,O_CREAT|O_RDWR|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
    if (descriptor>=0 && (fstat(descriptor,&status) || !S_ISREG(status.st_mode) ||
        status.st_nlink!=1 || flock(descriptor,LOCK_EX|LOCK_NB))) {
        close(descriptor); descriptor=-1;
    }
#endif
    return descriptor;
}
#endif

int posix_mcc_share_open(const char *path)
{
    int descriptor;
#ifdef _WIN32
    HANDLE handle;
    BY_HANDLE_FILE_INFORMATION info;
#else
    struct stat status;
#endif
    if (!posix_mcc_share_path_safe(path)) return -1;
#ifdef _WIN32
    handle=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,NULL);
    if (handle==INVALID_HANDLE_VALUE) return -1;
    if (GetFileType(handle)!=FILE_TYPE_DISK || !GetFileInformationByHandle(handle,&info) ||
        (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE))) {
        CloseHandle(handle); return -1;
    }
    descriptor=_open_osfhandle((intptr_t)handle,_O_RDONLY|_O_BINARY);
    if (descriptor<0) CloseHandle(handle);
#else
    descriptor=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if (descriptor>=0 && (fstat(descriptor,&status) || !S_ISREG(status.st_mode))) {
        close(descriptor); descriptor=-1;
    }
#endif
    return descriptor;
}

void posix_mcc_share_close(int descriptor)
{
    if (descriptor<0) return;
#ifdef _WIN32
    _close(descriptor);
#else
    close(descriptor);
#endif
}

int posix_mcc_share_remove(const char *path, int directory)
{
    if ((directory!=0 && directory!=1) || !posix_mcc_share_path_safe(path)) return 0;
#ifdef _WIN32
    return directory ? RemoveDirectoryA(path)!=0 : DeleteFileA(path)!=0;
#else
    return (directory ? rmdir(path) : unlink(path))==0;
#endif
}
