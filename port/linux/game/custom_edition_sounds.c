/*
CUSTOM_EDITION_SOUNDS.C

The sounds of Halo Custom Edition maps this build would not play
(custom_edition_cache.h).

This build plays Xbox ADPCM only, mono at 22 kHz or stereo at 22 or 44 kHz
(sound_manager.c), and refuses any other sound each time it is played.
Halo PC also has Ogg Vorbis (music, dialogue, the announcer), uncompressed
samples and mono sounds at 44 kHz. When a map is loaded, each such
permutation is decoded here (Ogg Vorbis with port/third_party/stb_vorbis),
brought to the sound's channel count at a rate this build plays, and
encoded again as Xbox ADPCM into one buffer kept for as long as the map is
loaded. The permutation is then an Xbox ADPCM one whose samples lie in a
region of the combined offset space of its own (custom_edition_cache_read
serves it from the buffer), so the sound cache and the mixer see nothing
new.

Xbox ADPCM framing is shared with the mixer in port/linux/src/xbox_adpcm.h.
*/

/* ---------- headers */

#include "cseries.h"
#include "errors.h"
#include "tag_files/tag_groups.h"
#include "sound/sound_definitions.h"
#include "cache_file_formats.h"
#include "custom_edition_cache.h"
#include "map_loading.h"

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_HEADER_ONLY
#include "../../third_party/stb_vorbis/stb_vorbis.c"

#include <stdlib.h>
#include <string.h>

#include "../src/xbox_adpcm.h"

/* ---------- constants */

#define SOUND_COMPRESSION_NONE 0
#define SOUND_COMPRESSION_XBOX_ADPCM 1
#define SOUND_COMPRESSION_OGG_VORBIS 3

/* the decoded buffer grows by this much at a time */
#define DECODED_GROWTH 0x100000

/* an Ogg Vorbis stream is decoded into a buffer that grows by this many
frames; no packet decodes to more than 4096 frames */
#define VORBIS_GROWTH_FRAMES 4096
/* The most frames a permutation has at any stage (decoded, or brought to
the rate this build plays): over six minutes at 44 kHz, and 64 MB of
stereo samples. Every buffer of frames is sized from a count within it
(frames_allocate), so that count * channels * 2 cannot wrap the 32-bit
size_t of this build: a stream that said it was at 1 Hz once made a count
whose bytes wrapped to a few KB, which the resampler then wrote 4 GB into */
#define MAXIMUM_FRAMES 0x1000000L
/* The most bytes a permutation's samples are read in: as many frames as
that, stereo, uncompressed. Any longer decode to more frames than that, so
are not read at all (Xbox ADPCM and Ogg Vorbis are smaller than the
uncompressed samples they hold, and no stream has more than two channels). */
#define MAXIMUM_SAMPLES_BYTES (MAXIMUM_FRAMES * 2 * (long)sizeof(short))
/* the highest rate a stream is taken to be at (its own rate is read from
it, and the resampler scales by it) */
#define MAXIMUM_SAMPLE_RATE 192000

/* ---------- globals */

static struct
{
	byte *decoded;
	unsigned long decoded_bytes;
	unsigned long decoded_capacity;
	/* the most the region of the combined offset space for them holds */
	unsigned long decoded_limit;
} custom_edition_sounds_globals;

/* ---------- private code */

/* Encodes `frame_count` frames of interleaved 16-bit samples as Xbox ADPCM into
`output`, which holds adpcm_encoded_bytes(frame_count, channel_count) bytes.
A last block short of 64 frames is filled with the final sample. */
static unsigned long adpcm_encoded_bytes(
	long frame_count,
	long channel_count)
{
	return (unsigned long)((frame_count + XBOX_ADPCM_BLOCK_SAMPLES - 1) / XBOX_ADPCM_BLOCK_SAMPLES) *
		XBOX_ADPCM_BLOCK_BYTES * channel_count;
}

