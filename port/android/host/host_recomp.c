/*
HOST_RECOMP.C

A second Play can reach the running game. Only the game's thread touches
the socket or its queue. The activity leaves the new launch here.
*/

#include <jni.h>
#include <pthread.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static char pending[256];
static int changed;

JNIEXPORT void JNICALL Java_com_halo_decomp_HaloActivity_setRecompSession(
	JNIEnv *env, jclass activity, jstring session)
{
	const char *text = session ? (*env)->GetStringUTFChars(env, session, NULL) : NULL;

	pthread_mutex_lock(&lock);
	memset(pending, 0, sizeof(pending));
	if (text && strlen(text) < sizeof(pending))
		strcpy(pending, text);
	changed = 1;
	pthread_mutex_unlock(&lock);
	if (text)
		(*env)->ReleaseStringUTFChars(env, session, text);
}

int host_recomp_session(char *name, int size)
{
	int result;

	pthread_mutex_lock(&lock);
	result = changed;
	if (changed)
	{
		if ((int)strlen(pending) < size)
			strcpy(name, pending);
		else
			name[0] = 0;
		memset(pending, 0, sizeof(pending));
		changed = 0;
	}
	pthread_mutex_unlock(&lock);
	return result;
}
