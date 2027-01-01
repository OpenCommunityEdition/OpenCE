/* Reading a profile from the Load Game list and saving over it. */
#include "harness.h"

#define GAME_STATE_SIZE 65536
#define GAME_STATE_FILE_SIZE GAME_STATE_SIZE
#define HANDLE int
#define INVALID_HANDLE_VALUE (-1)
#define INVALID_SET_FILE_POINTER (-1L)
#define GENERIC_READ 1
#define GENERIC_WRITE 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_BEGIN 0
#define MIN(a,b) ((a)<(b)?(a):(b))
#define match_vassert(file,line,condition,text) ((void)0)
#define game_state_get_persistent_storage_path(path) (strcpy(path,"profile/") != NULL)
#define game_state_header_terminate(header,size) ((void)0)
#define sound_idle() ((void)0)
#define error(...) ((void)0)
#define crc_new(sum) (*(sum)=0)
#define crc_checksum_buffer(sum,buffer,size) ((void)0)
#define game_state_image_accept(image,size) (++accepted)
#define recomp_loaded(profile) (resumes += (profile))
#define delete_persistent_storage() (++changes)
#define CloseHandle(file) (--handles)
#define SetFilePointer(file,offset,high,origin) (position=(offset))
#define SetEndOfFile(file) (++changes,length=position,1)
#define WriteFile(file,buffer,count,written,overlap) (++changes,*(written)=(count),1)
#define ReadFile(file,buffer,count,read,overlap) (memset(buffer,0,count),*(read)=(count),!fail_read)

static unsigned long length, high_word, position;
static int changes, handles, accepted, fail_read, resumes;

static HANDLE CreateFileA(const char *path, int access, int share, void *security, int mode, int flags, void *template)
{
	CHECK(!strcmp(path, "profile/savegame.bin"), "wrong save path");
	if (mode != OPEN_EXISTING || access != GENERIC_READ)
		changes++;
	if (mode == OPEN_EXISTING && !length)
		return INVALID_HANDLE_VALUE;
	return ++handles;
}

static unsigned long GetFileSize(HANDLE file, unsigned long *high)
{
	if (high)
		*high = high_word;
	return length;
}

#include "storage.inc"

static void check_read(unsigned long size, unsigned long high, int expected)
{
	unsigned long checksum;
	boolean corrupted;

	length = size;
	high_word = high;
	accepted = resumes = 0;
	CHECK(game_state_read_header_from_persistent_storage(&checksum, &checksum, sizeof(checksum),
		GAME_STATE_SIZE, &corrupted) == expected, "unexpected header result for %lu:%lu", high, size);
	game_state_read_from_persistent_storage(NULL, GAME_STATE_SIZE);
	CHECK(!changes && length == size && !handles, "reading changed a save or left it open");
	CHECK(resumes == expected, "only the accepted image is a resume");
	CHECK(accepted == expected, "unexpected image accepted");
}

int main(void)
{
	static byte image[GAME_STATE_SIZE];
	unsigned long checksum;

	check_read(GAME_STATE_SIZE-1, 0, FALSE);
	check_read(GAME_STATE_SIZE+1, 0, FALSE);
	check_read(GAME_STATE_SIZE, 1, FALSE);
	check_read(0, 0, FALSE);
	check_read(GAME_STATE_SIZE, 0, TRUE);
	fail_read = TRUE;
	check_read(GAME_STATE_SIZE, 0, FALSE);
	length = GAME_STATE_SIZE-1;
	game_state_write_to_persistent_storage(image, &checksum, sizeof(checksum), sizeof(image));
	CHECK(changes && length == GAME_STATE_SIZE && !handles, "save did not replace the old file");
	length = 0;
	game_state_create_persistent_storage("profile/");
	CHECK(length == GAME_STATE_SIZE && !handles, "profile did not create a save");
	return 0;
}