static void adpcm_encode(
	short const *samples,
	long frame_count,
	long channel_count,
	byte *output)
{
	int step_indices[2] = { 0, 0 };
	long block_count = (frame_count + XBOX_ADPCM_BLOCK_SAMPLES - 1) / XBOX_ADPCM_BLOCK_SAMPLES;
	long block_index;

	for (block_index = 0; block_index < block_count; block_index++)
	{
		long start = block_index * XBOX_ADPCM_BLOCK_SAMPLES;
		unsigned long count = (unsigned long)MIN(frame_count - start, XBOX_ADPCM_BLOCK_SAMPLES);

		/* A single music permutation can span several loading frames. */
		if (!(block_index & 255)) map_loading_pulse();
		xbox_adpcm_encode_block(samples + start * channel_count, count, (unsigned long)channel_count,
			step_indices, output + block_index * XBOX_ADPCM_BLOCK_BYTES * channel_count);
	}
}

/* 16-bit frames: their samples, channel count and rate */
struct frames
{
	short *samples;
	long count;
	long channels;
	long rate;
};

/* (none may have been made: the game's free, debug_free, does not take NULL) */
static void frames_free(
	struct frames *frames)
{
	if (frames->samples)
		free(frames->samples);
	frames->samples = NULL;
}

/* room for `count` frames of `channels` channels, or NULL when there are
none, too many (MAXIMUM_FRAMES), or no memory: the only way a buffer of
frames is made */
static short *frames_allocate(
	long count,
	long channels)
{
	if (count <= 0 || count > MAXIMUM_FRAMES || channels < 1 || channels > 2)
	{
		return NULL;
	}

	return malloc((size_t)count * (size_t)channels * sizeof(short));
}

/* the Ogg Vorbis stream `data`, at its own channel count and rate; FALSE
when it cannot be decoded. It is decoded a packet at a time, so a stream
of more channels than a sound has, or one longer than any sound, is
refused as soon as that shows, before it has used the memory. */
static boolean vorbis_decode(
	byte const *data,
	long data_bytes,
	struct frames *frames)
{
	int error = 0;
	stb_vorbis *vorbis = stb_vorbis_open_memory(data, (int)data_bytes, &error, NULL);
	stb_vorbis_info info;
	long capacity;
	boolean decoded = FALSE;

	if (!vorbis)
	{
		return FALSE;
	}
	info = stb_vorbis_get_info(vorbis);
	frames->count = 0;
	frames->channels = info.channels;
	frames->rate = (long)info.sample_rate;
	capacity = VORBIS_GROWTH_FRAMES;
	frames->samples = NULL;
	if (info.channels >= 1 && info.channels <= 2 && info.sample_rate > 0 && info.sample_rate <= MAXIMUM_SAMPLE_RATE)
	{
		frames->samples = frames_allocate(capacity, info.channels);
	}
	while (frames->samples)
	{
		int count;

		if (frames->count + VORBIS_GROWTH_FRAMES > capacity)
		{
			short *larger;

			/* (the limit is a power of two, so doubling reaches it exactly) */
			if (capacity >= MAXIMUM_FRAMES)
			{
				break;
			}
			larger = realloc(frames->samples, (size_t)capacity * 2 * (size_t)info.channels * sizeof(short));
			if (!larger)
			{
				break;
			}
			frames->samples = larger;
			capacity *= 2;
		}
		map_loading_pulse();
		count = stb_vorbis_get_frame_short_interleaved(vorbis, info.channels,
			frames->samples + frames->count * info.channels,
			(int)((capacity - frames->count) * info.channels));
		if (count == 0)
		{
			decoded = frames->count > 0;
			break;
		}
		frames->count += count;
	}
	stb_vorbis_close(vorbis);
	if (!decoded)
	{
		frames_free(frames);
	}

	return decoded;
}

/* uncompressed samples, 16-bit little-endian as Halo PC's maps keep them
(big-endian as its tag files do: mod_sounds.c) */
static boolean pcm_decode(
	byte const *data,
	long data_bytes,
	long channels,
	long rate,
	boolean big_endian,
	struct frames *frames)
{
	int low = big_endian ? 1 : 0;
	long index;

	frames->count = data_bytes / (2 * channels);
	frames->channels = channels;
	frames->rate = rate;
	frames->samples = frames_allocate(frames->count, channels);
	for (index = 0; frames->samples && index < frames->count * channels; index++)
	{
		frames->samples[index] = (short)(data[2 * index + low] | (data[2 * index + 1 - low] << 8));
	}

