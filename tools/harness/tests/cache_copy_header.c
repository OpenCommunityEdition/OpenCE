/*
CACHE_COPY_HEADER.C (test)

A map copied to a cache file (source/cache/cache_files_windows.c): the real
cache_files_precache_map_begin and cached_map_file_write_blank_header blank
the cache file's header on the disc before the copy starts, so a copy
stopped before it writes the map's header (last) leaves a file that names no
map, not the map it held before over data the copy overwrote in part. A
file whose header cannot be blanked is not copied to. test_cache_copy_header.py
takes the code (under_test.inc).
*/

#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *HANDLE;
typedef struct { unsigned long low, high; } FILETIME;
typedef struct { long Offset; void *hEvent; } OVERLAPPED;
#define INVALID_HANDLE_VALUE ((HANDLE)(long)-1)
#define _stricmp strcmp

struct cache_file_header { char name[32]; long file_length; short scenario_type; char rest[0x800 - 38]; };
struct cached_map_file { HANDLE file; struct cache_file_header header; FILETIME last_modification_date; };

enum { NUMBER_OF_CACHED_MAP_FILES = 2 };
enum { _error_silent };

/* the cache files on the disc: their headers, and whether writes fail */
static struct cache_file_header disc[NUMBER_OF_CACHED_MAP_FILES];
static boolean writes_fail, short_write;
static struct cached_map_file map_files[NUMBER_OF_CACHED_MAP_FILES];
static struct
{
	boolean copy_in_progress;
	short open_map_file_index;
	short copying_to_map_file_index;
	char copying_to_map_file_name[32];
} cache_file_globals;
/* what the copy began with: the header of its file on the disc */
static int copies_begun;
static char disc_name_at_copy[32];
static int damaged_errors;
enum { _scenario_type_solo, _scenario_type_multiplayer, _scenario_type_main_menu };
#define match_vassert(file, line, condition, message) ((void)0)
static long CompareFileTime(FILETIME *a, FILETIME *b){return 0;}

static boolean mcc_level_name(char const *name){(void)name;return FALSE;}
static boolean mcc_share_game_downloading(char const *name){(void)name;return FALSE;}
static boolean mcc_cache_require(char const *name,long version){(void)name;(void)version;return FALSE;}
static boolean custom_edition_level_name(char const *name){(void)name;return FALSE;}
static boolean custom_edition_cache_playable(char const *name){(void)name;return FALSE;}
static char const *tag_name_strip_path(char const *name){char const *slash=strrchr(name,'\\');return slash?slash+1:name;}
static void error(int priority,char const *format,...){(void)priority;(void)format;}
static void platform_log(char const *format,...){(void)format;}
static void display_error_damaged_media(void){damaged_errors++;}
static boolean cache_files_precache_map_loaded(char const *name)
{
	short index;
	for(index=0;index<NUMBER_OF_CACHED_MAP_FILES;index++)
		if(!strcmp(map_files[index].header.name,tag_name_strip_path(name)))return TRUE;
	return FALSE;
}
static boolean cache_file_read_header_from_dvd(char const *name,struct cache_file_header *header)
{memset(header,0,sizeof(*header));snprintf(header->name,sizeof(header->name),"%s",name);header->file_length=1000;return TRUE;}
static long cache_copy_buffer_size(boolean blocking){(void)blocking;return 64;}
static void *texture_cache_steal_memory(long size){static char memory[64];(void)size;return memory;}
static struct cached_map_file *cached_map_file_get(short index){CHECK(index>=0&&index<NUMBER_OF_CACHED_MAP_FILES,"file %d",index);return &map_files[index];}
static void cache_file_get_map_path(char const *name,char *path){sprintf(path,"d:\\maps\\%s.map",name);}
static HANDLE cached_map_file_get_handle(short index){return map_files[index].file;}
static long cached_map_file_get_size(short index){(void)index;return 2000;}
static void cache_copy_begin(void *buffer,long size,HANDLE file,long file_size,char const *path)
{
	(void)buffer;(void)size;(void)file_size;(void)path;
	copies_begun++;
	snprintf(disc_name_at_copy,sizeof(disc_name_at_copy),"%s",disc[(long)file-1].name);
}
static int WriteFile(HANDLE file,void const *buffer,unsigned long size,unsigned long *written,OVERLAPPED *overlapped)
{
	long index=(long)file-1;

	CHECK(index>=0&&index<NUMBER_OF_CACHED_MAP_FILES&&overlapped&&overlapped->Offset==0&&size==sizeof(struct cache_file_header),
		"a header's write: file %ld, %lu bytes",index,size);
	if(writes_fail)
	{
		*written=0;
		return FALSE;
	}
	*written=short_write?size-1:size;
	memcpy(&disc[index],buffer,*written);
	return TRUE;
}
static void cached_map_file_invalidate(short index){map_files[index].file=INVALID_HANDLE_VALUE;}

