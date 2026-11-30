/*
XBOX_ADPCM.H

Xbox IMA ADPCM codec shared by the mixer (dsound_sdl.c) and the Custom Edition
and MCC sound converters (custom_edition_sounds.c, mcc_audio.c).

Each block holds 64 samples per channel in 36 * channels bytes:
  - a 4-byte header per channel: 16-bit little-endian initial sample, step index
    (0..88), and a 0 reserved byte;
  - 8 interleaved 4-byte groups per channel (8 nibbles each, low nibble first):
    nibbles 0..62 code samples 1..63 relative to the header's sample 0, and
    nibble 63 is 0 padding.
*/

#ifndef XBOX_ADPCM_H
#define XBOX_ADPCM_H

#define XBOX_ADPCM_BLOCK_BYTES 36
#define XBOX_ADPCM_BLOCK_SAMPLES 64
#define XBOX_ADPCM_STEP_INDEX_MAXIMUM 88

static const int xbox_adpcm_index_table[16] =
{
	-1, -1, -1, -1, 2, 4, 6, 8,
	-1, -1, -1, -1, 2, 4, 6, 8,
};

static const int xbox_adpcm_step_table[XBOX_ADPCM_STEP_INDEX_MAXIMUM + 1] =
{
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
	50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
	253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
	1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
	3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
	11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
	32767,
};

static inline int xbox_adpcm_expand(int nibble, int *predictor, int *index)
{
	int step = xbox_adpcm_step_table[*index];
	int difference = step >> 3;

	if (nibble & 1) difference += step >> 2;
	if (nibble & 2) difference += step >> 1;
	if (nibble & 4) difference += step;
	if (nibble & 8) difference = -difference;
	*predictor += difference;
	if (*predictor > 32767) *predictor = 32767;
	if (*predictor < -32768) *predictor = -32768;
	*index += xbox_adpcm_index_table[nibble & 15];
	if (*index < 0) *index = 0;
	if (*index > 88) *index = 88;
	return *predictor;
}

static inline unsigned char xbox_adpcm_quantize(int sample, int *predictor, int *index)
{
	int step = xbox_adpcm_step_table[*index];
	int difference = sample - *predictor;
	int nibble = 0;

	if (difference < 0)
	{
		nibble = 8;
		difference = -difference;
	}
	if (difference >= step)
	{
		nibble |= 4;
		difference -= step;
	}
	if (difference >= (step >> 1))
	{
		nibble |= 2;
		difference -= step >> 1;
	}
	if (difference >= (step >> 2))
		nibble |= 1;
	xbox_adpcm_expand(nibble, predictor, index);
	return (unsigned char)nibble;
}

/* decodes one Xbox ADPCM block (36 * channels bytes) into 64 interleaved
frames; when strict_header is nonzero, rejects step indices > 88 or nonzero
reserved header bytes and returns 0 */
static inline int xbox_adpcm_decode_block(const unsigned char *data, unsigned long channels,
	short *output, int strict_header)
{
	unsigned long channel;

	for (channel = 0; channel < channels; channel++)
	{
		const unsigned char *header = data + channel * 4;
		int predictor = (short)(header[0] | (header[1] << 8));
		int index = header[2];
		unsigned long group, byte_index;

		if (strict_header && (index > XBOX_ADPCM_STEP_INDEX_MAXIMUM || header[3] != 0))
			return 0;
		if (index > XBOX_ADPCM_STEP_INDEX_MAXIMUM)
			index = XBOX_ADPCM_STEP_INDEX_MAXIMUM;
		output[channel] = (short)predictor;
		for (group = 0; group < 8; group++)
		{
			const unsigned char *nibbles = data + 4 * channels + (group * channels + channel) * 4;

			for (byte_index = 0; byte_index < 4; byte_index++)
			{
				/* (nibble n codes sample n + 1; nibble 63 is 0 padding) */
				unsigned long sample = group * 8 + byte_index * 2 + 1;

				output[sample * channels + channel] = (short)xbox_adpcm_expand(nibbles[byte_index] & 0xf, &predictor, &index);
				if (sample + 1 < XBOX_ADPCM_BLOCK_SAMPLES)
					output[(sample + 1) * channels + channel] = (short)xbox_adpcm_expand(nibbles[byte_index] >> 4, &predictor, &index);
			}
		}
	}
	return 1;
}

/* encodes one block of `sample_count` (1..64) interleaved 16-bit frames into
one Xbox ADPCM block (36 * channels bytes), repeating the final frame when
sample_count < 64 and carrying each channel's step index across blocks */
static inline void xbox_adpcm_encode_block(const short *samples, unsigned long sample_count,
	unsigned long channels, int *step_indices, unsigned char *block)
{
	unsigned long channel;

	if (!sample_count)
		return;
	for (channel = 0; channel < channels; channel++)
	{
		unsigned char *header = block + channel * 4;
		int predictor = samples[channel];
		int index = step_indices[channel];
		unsigned long group, byte_index;

		if (index < 0)
			index = 0;
		else if (index > XBOX_ADPCM_STEP_INDEX_MAXIMUM)
			index = XBOX_ADPCM_STEP_INDEX_MAXIMUM;
		header[0] = (unsigned char)((unsigned int)predictor & 0xff);
		header[1] = (unsigned char)(((unsigned int)predictor >> 8) & 0xff);
		header[2] = (unsigned char)index;
		header[3] = 0;
		for (group = 0; group < 8; group++)
		{
			unsigned char *nibbles = block + 4 * channels + (group * channels + channel) * 4;

			for (byte_index = 0; byte_index < 4; byte_index++)
			{
				unsigned long sample = group * 8 + byte_index * 2 + 1;
				unsigned long first = sample < sample_count ? sample : sample_count - 1;
				unsigned char low = xbox_adpcm_quantize(samples[first * channels + channel], &predictor, &index);
				unsigned char high = 0;

				if (sample + 1 < XBOX_ADPCM_BLOCK_SAMPLES)
				{
					unsigned long second = sample + 1 < sample_count ? sample + 1 : sample_count - 1;
					high = xbox_adpcm_quantize(samples[second * channels + channel], &predictor, &index);
				}
				nibbles[byte_index] = (unsigned char)(low | (high << 4));
			}
		}
		step_indices[channel] = index;
	}
}

#endif