	return frames->samples != NULL;
}

/* Xbox ADPCM, as the mixer decodes it (port/linux/src/xbox_adpcm.h) */
static boolean adpcm_decode(
	byte const *data,
	long data_bytes,
	long channels,
	long rate,
	struct frames *frames)
{
	long block_count = data_bytes / (XBOX_ADPCM_BLOCK_BYTES * channels);
	long block_index;

	frames->count = block_count * XBOX_ADPCM_BLOCK_SAMPLES;
	frames->channels = channels;
	frames->rate = rate;
	frames->samples = frames_allocate(frames->count, channels);
	for (block_index = 0; frames->samples && block_index < block_count; block_index++)
	{
		xbox_adpcm_decode_block(data + block_index * XBOX_ADPCM_BLOCK_BYTES * channels, (unsigned long)channels,
			frames->samples + block_index * XBOX_ADPCM_BLOCK_SAMPLES * channels, 0);
	}

	return frames->samples != NULL;
}

/* the samples `data` of `compression` at `channels` and `rate` (an Ogg
Vorbis stream's own); FALSE when they cannot be decoded */
static boolean samples_decode(
	byte const *data,
	long data_bytes,
	short compression,
	boolean big_endian,
	long channels,
	long rate,
	struct frames *frames)
{
	switch (compression)
	{
	case SOUND_COMPRESSION_OGG_VORBIS:
		return vorbis_decode(data, data_bytes, frames);
	case SOUND_COMPRESSION_NONE:
		return pcm_decode(data, data_bytes, channels, rate, big_endian, frames);
	case SOUND_COMPRESSION_XBOX_ADPCM:
		return adpcm_decode(data, data_bytes, channels, rate, frames);
	}

	return FALSE;
}

/* `frames` at `channels` and `rate` (a mono stream fills both channels, a
stereo one is averaged for mono, and another rate is resampled by the
nearest frame); FALSE when it comes to nothing */
static boolean frames_conform(
	struct frames *frames,
	long channels,
	long rate)
{
	double scaled_count = (double)frames->count * rate / frames->rate;
	long count;
	short *samples;
	long frame;

	if (frames->channels == channels && frames->rate == rate)
	{
		return frames->count > 0;
	}
	/* (the count at the new rate, refused before it is a long when it is
	more than any sound has: a stream's own rate can be anything) */
	if (frames->rate <= 0 || !(scaled_count >= 0.0) || scaled_count > (double)MAXIMUM_FRAMES)
	{
		frames_free(frames);
		return FALSE;
	}
	count = (long)scaled_count;
	samples = frames_allocate(count, channels);
	for (frame = 0; samples && frame < count; frame++)
	{
		long source = MIN((long)((double)frame * frames->rate / rate), frames->count - 1);
		short const *in = frames->samples + source * frames->channels;
		short *out = samples + frame * channels;

		if (channels == frames->channels)
			memcpy(out, in, channels * sizeof(*out));
		else if (channels == 2)
			out[0] = out[1] = in[0];
		else
			out[0] = (short)((in[0] + in[1]) / 2);
	}
	frames_free(frames);
	frames->samples = samples;
	frames->count = count;
	frames->channels = channels;
	frames->rate = rate;

	return samples != NULL;
}

/* Room for `bytes` more in the decoded buffer: its offset, or NONE when the
memory or the region for them runs out. */
static long decoded_reserve(
	unsigned long bytes)
{
	unsigned long needed = custom_edition_sounds_globals.decoded_bytes + bytes;

	if (needed < bytes || needed > custom_edition_sounds_globals.decoded_limit)
	{
		return NONE;
	}
	if (needed > custom_edition_sounds_globals.decoded_capacity)
	{
		unsigned long capacity = (needed + DECODED_GROWTH - 1) / DECODED_GROWTH * DECODED_GROWTH;
		byte *grown = realloc(custom_edition_sounds_globals.decoded, capacity);

		if (!grown)
		{
			return NONE;
		}
		custom_edition_sounds_globals.decoded = grown;
		custom_edition_sounds_globals.decoded_capacity = capacity;
	}

	return (long)custom_edition_sounds_globals.decoded_bytes;
}

