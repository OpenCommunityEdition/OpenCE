#include "harness.h"

typedef int BOOL;
#include "under_test.inc"

int main(void)
{
	unsigned long pixels[] = {0xff000000, 0xfeffffff, 0x80000000, 0xe5000000, 0x7fffffff};
	unsigned char blocks[32] = {0};

	CHECK(base_level_opaque(_texel_a8r8g8b8, NULL, pixels, 2, 2), "all texels pass the caster threshold");
	CHECK(!base_level_opaque(_texel_a8r8g8b8, NULL, pixels, 5, 1), "the last partial group affects opacity");
	pixels[3] = 0x7fffffff;
	CHECK(!base_level_opaque(_texel_a8r8g8b8, NULL, pixels, 2, 2), "one texel at the threshold needs sampling");
	CHECK(!base_level_opaque(_texel_a8r8g8b8, NULL, pixels, 0, 0), "no evidence for an empty image");

	blocks[7] = 0xc0;
	CHECK(!base_level_opaque(_texel_dxt1, blocks, NULL, 4, 4), "DXT1 transparent selector");
	blocks[0] = 1;
	CHECK(base_level_opaque(_texel_dxt1, blocks, NULL, 4, 4), "DXT1 four-colour mode");
	memset(blocks, 0x88, sizeof(blocks));
	CHECK(base_level_opaque(_texel_dxt3, blocks, NULL, 5, 4), "both DXT3 nibbles pass");
	blocks[23] = 0x78;
	CHECK(!base_level_opaque(_texel_dxt3, blocks, NULL, 5, 4), "high nibble in the last block fails");
	blocks[23] = 0x87;
	CHECK(!base_level_opaque(_texel_dxt3, blocks, NULL, 5, 4), "low nibble fails");

	memset(blocks, 0xff, sizeof(blocks));
	blocks[0] = 254;
	blocks[1] = 128;
	CHECK(base_level_opaque(_texel_dxt5, blocks, NULL, 4, 4), "eight-alpha interpolants pass");
	blocks[0] = 128;
	CHECK(base_level_opaque(_texel_dxt5, blocks, NULL, 4, 4), "six-alpha selector seven is white");
	blocks[7] = 0xdf;
	CHECK(!base_level_opaque(_texel_dxt5, blocks, NULL, 4, 4), "six-alpha selector six is transparent");
	blocks[0] = 127;
	blocks[7] = 0xff;
	blocks[2] = 0;
	CHECK(!base_level_opaque(_texel_dxt5, blocks, NULL, 4, 4), "a selected low endpoint fails");
	return 0;
}
