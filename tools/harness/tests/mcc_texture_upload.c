/* Check the desktop MCC uploader's storage, byte order and error handling
against both levels of an immutable, non-square model texture. */
#include "harness.h"
typedef unsigned long DWORD, D3DCOLOR;
typedef unsigned int GLuint, GLenum;
typedef int BOOL, GLsizei, GLint;
#include "structures.inc"

enum { GL_NO_ERROR, GL_TEXTURE_2D, GL_TEXTURE_CUBE_MAP, GL_TEXTURE_CUBE_MAP_POSITIVE_X, GL_TEXTURE_3D,
 GL_MAX_TEXTURE_SIZE, GL_MAX_CUBE_MAP_TEXTURE_SIZE, GL_MAX_3D_TEXTURE_SIZE, GL_RED, GL_GREEN, GL_BLUE,
 GL_ALPHA, GL_TEXTURE_SWIZZLE_R, GL_TEXTURE_SWIZZLE_G, GL_TEXTURE_SWIZZLE_B, GL_TEXTURE_SWIZZLE_A,
 GL_TEXTURE_BASE_LEVEL, GL_TEXTURE_MAX_LEVEL, GL_UNPACK_ALIGNMENT, GL_RGBA8, GL_RGBA, GL_BGRA, GL_UNSIGNED_BYTE,
 D3DTEXTURE_CUBEFACE_ALIGNMENT=128 };
static int allocated, uploaded, error, channels[4];
static unsigned char pixels[]={1,2,3,128, 4,5,6,255, 7,8,9,127};
static void glTexParameteri(GLenum target, GLenum key, GLint value)
{
 if (key>=GL_TEXTURE_SWIZZLE_R && key<=GL_TEXTURE_SWIZZLE_A) channels[key-GL_TEXTURE_SWIZZLE_R]=value;
}
static void glTexStorage2D(GLenum target, int levels, GLenum format, int w, int h)
{
 CHECK(target==GL_TEXTURE_2D && levels==2 && format==GL_RGBA8 && w==2 && h==1 && !allocated,
       "allocate the exact mip chain once");
 allocated++;
}
static void glTexSubImage2D(GLenum target, int level, int x, int y, int w, int h,
 GLenum format, GLenum type, void const *data)
{
 CHECK(allocated && level==uploaded && target==GL_TEXTURE_2D && !x && !y && w==2-level && h==1,
       "full level upload");
 CHECK(format==GL_RGBA && type==GL_UNSIGNED_BYTE && !memcmp(data,pixels+level*8,w*4),
       "preserve authored bytes at each mip level");
 uploaded++;
}
static GLenum glGetError(void) { return uploaded ? error : GL_NO_ERROR; }
#define glGetIntegerv(name,value) (*(value)=4096)
#define glBindTexture(...) ((void)0)
#define glPixelStorei(...) ((void)0)
#define glCompressedTexImage3D(...) ((void)0)
#define glCompressedTexImage2D(...) ((void)0)
#define glTexImage3D(...) ((void)0)
#define glTexImage2D(...) ((void)0)
#define platform_log(...) ((void)0)
#define xgpu_gl_state_invalidate() ((void)0)
#define modern_shadows_enabled() TRUE
#define texture_dump(...) ((void)0)
#include "under_test.inc"

int main(void)
{
 struct xgpu_texture_description d={0};
 unsigned long *first, *temporary=NULL;
 d.format=6;
 d.width=d.levels=2;
 d.height=d.depth=1;
 CHECK(!xgpu_mcc_texture_upload(1,GL_TEXTURE_2D,&d,pixels,11,NULL) && !allocated,"reject a short mip chain");
 CHECK(xgpu_mcc_texture_upload(1,GL_TEXTURE_2D,&d,pixels,12,NULL) && uploaded==2 && d.base_opaque,
       "upload all levels and classify only the base alpha");
 CHECK(channels[0]==GL_BLUE && channels[1]==GL_GREEN && channels[2]==GL_RED && channels[3]==GL_ALPHA,
       "samplers see the original red, green, blue and alpha");
 first=mcc_decode_buffer;
 CHECK(first && mcc_decode_capacity==2 && mcc_decode_pixels(1,&temporary)==first && !temporary,
       "a smaller level reuses the frame's decode buffer");
 CHECK(mcc_decode_pixels(8,&temporary) && mcc_decode_capacity==8 && !temporary,"grow for the next texture");
 allocated=uploaded=0;
 error=1;
 CHECK(!xgpu_mcc_texture_upload(2,GL_TEXTURE_2D,&d,pixels,12,NULL) && !d.base_opaque,
       "failed uploads publish no opaque classification");
 CHECK(!mcc_decode_buffer && !mcc_decode_capacity,"discard the frame's decode buffer on failure");
 CHECK(mcc_decode_pixels(2048UL*2048+1,&temporary) && temporary && !mcc_decode_buffer,
       "larger images have single-use storage");
 free(temporary);
 return 0;
}