/* the format this build plays a sound in (sound_manager.c): Xbox ADPCM,
mono at 22 kHz or stereo at 22 or 44 kHz */
static long playable_rate(
	struct sound_definition const *sound)
{
	return sound->encoding == 0 ? 22050 : (sound->sample_rate == 0 ? 22050 : 44100);
}

/* whether a permutation of `sound` must be made playable here: Ogg Vorbis
and uncompressed ones, and mono ones at 44 kHz */
static boolean permutation_needs_conversion(
	struct sound_definition const *sound,
	struct sound_permutation const *permutation)
{
	return permutation->compression == SOUND_COMPRESSION_OGG_VORBIS ||
		permutation->compression == SOUND_COMPRESSION_NONE ||
		(sound->encoding == 0 && sound->sample_rate != 0);
}

/* Makes the permutation `permutation` of `sound` an Xbox ADPCM one in the
format this build plays it, whose samples are in the decoded buffer; FALSE
when it cannot be. */
static boolean permutation_convert(
	struct sound_definition const *sound,
	struct sound_permutation *permutation,
	long decoded_offset)
{
	long channels = sound->encoding == 0 ? 1 : 2;
	long rate = sound->sample_rate == 0 ? 22050 : 44100;
	struct frames frames = { 0 };
	boolean decoded = FALSE;
	unsigned long encoded_bytes;
	byte *data;
	long offset = NONE;

	/* (the loader checked the samples lie in the file; none at all is no sound) */
	if (permutation->samples.size <= 0 || permutation->samples.size > MAXIMUM_SAMPLES_BYTES ||
		!(data = malloc(permutation->samples.size)))
	{
		return FALSE;
	}
	custom_edition_cache_read(NONE, permutation->samples.file_offset, permutation->samples.size, data);
	decoded = samples_decode(data, permutation->samples.size, permutation->compression, FALSE,
		channels, rate, &frames);
	free(data);

	if (decoded && frames_conform(&frames, channels, playable_rate(sound)))
	{
		encoded_bytes = adpcm_encoded_bytes(frames.count, channels);
		offset = decoded_reserve(encoded_bytes);
		if (offset != NONE)
		{
			adpcm_encode(frames.samples, frames.count, channels, custom_edition_sounds_globals.decoded + offset);
			custom_edition_sounds_globals.decoded_bytes += encoded_bytes;
			permutation->compression = SOUND_COMPRESSION_XBOX_ADPCM;
			permutation->samples.file_offset = decoded_offset + offset;
			permutation->samples.size = (long)encoded_bytes;
			permutation->sample_buffer_size = 0;
		}
	}
	frames_free(&frames);

	return offset != NONE;
}

/* ---------- public code */