#include "under_test.inc"

/* both cache files hold a map, on the disc and in memory */
static void world(void)
{
	short index;

	memset(&cache_file_globals,0,sizeof(cache_file_globals));
	cache_file_globals.copying_to_map_file_index=NONE;
	for(index=0;index<NUMBER_OF_CACHED_MAP_FILES;index++)
	{
		memset(&disc[index],0,sizeof(disc[index]));
		snprintf(disc[index].name,sizeof(disc[index].name),index?"carousel":"chillout");
		map_files[index].file=(HANDLE)(long)(index+1);
		map_files[index].header=disc[index];
	}
	writes_fail=short_write=FALSE;copies_begun=0;damaged_errors=0;
	cache_file_globals.open_map_file_index=NONE;
	disc_name_at_copy[0]=0;
}

int main(int argc,char **argv)
{
	const char *case_name=argc>1?argv[1]:"";
	CASE("blank_before_copy") {
		world();
		CHECK(cache_files_precache_map_begin("levels\\test\\prisoner\\prisoner",FALSE),"the copy begins");
		CHECK(copies_begun==1,"one copy");
		CHECK(!disc_name_at_copy[0],"the file names no map on the disc as the copy starts: '%s'",disc_name_at_copy);
		CHECK(!map_files[0].header.name[0],"nor in memory");
		CHECK(!strcmp(disc[1].name,"carousel")&&!strcmp(map_files[1].header.name,"carousel"),"the other file kept");
		CHECK(!cache_files_precache_map_loaded("levels\\test\\chillout\\chillout"),"so chillout is not taken to be there");
		CHECK(cache_file_globals.copy_in_progress&&cache_file_globals.copying_to_map_file_index==0,"copying to it");
	} else if (!strcmp(case_name,"write_fails") || !strcmp(case_name,"short_write")) {
		world();
		short_write=!strcmp(case_name,"short_write");
		writes_fail=!short_write;
		CHECK(!cache_files_precache_map_begin("levels\\test\\prisoner\\prisoner",TRUE),"no copy to a file that cannot be cleared");
		CHECK(!copies_begun&&!cache_file_globals.copy_in_progress,"none begun");
		CHECK(map_files[0].file==INVALID_HANDLE_VALUE,"the file used no more");
		CHECK(damaged_errors==1,"said, as other failures are");
		CHECK(!cache_files_precache_map_loaded("levels\\test\\chillout\\chillout"),"nor its old map taken to be there");
		writes_fail=short_write=FALSE;
		CHECK(cache_files_precache_map_begin("levels\\test\\prisoner\\prisoner",TRUE),"retry with the other file");
		CHECK(cache_file_globals.copying_to_map_file_index==1,"the closed file was skipped");
	} else CASE("already_there") {
		world();
		CHECK(cache_files_precache_map_begin("levels\\test\\chillout\\chillout",FALSE),"a map there");
		CHECK(!copies_begun&&!strcmp(disc[0].name,"chillout"),"is neither copied nor cleared");
	} else {
		fprintf(stderr,"unknown case %s\n",case_name);
		return 2;
	}
	return 0;
}
