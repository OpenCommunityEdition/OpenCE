/* Compile the shader combinations used when moving between a CE map and
 * the menus. This test needs a Metal device but no game files. */
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "xgpu_shader_standalone.h"
#include <assert.h>

static void check(id<MTLDevice> device, unsigned sampler, unsigned order)
{
    struct nv2a_pixel_shader_key key = {0};
    key.texture_modes = 0x42; /* PROJECT3D for stages 0 and 1 */
    key.sampler_type[0] = _xgpu_sampler_2d;
    key.sampler_type[1] = sampler;
    key.channel_order[0] = order;
    key.combiner_state[D3DRS_PSCOMBINERCOUNT] = 0x104;
    char *source = nv2a_pixel_shader_to_msl(&key);
    if (sampler == _xgpu_sampler_cube) {
        assert(!source);
        return;
    }
    assert(source && strstr(source, "texture2d<float> tex0"));
    assert(strstr(source, sampler == _xgpu_sampler_2d ? "texture2d<float> tex1" : "texture3d<float> tex1"));
    if (order) assert(strstr(source, order == 1 ? "t0.bgar" : "t0.aaar"));
    NSError *error = nil;
    id<MTLLibrary> library = [device newLibraryWithSource:[NSString stringWithUTF8String:source]
                                                 options:nil error:&error];
    if (!library) NSLog(@"%@", error);
    assert(library);
    free(source);
}

int main(void)
{
    @autoreleasepool {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        assert(device);
        check(device, _xgpu_sampler_2d, 0);
        check(device, _xgpu_sampler_2d, 1);
        check(device, _xgpu_sampler_2d, 2);
        check(device, _xgpu_sampler_3d, 0);
        check(device, _xgpu_sampler_cube, 0);
        puts("Projected Metal texture tests passed");
    }
    return 0;
}