boolean custom_edition_sounds_decode(
	byte *tag_cache,
	unsigned long loaded_bytes,
	long tag_count,
	long decoded_offset,
	unsigned long decoded_limit,
	void (*progress)(long done, long total))
{
	struct sound_definition *sound;
	int32_t tag_index = NONE;
	long converted_count = 0;
	long failed_count = 0;

	custom_edition_sounds_globals.decoded_limit = decoded_limit;
	while ((sound = custom_edition_cache_tag_next(tag_cache, loaded_bytes, SOUND_DEFINITION_TAG, sizeof(*sound), &tag_index)) != NULL)
	{
		boolean converted = TRUE;
		boolean any = FALSE;
		boolean rate_known;
		long range_index;

		/* (the tag validator also recognises byte-swapped enum values,
		but the decoder needs the rate before validation) */
		if (sound->sample_rate == 0x0100)
			sound->sample_rate = 1;
		rate_known = sound->sample_rate == 0 || sound->sample_rate == 1;
		for (range_index = 0; range_index < sound->pitch_ranges.count; range_index++)
		{
			struct sound_pitch_range *range = custom_edition_cache_block_element(
				tag_cache, loaded_bytes, &sound->pitch_ranges, range_index, sizeof(*range));
			long permutation_index;

			if (!range)
			{
				error(_error_silent, "custom edition: sound tag %ld, pitch range %ld is outside the tags",
					(long)tag_index, range_index);
				return FALSE;
			}
			for (permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
			{
				struct sound_permutation *permutation = custom_edition_cache_block_element(
					tag_cache, loaded_bytes, &range->permutations, permutation_index, sizeof(*permutation));

				if (!permutation)
				{
					error(_error_silent, "custom edition: sound tag %ld, pitch range %ld permutation %ld is outside the tags",
						(long)tag_index, range_index, permutation_index);
					return FALSE;
				}
				/* (Vorbis carries its own rate. Treating NONE as 44 kHz
				for raw samples can halve their duration.) */
				if (!rate_known)
				{
					if (!permutation->samples.size)
						continue;
					if (permutation->compression != SOUND_COMPRESSION_OGG_VORBIS)
					{
						error(_error_silent, "custom edition: sound '%s' (tag %ld), pitch range %ld permutation %ld"
							" has %ld sample bytes with invalid sample rate %d",
							custom_edition_cache_tag_name(tag_cache, loaded_bytes, tag_index), (long)tag_index,
							range_index, permutation_index, permutation->samples.size, sound->sample_rate);
						converted = FALSE;
						break;
					}
				}
				if (!permutation_needs_conversion(sound, permutation))
				{
					continue;
				}
				any = TRUE;
				if (permutation_convert(sound, permutation, decoded_offset))
				{
					converted_count++;
				}
				else
				{
					converted = FALSE;
					break;
				}
			}
			if (!converted)
				break;
		}
		/* (playable_rate for a converted stream, 22 kHz for an empty sound) */
		if (!rate_known)
			sound->sample_rate = converted && any && sound->encoding == 1 ? 1 : 0;
		if (any || sound->compression != SOUND_COMPRESSION_XBOX_ADPCM)
		{
			sound->compression = SOUND_COMPRESSION_XBOX_ADPCM;
			if (sound->encoding == 0)
				sound->sample_rate = 0;
		}
		if (!converted)
		{
			/* with no pitch ranges the game neither plays nor loads the sound */
			error(_error_silent, "custom edition: cannot convert the sound '%s'; it will not play",
				custom_edition_cache_tag_name(tag_cache, loaded_bytes, tag_index));
			sound->pitch_ranges.count = 0;
			failed_count++;
		}
		if (progress && tag_count > 0)
			progress(tag_index + 1, tag_count);
	}
	if (converted_count || failed_count)
	{
		error(_error_silent, "custom edition: %ld sound permutations converted to %lu bytes of Xbox ADPCM%s",
			converted_count, custom_edition_sounds_globals.decoded_bytes,
			failed_count ? " (some sounds could not be converted)" : "");
	}

	return TRUE;
}

byte *custom_edition_sounds_encode(
	byte const *data,
	long data_bytes,
	short compression,
	boolean big_endian,
	long channels,
	long rate,
	long encoded_rate,
	unsigned long *encoded_bytes)
{
	struct frames frames = { 0 };
	byte *encoded = NULL;

	if (data_bytes > 0 && channels >= 1 && channels <= 2 &&
		samples_decode(data, data_bytes, compression, big_endian, channels, rate, &frames) &&
		frames_conform(&frames, channels, encoded_rate))
	{
		*encoded_bytes = adpcm_encoded_bytes(frames.count, channels);
		encoded = malloc(*encoded_bytes);
		if (encoded)
		{
			adpcm_encode(frames.samples, frames.count, channels, encoded);
		}
	}
	frames_free(&frames);

	return encoded;
}

unsigned long custom_edition_sounds_decoded_bytes(
	void)
{
	return custom_edition_sounds_globals.decoded_bytes;
}

boolean custom_edition_sounds_read(
	long offset,
	long size,
	void *buffer)
{
	if (offset < 0 || size < 0 ||
		(unsigned long)offset + (unsigned long)size > custom_edition_sounds_globals.decoded_bytes)
	{
		return FALSE;
	}
	memcpy(buffer, custom_edition_sounds_globals.decoded + offset, size);

	return TRUE;
}

void custom_edition_sounds_dispose(
	void)
{
	/* (none, when no sound needed decoding: debug_free does not take NULL) */
	if (custom_edition_sounds_globals.decoded)
		free(custom_edition_sounds_globals.decoded);
	memset(&custom_edition_sounds_globals, 0, sizeof(custom_edition_sounds_globals));

	return;
}
