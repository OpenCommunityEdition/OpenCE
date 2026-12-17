/* Environmental object shadows. Included beside the immutable Modern mesh
   cache so conversion/poses/materials have one owner. One 2D map is reused
   sequentially; no local-light cube or selection slot is borrowed. */
struct environment_receiver_uniforms
{
    GLint frame, camera, projection, radius, reversed_depth, viewport, soft, color;
    GLint reach_min, reach_max;
    GLint sun_multisampled, sun_untinted_strength;
    GLint clip_offset, sun_frame, sun_color_radius, sun_soft, sun_detail, sun_region, sun_eye, sun_close, sun_contact;
};

static struct
{
    GLuint depth, depth_fbo, scene_depth, scene_fbo, caster, receiver;
    GLuint sample_depth, sample_stencil, sample_fbo, resolve_program;
    int sample_count, resolve_unavailable, offsets_samples, scene_fbo_complete;
    GLint resolve_clear_depth;
    int size, scene_size[2], copied, count, failed_size, soft, marking;
    GLenum scene_format;
    GLint caster_frame, caster_radius, caster_alpha_map, caster_bones, caster_uv, caster_alpha;
    GLuint opaque_caster;
    GLint opaque_frame, opaque_radius, opaque_bones;
    int order[SUN_DRAWS];
    struct environment_receiver_uniforms uniforms;
    GLuint destination, verified_copy_source, checked_handoff_target;
    int viewport[4], multisampled_depth;
    float frame[16], radius, pixel_center[2];
} environment;
static struct
{
    GLuint depth[2], framebuffer[2];
    int size, enabled, valid, count, soft, unavailable;
    float frames[32], radius;
} environment_model;

/* Both receiver passes sample the same BSP and posed geometry. Keep these
   maps alive across model draws that reuse the environmental scratch depth. */
static struct
{
    GLuint static_depth, object_depth, object_fbo, receiver, static_caster, checked_receiver_target;
    const unsigned char *surface_sky[SHADOW_DRAWS];
    unsigned char surface_tiles[SHADOW_DRAWS];
    int opaque_count;
    struct environment_receiver_uniforms uniforms;
    GLuint far_bsp, far_objects, far_fbo;
    int far_available, drawing_far;
    float far_frame[16];
    float tint[3], untinted_strength;
    int ready, model, soft, receiver_filter, partial;
    int writing, sky;
    unsigned int valid_pose_tiles, retained_tiles;
    int size, valid, projecting, object_checked, object_maps_clear;
    float frame[16], radius;
    float detail_frame[16], detail_radius, detail[4], region[16], eye[4];
    float close_frame[16], close_radius, close[4];
    float contact_frame[16], contact_radius, contact[4];
    int contact_side, contact_drawn;
    int atlas_tiles, detail_scale, drawing_detail, detail_drawn, static_detail, detail_covers_near;
    long requested_detail_range;
} sun;

enum { FIXTURE_LIMIT = 2, FLASH_SLOT = 2, SPOT_SOURCES = 3, SPOT_LAYERS = 5 };
static struct
{
    GLuint depth, fbo, receiver;
    int size, layers, layer, rendering, spot_partial, valid_static, checked_layers, mask, soft;
    float crops[FIXTURE_LIMIT][4], origins[SPOT_SOURCES][4], frames[SPOT_SOURCES][16], colors[SPOT_SOURCES][4], static_frames[FIXTURE_LIMIT][16];
    float camera[16], projection[16];
} spots;
static unsigned long long spot_window;

static GLuint environment_program(const char *vertex, const char *fragment)
{
    GLuint vs = xgpu_compile_shader(GL_VERTEX_SHADER, vertex, "environment shadow");
    GLuint fs = xgpu_compile_shader(GL_FRAGMENT_SHADER, fragment, "environment shadow");
    GLuint result = vs && fs ? xgpu_link_program(vs, fs, "environment shadow") : 0;
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return result;
}

void modern_environment_receivers(int enabled) { environment.marking = enabled; }
int modern_environment_marking(void) { return environment.marking; }

void modern_environment_window(void)
{
    sun.ready = sun.model = 0;
    spots.mask = 0;
    spot_window++;
    environment.marking = environment.copied = environment.count = 0;
    environment_model.enabled = environment_model.valid = environment_model.count = 0;
}

static void sun_release_far(void)
{
    if (sun.far_fbo) glDeleteFramebuffers(1,&sun.far_fbo);
    if (sun.far_bsp) glDeleteTextures(1,&sun.far_bsp);
    if (sun.far_objects) glDeleteTextures(1,&sun.far_objects);
    sun.far_fbo = sun.far_bsp = sun.far_objects = 0;
    sun.valid_pose_tiles = 0;
    sun.far_available = 0;
    sun.valid &= ~SUN_TILE_FAR;
}

void modern_environment_dispose(void)
{
    if (spots.depth) glDeleteTextures(1, &spots.depth);
    if (spots.fbo) glDeleteFramebuffers(1, &spots.fbo);
    if (spots.receiver) glDeleteProgram(spots.receiver);
    memset(&spots, 0, sizeof(spots));
    sun_release_far();
    if (sun.object_fbo) glDeleteFramebuffers(1,&sun.object_fbo);
    if (sun.object_depth) glDeleteTextures(1,&sun.object_depth);
    if (sun.static_depth) glDeleteTextures(1, &sun.static_depth);
    if (sun.receiver) glDeleteProgram(sun.receiver);
    if (sun.static_caster) glDeleteProgram(sun.static_caster);
    memset(&sun, 0, sizeof(sun));
    if (environment_model.framebuffer[0] || environment_model.framebuffer[1])
        glDeleteFramebuffers(2, environment_model.framebuffer);
    if (environment_drawing)
    {
        drawing = environment_drawing = 0;
        draw_count = 0;
        xgpu_gl_end_external_pass();
    }
    if (environment_model.depth[0] || environment_model.depth[1])
        glDeleteTextures(2, environment_model.depth);
    memset(&environment_model, 0, sizeof(environment_model));
    if (environment.depth_fbo) glDeleteFramebuffers(1, &environment.depth_fbo);
    if (environment.depth) glDeleteTextures(1, &environment.depth);
    if (environment.scene_depth) glDeleteTextures(1, &environment.scene_depth);
    if (environment.scene_fbo) glDeleteFramebuffers(1, &environment.scene_fbo);
    if (environment.sample_depth) glDeleteTextures(1,&environment.sample_depth);
    if (environment.sample_stencil) glDeleteTextures(1,&environment.sample_stencil);
    if (environment.sample_fbo) glDeleteFramebuffers(1,&environment.sample_fbo);
    if (environment.resolve_program) glDeleteProgram(environment.resolve_program);
    if (environment.caster) glDeleteProgram(environment.caster);
    if (environment.opaque_caster) glDeleteProgram(environment.opaque_caster);
    if (environment.receiver) glDeleteProgram(environment.receiver);
    memset(&environment, 0, sizeof(environment));
    environment_drawing = 0;
}

/* Validate the replacement attachment before releasing the usable texture. */
static int environment_resize_texture(GLuint *current, GLuint *target, int width, int height, int static_visibility)
{
    GLuint next = 0;
    GLenum attachment = static_visibility ? GL_COLOR_ATTACHMENT0 : GL_DEPTH_ATTACHMENT;
    GLenum output = static_visibility ? GL_COLOR_ATTACHMENT0 : GL_NONE;
    glGenTextures(1, &next);
    glActiveTexture(static_visibility ? GL_TEXTURE9 : GL_TEXTURE8);
    glBindTexture(GL_TEXTURE_2D, next);
    glTexImage2D(GL_TEXTURE_2D, 0, static_visibility ? GL_R32F : GL_DEPTH_COMPONENT32F,
        width, height, 0, static_visibility ? GL_RED : GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (!*target) glGenFramebuffers(1,target);
    glBindFramebuffer(GL_FRAMEBUFFER,*target);
    glReadBuffer(GL_NONE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, next, 0);
    glDrawBuffers(1, &output);
    int complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    int error = glGetError() != GL_NO_ERROR;
    if (static_visibility || !complete || error)
    {
        glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, static_visibility ? 0 : *current, 0);
        output = GL_NONE;
        glDrawBuffers(1, &output);
    }
    if (!complete || error)
    {
        glDeleteTextures(1, &next);
        return 0;
    }
    if (*current) glDeleteTextures(1, current);
    *current = next;
    if (current == &sun.object_depth || current == &sun.far_objects)
        sun.valid_pose_tiles = sun.object_maps_clear = 0;
    return 1;
}

#include "modern_sun_shader.inl"

/* Uniform locations belong to the linked program. Set constant samplers and
   the fixed unit-tile bounds once for its lifetime. */
static void environment_receiver_locations(GLuint program, struct environment_receiver_uniforms *u, int sunlight)
{
    glUseProgram(program);
    u->frame = glGetUniformLocation(program, "frame");
    u->camera = glGetUniformLocation(program, "camera");
    u->projection = glGetUniformLocation(program, "projection");
    u->radius = glGetUniformLocation(program, "radius");
    u->reversed_depth = glGetUniformLocation(program, "reversed_depth");
    u->viewport = glGetUniformLocation(program, "viewport");
    glUniform1i(glGetUniformLocation(program, "scene_depth"), 10);
    u->sun_region = glGetUniformLocation(program,"sun_region[0]");
    u->sun_eye = glGetUniformLocation(program, "sun_eye");
    if (sunlight)
    {
        glUniform1i(glGetUniformLocation(program, "sun_objects"), 8);
        glUniform1i(glGetUniformLocation(program, "sun_bsp"), 9);
        glUniform1i(glGetUniformLocation(program,"sun_far_bsp"),4);
        glUniform1i(glGetUniformLocation(program,"sun_far_objects"),5);
        u->reach_min = glGetUniformLocation(program,"reach_min");
        u->reach_max = glGetUniformLocation(program,"reach_max");
        u->clip_offset = glGetUniformLocation(program, "clip_offset");
        u->sun_frame = glGetUniformLocation(program, "sun_frame");
        u->sun_color_radius = glGetUniformLocation(program, "sun_color_radius");
        u->sun_untinted_strength = glGetUniformLocation(program, "sun_untinted_strength");
        u->sun_soft = glGetUniformLocation(program, "sun_soft");
        u->sun_multisampled = glGetUniformLocation(program, "sun_multisampled");
        u->sun_contact = glGetUniformLocation(program,"sun_contact");
        u->sun_close = glGetUniformLocation(program,"sun_close");
        u->sun_detail = glGetUniformLocation(program, "sun_detail");
    }
    else
    {
        glUniform1i(glGetUniformLocation(program, "shadow_depth"), 8);
        u->soft = glGetUniformLocation(program, "soft");
        u->color = glGetUniformLocation(program, "color");
    }
}

/* The scene depth includes models drawn in front of the BSP. At a silhouette,
   the other lane of a screen derivative can belong to the foreground model.
   Depth is affine across a projected triangle. Use the neighbour closest in
   depth on each axis. At a one-pixel opening both can be foreground,
   so also check the parallel edge in the adjacent row or column. */
static const char scene_receiver[] =
    "#define SCENE_RECEIVER\n"
    "vec3 scene_position(sampler2D scene, float d, mat4 camera, mat4 projection, vec4 viewport, int reversed, out vec3 normal){\n"
    "    ivec2 p=ivec2(gl_FragCoord.xy), last=textureSize(scene,0)-1;\n"
    "    vec2 back=d-vec2(texelFetch(scene,max(p-ivec2(1,0),ivec2(0)),0).r,\n"
    "                     texelFetch(scene,max(p-ivec2(0,1),ivec2(0)),0).r);\n"
    "    vec2 ahead=vec2(texelFetch(scene,min(p+ivec2(1,0),last),0).r,\n"
    "                    texelFetch(scene,min(p+ivec2(0,1),last),0).r)-d;\n"
    "    bvec2 use_back=lessThan(abs(back),abs(ahead)); vec2 slope=mix(ahead,back,use_back);\n"
    "    if(any(lessThan(back*ahead,vec2(0)))){\n"
    "        ivec2 step_xy=ivec2(use_back.x?-1:1,use_back.y?-1:1);\n"
    "        float corner=texelFetch(scene,clamp(p+step_xy,ivec2(0),last),0).r;\n"
    "        vec2 other=(corner-d-slope.yx*vec2(step_xy.yx))*vec2(step_xy);\n"
    "        slope=mix(slope,other,bvec2(back.x*ahead.x<0. && abs(other.x)<abs(slope.x),back.y*ahead.y<0. && abs(other.y)<abs(slope.y)));\n"
    "    }\n"
    "    vec2 scale=vec2(projection[0][0],projection[1][1]);\n"
    "    vec2 ndc=((gl_FragCoord.xy-viewport.xy)/viewport.zw*2.-1.)*vec2(1.,-1.);\n"
    "    vec2 ray=(-ndc-projection[2].xy)/scale;\n"
    "    float z=-projection[3][2]/(reversed!=0?(1.+projection[2][2])-d:d+projection[2][2]);\n"
    "    vec2 n=slope*viewport.zw*scale*vec2(.5,-.5)*((reversed!=0?-z:z)/projection[3][2]);\n"
    "    normal=normalize(mat3(camera)*vec3(n,1.-dot(n,ray)));\n"
    "    return (camera*vec4(ray*z,z,1.)).xyz;\n"
    "}\n"
    "vec2 scene_shadow_gradient(vec3 normal,vec3 u,vec3 v,vec3 depth){\n"
    "    vec3 vx=cross(v,normal), uy=cross(normal,u);\n"
    "    float det=dot(u,vx);\n"
    "    return abs(det)>1.e-12?vec2(dot(depth,vx),dot(depth,uy))/det:vec2(0);\n"
    "}\n";

static const char receiver_vertex[] =
    "#version 330 core\n"
    "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2); gl_Position=vec4(p*2-1,0,1);}\n";

static int environment_resources_for(int projector)
{
    static const char caster_vertex[] =
        "#version 330 core\n"
        "layout(location=0) in vec3 position; layout(location=1) in vec2 nodes;\n"
        "layout(location=2) in float weight; layout(location=3) in vec2 uv;\n"
        "uniform mat4 bones[64], frame; uniform float radius; uniform vec4 uv_transform[2];\n"
        "out vec2 texcoord; void main(){\n"
        "vec3 p=mix(bones[int(nodes.y)]*vec4(position,1),bones[int(nodes.x)]*vec4(position,1),weight).xyz;\n"
        "vec3 q=transpose(mat3(frame))*(p-frame[3].xyz)/radius;\n"
        "gl_Position=radius<0.0?frame*vec4(p,1):vec4(q.xy,0.5-0.5*q.z,1);\n"
        "texcoord=vec2(dot(vec4(uv,0,1),uv_transform[0]),dot(vec4(uv,0,1),uv_transform[1]));}\n";
    static const char caster_fragment[] =
        "#version 330 core\n"
        "in vec2 texcoord; uniform sampler2D alpha_map; uniform int alpha_test;\n"
        "void main(){if(alpha_test!=0 && texture(alpha_map,texcoord).a<=127.0/255.0) discard;}\n";
    /* Rasterize the exit faces of the swept caster bounds. A visible receiver
       must lie between the camera and an exit face. This also holds when the
       camera is inside the volume, and each pixel is covered at most once. */
    static const char sun_vertex[] =
        "#version 330 core\n"
        "uniform mat4 frame,camera,projection; uniform vec4 reach_min,reach_max;\n"
        "uniform vec2 clip_offset; uniform float radius; uniform int reversed_depth;\n"
        "const int corners[6]=int[6](0,1,2,2,1,3);\n"
        "void main(){int face=gl_VertexID/6, axis=face/2, upper=face%2;\n"
        "vec3 eye=transpose(mat3(frame))*(camera[3].xyz-frame[3].xyz)/radius;\n"
        "if((upper==0 && eye[axis]<reach_min[axis]) || (upper==1 && eye[axis]>reach_max[axis]))"
        "{gl_Position=vec4(2,2,0,1);return;}\n"
        "int corner=corners[gl_VertexID%6]; vec3 t=vec3(0);t[axis]=float(upper);\n"
        "t[(axis+1)%3]=float(corner&1);t[(axis+2)%3]=float(corner>>1);\n"
        "vec3 q=mix(reach_min.xyz,reach_max.xyz,t);q.z/=dot(frame[2].xyz,frame[2].xyz);\n"
        "vec3 world=frame[3].xyz+mat3(frame)*q*radius;\n"
        "gl_Position=projection*vec4(transpose(mat3(camera))*(world-camera[3].xyz),1);\n"
        "gl_Position.xy+=clip_offset*gl_Position.w;\n"
        "if(reversed_depth!=0)gl_Position.z=gl_Position.w-gl_Position.z;}\n";
    /* A multisample depth resolve can pick a sample anywhere within the pixel.
       Bound the resulting plane-depth error by projecting half a screen pixel
       onto the receiver plane. Only BSP self-comparisons need this tolerance. */
    static const char receiver_fragment[] =
        "#version 330 core\n"
        "uniform sampler2D scene_depth, shadow_depth; uniform mat4 camera, projection, frame;\n"
        "uniform vec4 viewport; uniform vec4 color; uniform float radius; uniform int reversed_depth, soft;\n"
        "out vec4 result;\n"
        "#ifdef SUN\n"
        "uniform int sun_multisampled;\n"
        "float sun_resolve_bias(vec2 gradient,float view_depth) {\n"
        "    if(sun_multisampled==0) return 0.;\n"
        "    vec3 plane=sun_frame[2].xyz+gradient.x*sun_frame[0].xyz+gradient.y*sun_frame[1].xyz;\n"
        "    vec2 slope=vec2(dot(plane,camera[0].xyz),dot(plane,camera[1].xyz));\n"
        "    vec2 spread=abs(slope/(viewport.zw*vec2(projection[0][0],projection[1][1])));\n"
        "    return (.5*view_depth/sun_color_radius.w)*(spread.x+spread.y);\n"
        "}\n"
        "#endif\n"
        "float compare_at(vec2 uv,float z,vec2 gradient){\n"
        "vec2 size=vec2(textureSize(shadow_depth,0)); vec2 center=(floor(uv*size)+0.5)/size;\n"
        "if(any(lessThan(center,vec2(0)))||any(greaterThan(center,vec2(1)))) return 0;\n"
        "float stored=texture(shadow_depth,center).r;\n"
        "return stored>0 && stored>z+dot(center-uv,gradient)+0.0001?1.0:0.0;}\n"
        "void main(){\n"
        "float d=texelFetch(scene_depth,ivec2(gl_FragCoord.xy),0).r;\n"
        "if((reversed_depth!=0 && d<=0)||(reversed_depth==0 && d>=1)) discard;\n"
        "vec3 normal; vec3 world=scene_position(scene_depth,d,camera,projection,viewport,reversed_depth,normal);\n"
        "vec3 q=transpose(mat3(frame))*(world-frame[3].xyz)/radius;\n"
        "#ifdef SUN\n"
        "result=sun_light(world,normal,true,dot(camera[3].xyz-world,camera[2].xyz));\n"
        "#else\n"
        "if(any(greaterThan(abs(q.xy),vec2(1)))||q.z< -1||q.z>4) discard;\n"
        "vec2 uv=q.xy*.5+.5; float depth=.5-.5*q.z;\n"
        "vec2 gradient=scene_shadow_gradient(normal,frame[0].xyz,frame[1].xyz,-frame[2].xyz);\n"
        "float shadow;\n"
        "if(soft!=0) shadow=shadow_environment(shadow_depth,uv,depth,gradient,soft);\n"
        "else {vec2 size=vec2(textureSize(shadow_depth,0)), f=fract(uv*size-0.5), base=uv-f/size;\n"
        "shadow=mix(mix(compare_at(base,depth+dot(base-uv,gradient),gradient),compare_at(base+vec2(1,0)/size,depth+dot(base+vec2(1,0)/size-uv,gradient),gradient),f.x),\n"
        "mix(compare_at(base+vec2(0,1)/size,depth+dot(base+vec2(0,1)/size-uv,gradient),gradient),compare_at(base+1/size,depth+dot(base+1/size-uv,gradient),gradient),f.x),f.y);}\n"
        "float fade=clamp(1-q.z/4,0,1)*clamp(1+q.z*2,0,1);\n"
        "float facing=max(dot(normal,-frame[2].xyz),0.);\n"
        "if(color.w==0.) shadow*=sun_fallback(world);\n"
        "result=vec4(mix(vec3(1),color.xyz,shadow*fade*facing),1);\n"
        "#endif\n}\n";
    int size = 128 * (int)halo_shadow_resolution_scale();
    if (environment.failed_size != size) environment.failed_size = 0;
    if ((!projector && environment.failed_size) || !create_resources()) return 0;
    if (!environment.caster)
    {
        environment.caster = environment_program(caster_vertex, caster_fragment);
        if (environment.caster)
        {
            environment.caster_frame = glGetUniformLocation(environment.caster, "frame");
            environment.caster_radius = glGetUniformLocation(environment.caster, "radius");
            environment.caster_alpha_map = glGetUniformLocation(environment.caster, "alpha_map");
            environment.caster_bones = glGetUniformLocation(environment.caster, "bones");
            environment.caster_uv = glGetUniformLocation(environment.caster, "uv_transform");
            environment.caster_alpha = glGetUniformLocation(environment.caster, "alpha_test");
            environment.opaque_caster = environment_program(caster_vertex, "#version 330 core\nvoid main(){}");
            if (environment.opaque_caster)
            {
                environment.opaque_frame = glGetUniformLocation(environment.opaque_caster, "frame");
                environment.opaque_radius = glGetUniformLocation(environment.opaque_caster, "radius");
                environment.opaque_bones = glGetUniformLocation(environment.opaque_caster, "bones");
            }
        }
    }
    /* A fixture or flashlight writes its own depth array. It needs the caster
       program, but never the legacy environmental depth attachment. */
    if (projector) return environment.caster != 0;
    if (!environment.receiver)
    {
        const char version[] = "#version 330 core\n";
        char source[sizeof(receiver_fragment)+sizeof(shadow_filter)+sizeof(sun_coverage)+sizeof(scene_receiver)];
        strcpy(source,version);
        strcat(source,scene_receiver);
        strcat(source,shadow_filter);
        strcat(source,sun_coverage);
        strcat(source,receiver_fragment+sizeof(version)-1);
        environment.receiver = environment_program(receiver_vertex,source);
        if (environment.receiver) environment_receiver_locations(environment.receiver, &environment.uniforms, 0);
    }
    if (sun.projecting && !sun.static_caster)
    {
        /* The sign records sky ownership. Both signs block model receivers. */
        static const char sun_fragment[] =
            "#version 330 core\n"
            "in vec2 texcoord; uniform sampler2D alpha_map; uniform int alpha_test, eligible; out float visibility;\n"
            "void main(){if(alpha_test!=0 && texture(alpha_map,texcoord).a<=127.0/255.0) discard;"
            "visibility=eligible!=0?gl_FragCoord.z:-gl_FragCoord.z;}\n";
        sun.static_caster = environment_program(caster_vertex,sun_fragment);
        if (!sun.static_caster) return 0;
    }
    if (sun.projecting && (!sun.receiver || sun.receiver_filter != modern_shadows_filter()))
    {
        static const char sun_extensions[] =
            "#ifdef GL_ARB_texture_gather\n#extension GL_ARB_texture_gather : enable\n#define SUN_GATHER\n#endif\n#define SUN\n";
        char filter[48];
        char source[sizeof(receiver_fragment)+sizeof(shadow_filter)+sizeof(sun_coverage)+sizeof(sun_lighting)+sizeof(sun_extensions)+sizeof(scene_receiver)+sizeof(filter)];
        const char version[] = "#version 330 core\n";
        strcpy(source, version);
        strcat(source,sun_extensions);
        sun.receiver_filter = modern_shadows_filter();
        snprintf(filter,sizeof(filter),"#define SUN_FILTER %d\n",sun.receiver_filter);
        strcat(source,filter);
        strcat(source,scene_receiver);
        strcat(source,shadow_filter);
        strcat(source,sun_coverage);
        strcat(source,sun_lighting);
        strcat(source, receiver_fragment + sizeof(version) - 1);
        if (sun.receiver) glDeleteProgram(sun.receiver);
        sun.checked_receiver_target = 0;
        sun.receiver = environment_program(sun_vertex, source);
        if (!sun.receiver) return 0;
        environment_receiver_locations(sun.receiver, &sun.uniforms, 1);
    }
    if (!environment.caster || !environment.receiver) return 0;
    if (!environment.depth || environment.size != size)
    {
        if (!environment_resize_texture(&environment.depth, &environment.depth_fbo, size, size, 0)) return 0;
        environment.checked_handoff_target = 0;
        environment.size = size;
    }
    return 1;
}

static int environment_resources(void)
{
    return environment_resources_for(0);
}

/* Hardware depth resolves can pick a model sample even when the stencil test
   allows the level to receive a shadow at other samples of the same pixel.
   Resolve a level sample once per view and share it among all projectors. */
static int resolve_world_depth(int samples)
{
    static const char fragment[] =
        "#version 430 core\n"
        "uniform sampler2DMS depths; uniform usampler2DMS stencils;\n"
        "uniform int samples; uniform vec4 offsets[8]; uniform float clear_depth;\n"
        "void main(){ivec2 p=ivec2(gl_FragCoord.xy),last=textureSize(depths)-1;\n"
        "    gl_FragDepth=clear_depth;\n"
        "    for(int i=0;i<samples;i++){\n"
        "        if((texelFetch(stencils,p,i).r&129u)!=128u) continue;\n"
        "        float d=texelFetch(depths,p,i).r;\n"
        "        vec2 back=d-vec2(texelFetch(depths,max(p-ivec2(1,0),ivec2(0)),i).r,\n"
        "                         texelFetch(depths,max(p-ivec2(0,1),ivec2(0)),i).r);\n"
        "        vec2 ahead=vec2(texelFetch(depths,min(p+ivec2(1,0),last),i).r,\n"
        "                        texelFetch(depths,min(p+ivec2(0,1),last),i).r)-d;\n"
        "        vec2 slope=mix(ahead,back,lessThan(abs(back),abs(ahead)));\n"
        "        gl_FragDepth=d+dot(offsets[i].xy,slope); break;\n"
        "    }}\n";
    GLenum none = GL_NONE;
    int width = environment.scene_size[0], height = environment.scene_size[1];
    GLuint depth = 0, stencil = 0, program = environment.resolve_program;
    int direct;
    if (samples < 2 || samples > 8 || !create_resources()) return 0;
    if (!program)
    {
        environment.resolve_program = program = environment_program(receiver_vertex,fragment);
        if (!program) return 0;
        glUseProgram(program);
        environment.resolve_clear_depth = glGetUniformLocation(program,"clear_depth");
        glUniform1i(glGetUniformLocation(program,"depths"),6);
        glUniform1i(glGetUniformLocation(program,"stencils"),7);
    }
    glUseProgram(program);
    direct = xgpu_gl_scene_sample_views(environment.destination, &depth, &stencil);
    if (!direct && !environment.sample_depth)
    {
        glGenTextures(1,&environment.sample_depth);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,environment.sample_depth);
        glTexStorage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE,samples,environment.scene_format,width,height,GL_TRUE);
        glGenTextures(1,&environment.sample_stencil);
        glTextureView(environment.sample_stencil,GL_TEXTURE_2D_MULTISAMPLE,environment.sample_depth,environment.scene_format,0,1,0,1);
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,environment.sample_stencil);
        glTexParameteri(GL_TEXTURE_2D_MULTISAMPLE,GL_DEPTH_STENCIL_TEXTURE_MODE,GL_STENCIL_INDEX);
        if (!environment.sample_fbo) glGenFramebuffers(1,&environment.sample_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER,environment.sample_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D_MULTISAMPLE,environment.sample_depth,0);
        glDrawBuffers(1,&none); glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) return 0;
    }
    if (environment.offsets_samples != samples)
    {
        float offsets[8][4] = {{0}};
        int i;
        glBindFramebuffer(GL_FRAMEBUFFER, environment.destination);
        for (i=0;i<samples;i++)
        {
            glGetMultisamplefv(GL_SAMPLE_POSITION,i,offsets[i]);
            offsets[i][0]=.5f-offsets[i][0];
            offsets[i][1]=.5f-offsets[i][1];
        }
        glUniform4fv(glGetUniformLocation(program,"offsets[0]"),samples,offsets[0]);
        glUniform1i(glGetUniformLocation(program,"samples"),samples);
        environment.offsets_samples = samples;
    }
    glDisable(GL_SCISSOR_TEST);
    if (!direct)
    {
        depth = environment.sample_depth;
        stencil = environment.sample_stencil;
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,environment.sample_fbo);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,environment.destination);
        glBlitFramebuffer(0,0,width,height,0,0,width,height,GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT,GL_NEAREST);
    }
    glBindFramebuffer(GL_FRAMEBUFFER,environment.scene_fbo);
    glBindTextures(6,1,&depth); glBindSampler(6,0);
    glBindTextures(7,1,&stencil); glBindSampler(7,0);
    glViewport(0,0,width,height);
    glDisable(GL_CULL_FACE); glDisable(GL_POLYGON_OFFSET_FILL); glDisable(GL_STENCIL_TEST);
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE); glDepthRange(0,1);
    glUniform1f(environment.resolve_clear_depth,xgpu_reversed_depth?0.f:1.f);
    glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES,0,3);
    return glGetError()==GL_NO_ERROR;
}

static int environment_snapshot(void)
{
    int size[2];
    GLenum format;
    GLuint source;
    int samples = xgpu_gl_scene_target(&environment.destination, size, &format, &source, environment.viewport, environment.pixel_center);
    if (!samples) return 0;
    environment.multisampled_depth = source == 0;
    if (size[0] != environment.scene_size[0] || size[1] != environment.scene_size[1] || format != environment.scene_format || samples != environment.sample_count)
    {
        if (environment.scene_depth) glDeleteTextures(1, &environment.scene_depth);
        if (environment.sample_stencil) glDeleteTextures(1,&environment.sample_stencil);
        if (environment.sample_depth) glDeleteTextures(1,&environment.sample_depth);
        environment.sample_depth = environment.sample_stencil = 0;
        environment.sample_count = samples;
        environment.offsets_samples = 0;
        environment.resolve_unavailable = 0;
        environment.scene_depth = 0;
        environment.scene_fbo_complete = 0;
        sun.checked_receiver_target = environment.checked_handoff_target = 0;
        environment.verified_copy_source = 0;
        environment.copied = 0;
        memcpy(environment.scene_size, size, sizeof(size));
        environment.scene_format = format;
    }
    if (environment.copied) return 1;
    if (!environment.scene_fbo) glGenFramebuffers(1, &environment.scene_fbo);
    if (!environment.scene_depth)
    {
        glGenTextures(1, &environment.scene_depth);
        if (!environment.scene_depth) return 0;
        glActiveTexture(GL_TEXTURE10);
        glBindTexture(GL_TEXTURE_2D, environment.scene_depth);
        glTexImage2D(GL_TEXTURE_2D, 0, format, size[0], size[1], 0, GL_DEPTH_STENCIL,
            format == GL_DEPTH32F_STENCIL8 ? GL_FLOAT_32_UNSIGNED_INT_24_8_REV : GL_UNSIGNED_INT_24_8, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    /* Single-sample depth/stencil images have identical formats. Copy both
       planes together without a framebuffer depth resolve. The receiver
       always samples its private image, including on the multisample path. */
    if (sun.projecting && source && glCopyImageSubData)
    {
        if (environment.verified_copy_source != source) sun.checked_receiver_target = environment.checked_handoff_target = 0;
        glCopyImageSubData(source,GL_TEXTURE_2D,0,0,0,0,environment.scene_depth,
            GL_TEXTURE_2D,0,0,0,0,size[0],size[1],1);
        /* Source/target format, dimensions and sample count are fixed for
           this image pair. Validate a new pair before trusting it. A rejected
           copy still takes the depth-blit path on the same frame. */
        if (environment.verified_copy_source == source || glGetError() == GL_NO_ERROR)
        {
            environment.verified_copy_source = source;
            environment.copied = 1;
            return 1;
        }
        environment.verified_copy_source = 0;
    }
    sun.checked_receiver_target = environment.checked_handoff_target = 0;
    environment.verified_copy_source = 0;
    if (!environment.scene_fbo) return 0;
    glBindFramebuffer(GL_FRAMEBUFFER, environment.scene_fbo);
    if (!environment.scene_fbo_complete)
    {
        GLenum none = GL_NONE;
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, environment.scene_depth, 0);
        glDrawBuffers(1, &none);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return 0;
        environment.scene_fbo_complete = 1;
    }
    if (samples > 1 && !environment.resolve_unavailable)
    {
        if (resolve_world_depth(samples))
        {
            environment.copied = 1;
            return 1;
        }
        /* A driver may refuse the stencil view. Keep the original depth
           blit for this target and retry when the format or samples change. */
        environment.resolve_unavailable = 1;
        glGetError();
        glBindFramebuffer(GL_FRAMEBUFFER, environment.scene_fbo);
    }
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, environment.destination);
    glBlitFramebuffer(0,0,size[0],size[1],0,0,size[0],size[1],GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    environment.copied = glGetError() == GL_NO_ERROR;
    return environment.copied;
}

int modern_environment_begin(const float frame[16], float radius, int soft)
{
    /* A frame has a separate bounded environmental workload. Exhaustion keeps
       the stock projection; neither selection nor resources consume local slots. */
    if (drawing || !xgpu_gl_ready() || environment.count >= 32) return 0;
    environment.count++;
    if (!environment_snapshot() || !environment_resources())
    {
        environment.failed_size = 128 * (int)halo_shadow_resolution_scale();
        xgpu_gl_end_external_pass();
        return 0;
    }
    memcpy(environment.frame, frame, sizeof(environment.frame));
    environment.radius = radius;
    environment.soft = soft;
    drawing = environment_drawing = 1;
    draw_count = failed = 0;
    return 1;
}

/* Conservative projection of the bounded receiver volume. If it crosses
   the eye plane, keep the complete viewport; a smaller rectangle is unsafe. */
static void environment_scissor(const float camera[16], const float projection[16], int rectangle[4])
{
    float low[2] = {1,1}, high[2] = {0,0};
    int corner, axis, j;
    memcpy(rectangle, environment.viewport, sizeof(environment.viewport));
    for (corner = 0; corner < 8; corner++)
    {
        float q[3] = {corner & 1 ? 1.f : -1.f, corner & 2 ? 1.f : -1.f, corner & 4 ? 4.f : -1.f};
        float world[3], view[3] = {0,0,0}, screen[2];
        for (axis = 0; axis < 3; axis++)
        {
            world[axis] = environment.frame[12 + axis] - camera[12 + axis];
            for (j = 0; j < 3; j++) world[axis] += environment.frame[j * 4 + axis] * q[j] * environment.radius;
        }
        for (axis = 0; axis < 3; axis++)
            for (j = 0; j < 3; j++) view[axis] += camera[axis * 4 + j] * world[j];
        if (!(view[2] < -0.001f)) return;
        screen[0] = ((projection[0] * view[0] + projection[8] * view[2]) / -view[2] + 1.f) * .5f;
        screen[1] = (1.f - (projection[5] * view[1] + projection[9] * view[2]) / -view[2]) * .5f;
        for (axis = 0; axis < 2; axis++)
        {
            if (screen[axis] < low[axis]) low[axis] = screen[axis];
            if (screen[axis] > high[axis]) high[axis] = screen[axis];
        }
    }
    for (axis = 0; axis < 2; axis++)
    {
        int extent = environment.viewport[axis + 2];
        float margin = 2.f + environment.pixel_center[axis];
        float a = low[axis] * extent - margin, b = high[axis] * extent + margin;
        int first = a <= 0 ? 0 : a >= extent ? extent : (int)a;
        int last = b <= 0 ? 0 : b >= extent ? extent : (int)b + 1;
        rectangle[axis] += first;
        rectangle[axis + 2] = last > first ? last - first : 0;
    }
}

/* The far and contact tiles share one attachment. The remaining tiles
   share the object atlas, with the close tile below or beside the wide tile. */
enum { POSED_WIDE = 1, POSED_DETAIL = 2, POSED_CLOSE = 4, POSED_FAR = 8, POSED_CONTACT = 16,
    POSED_ALL = POSED_WIDE | POSED_DETAIL | POSED_CLOSE | POSED_FAR | POSED_CONTACT };

/* Keep the posed tiles together so that each is visited once. Static
   surfaces have separate per-draw metadata and retain their original limit. */
static int sun_object_batch(void)
{
    return sun.projecting && !sun.writing;
}

/* Depth alone is independent of draw order. Static sun surfaces also
   write sky eligibility, so equal depths must keep their original order. */
static int environment_order_casters(void)
{
    if (sun.writing || !environment.opaque_caster) return 0;
    return shadow_draw_order(environment.order, xgpu_texture_lookup_serial());
}

static int environment_draw_depth(GLuint target)
{
    int opaque_count, i;
    const float *caster_frame;
    float caster_radius;
    GLuint p = sun.writing ? sun.static_caster : environment.caster;
    GLint frame=environment.caster_frame, radius=environment.caster_radius, alpha_map=environment.caster_alpha_map;
    GLint bones=environment.caster_bones, uv=environment.caster_uv, alpha=environment.caster_alpha, eligible=-1;
    if (sun.writing)
    {
        frame=glGetUniformLocation(p,"frame"); radius=glGetUniformLocation(p,"radius");
        alpha_map=glGetUniformLocation(p,"alpha_map"); bones=glGetUniformLocation(p,"bones");
        uv=glGetUniformLocation(p,"uv_transform"); alpha=glGetUniformLocation(p,"alpha_test");
        eligible=glGetUniformLocation(p,"eligible");
    }
    int previous = -1;
    int draw, success = !failed && (draw_count > 0 || spots.rendering || sun.projecting);
    if (success)
    {
        int depth_size = spots.rendering ? spots.size : environment.size;
        int x = sun.drawing_detail * depth_size, y = 0, side = depth_size;
        int tile = sun.drawing_far ? POSED_FAR : sun.drawing_detail == 8 ? POSED_CONTACT :
            sun.drawing_detail == 2 ? POSED_CLOSE : sun.drawing_detail == 1 ? POSED_DETAIL : POSED_WIDE;
        if (sun.retained_tiles & tile) return 1;
        if (sun.drawing_detail == 8)
        {
            x = 0;
            y = sun.far_available ? sun.size : 0;
            side = sun.contact_side;
        }
        else if (sun.detail_scale > 1 && sun.drawing_detail == 1)
            side *= sun.detail_scale;
        else if (sun.detail_scale > 1 && sun.drawing_detail == 2)
        {
            x = 0;
            y = depth_size;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, target);
        glViewport(x,y,side,side);
        glClipControl(GL_LOWER_LEFT,GL_ZERO_TO_ONE);
        glDisable(GL_SCISSOR_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE); glDisable(GL_POLYGON_OFFSET_FILL);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_GREATER); glDepthMask(GL_TRUE);
        glDepthRange(0,1); glClearDepth(0); glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
        if (sun.writing && !sun.drawing_far && sun.static_detail)
        {
            /* The signed wide and detail regions survive each other's cache misses. */
            int side = sun.drawing_detail ? depth_size*sun.detail_scale : depth_size;
            glEnable(GL_SCISSOR_TEST);
            glScissor(sun.drawing_detail ? depth_size : 0,0,side,side);
        }
        if (sun.retained_tiles)
        {
            glEnable(GL_SCISSOR_TEST);
            glScissor(x,y,side,side);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        else
        {
            if (sun.drawing_detail==8 && !sun.far_available && !sun.contact_drawn) glClear(GL_DEPTH_BUFFER_BIT);
            if (!sun.partial && (!sun.drawing_detail || sun.writing) && !spots.spot_partial) glClear(GL_DEPTH_BUFFER_BIT);
        }
        if (sun.writing)
        {
            glColorMask(GL_TRUE,GL_FALSE,GL_FALSE,GL_FALSE);
            if (!sun.partial) { glClearColor(0,0,0,0); glClear(GL_COLOR_BUFFER_BIT); }
        }
        /* The wide clear also clears detail and close in the shared atlas. */
        if (sun.detail_covers_near && tile == POSED_WIDE) return 1;
        caster_frame = sun.drawing_far ? sun.far_frame : sun.drawing_detail==8 ? sun.contact_frame :
            sun.drawing_detail==2 ? sun.close_frame : sun.drawing_detail ? sun.detail_frame : environment.frame;
        caster_radius = sun.drawing_far ? modern_environment_sun_outer_radius(environment.radius) :
            sun.drawing_detail==8 ? sun.contact_radius : sun.drawing_detail==2 ? sun.close_radius :
            sun.drawing_detail ? sun.detail_radius : environment.radius;
        glBindVertexArray(vao);
        opaque_count = sun.projecting ? sun.opaque_count : environment_order_casters();
        if (opaque_count)
        {
            glUseProgram(environment.opaque_caster);
            glUniformMatrix4fv(environment.opaque_frame,1,GL_FALSE,caster_frame);
            glUniform1f(environment.opaque_radius,caster_radius);
        }
        for (i=0;i<draw_count;i++)
        {
            int mesh;
            if (i == opaque_count)
            {
                previous = -1;
                glUseProgram(p);
                glUniformMatrix4fv(frame,1,GL_FALSE,caster_frame);
                glUniform1f(radius,caster_radius);
                glUniform1i(alpha_map,9);
                glActiveTexture(GL_TEXTURE9); glBindSampler(9,alpha_sampler);
            }
            draw = opaque_count ? environment.order[i] : i;
            mesh = draws[draw].mesh;
            if (sun.writing && !(sun.surface_tiles[draw] & (sun.drawing_far ? SUN_TILE_FAR : sun.drawing_detail ? SUN_TILE_DETAIL : SUN_TILE_NEAR))) continue;
            if (!sun.writing && sun.drawing_detail && !(draws[draw].sun_detail & sun.drawing_detail)) continue;
            if (sun.projecting && !sun.writing && !sun.drawing_far && (draws[draw].sun_detail & 4) &&
                sun.drawing_detail == 0) continue;
            if (i < opaque_count) bind_caster_draw(draw, &previous, environment.opaque_bones, -1, -1);
            else bind_caster_draw(draw, &previous, bones, uv, alpha);
            if (sun.writing)
            {
                const unsigned char *owners=sun.surface_sky[draw];
                int first=0, count=meshes[mesh].count/3;
                while (first<count)
                {
                    int last=first+1, lit=owners[first]==sun.sky;
                    while (last<count && (owners[last]==sun.sky)==lit) last++;
                    glUniform1i(eligible,lit);
                    glDrawElements(GL_TRIANGLES,(last-first)*3,GL_UNSIGNED_SHORT,
                        (void *)(size_t)(first*3*sizeof(unsigned short)));
                    first=last;
                }
            }
            else glDrawElements(GL_TRIANGLES,meshes[mesh].count,GL_UNSIGNED_SHORT,NULL);
        }
        /* Storage and programs are checked when created. Like the local-light
           depth pass, keep draws asynchronous; debug.gl_debug reports command
           errors through the desktop callback without a query after each map. */
    }
    return success;
}

/* A sun handoff reuses the same single-sample receiver and immutable caster
   meshes. Check new draw inputs and targets before leaving their repeat draws
   queued. The ordinary per-object and multisample paths retain both checks. */
static int environment_draw_receiver(int handoff)
{
    GLuint target = environment.verified_copy_source ? environment.destination : 0;
    int repeat = target && (sun.projecting ? target == sun.checked_receiver_target :
        handoff && target == environment.checked_handoff_target);
    int i;
    if (handoff && target && target != environment.checked_handoff_target)
        for (i = 0; i < mesh_count; i++) meshes[i].handoff_nodes = 0;
    if (repeat && !sun.projecting)
    {
        for (i = 0; i < draw_count; i++)
        {
            const struct shadow_mesh *mesh = &meshes[draws[i].mesh];
            if (mesh->handoff_nodes != draws[i].nodes || mesh->handoff_alpha != draws[i].alpha)
            {
                repeat = 0;
                break;
            }
        }
    }
    if (!repeat && handoff) environment.checked_handoff_target = 0;
    if (!repeat && glGetError() != GL_NO_ERROR) return 0;
    glDrawArrays(GL_TRIANGLES, 0, sun.projecting ? 36 : 3);
    if (repeat) return 1;
    if (glGetError() != GL_NO_ERROR) return 0;
    if (sun.projecting) sun.checked_receiver_target = target;
    else if (handoff && target)
    {
        environment.checked_handoff_target = target;
        for (i = 0; i < draw_count; i++)
        {
            struct shadow_mesh *mesh = &meshes[draws[i].mesh];
            mesh->handoff_nodes = draws[i].nodes;
            mesh->handoff_alpha = draws[i].alpha;
        }
    }
    return 1;
}

int modern_environment_end(int complete, const float camera[16], const float projection[16], const float color[3], int handoff)
{
    const struct environment_receiver_uniforms *u = sun.projecting ? &sun.uniforms : &environment.uniforms;
    GLuint p;
    float viewport[4], rgba[4] = {color[0],color[1],color[2],handoff ? 0.f : 1.f};
    int scissor[4];
    int draw, success = complete && !failed && (sun.projecting ? sun.ready : draw_count > 0);
    if (!environment_drawing) return 0;
    if (success && !sun.projecting) success = environment_draw_depth(environment.depth_fbo);
    if (success)
    {
        p=sun.projecting ? sun.receiver : environment.receiver;
        glBindFramebuffer(GL_FRAMEBUFFER,environment.destination);
        glClipControl(GL_UPPER_LEFT,GL_ZERO_TO_ONE);
        glViewport(environment.viewport[0],environment.viewport[1],environment.viewport[2],environment.viewport[3]);
        if (sun.projecting) memcpy(scissor,environment.viewport,sizeof(scissor));
        else environment_scissor(camera, projection, scissor);
        glScissor(scissor[0],scissor[1],scissor[2],scissor[3]);
        glEnable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
        /* Preserve the stock environmental receiver boundary. Model base passes
           already contain local illumination; multiplying them here would
           shadow unrelated light contributions. */
        glEnable(GL_STENCIL_TEST); glStencilFunc(GL_EQUAL,128,129);
        glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP); glStencilMask(0);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
        glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFunc(sun.projecting ? GL_DST_COLOR : GL_ZERO,sun.projecting ? GL_ONE_MINUS_SRC_ALPHA : GL_SRC_COLOR);
        glUseProgram(p);
        glBindTextures(8,1,sun.projecting ? &sun.object_depth : &environment.depth); glBindSampler(8,0);
        glBindTextures(10,1,&environment.scene_depth); glBindSampler(10,0);
        if (sun.projecting)
        {
            /* Model and BSP draws run between depth generation and projection. */
            glBindVertexArray(vao);
            glDisable(GL_CULL_FACE);
            glDisable(GL_POLYGON_OFFSET_FILL);
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
            glDepthRange(0,1);
            glEnable(GL_DEPTH_TEST);
            glEnable(GL_DEPTH_CLAMP);
            glDepthFunc(xgpu_reversed_depth ? GL_LEQUAL : GL_GEQUAL);
            glUniform2f(u->clip_offset,2.f*environment.pixel_center[0]/environment.viewport[2],
                -2.f*environment.pixel_center[1]/environment.viewport[3]);
            /* Bound the union of both depth tiles in the projector frame. */
            float lo[4]={-1,-1,-1,0}, hi[4]={1,1,1,0};
            if (sun.far_available) for (int i=0;i<2;i++)
            {
                float scale=sun.region[10], center=(1.f-2.f*sun.region[8+i])*scale;
                if (center-scale<lo[i]) lo[i]=center-scale;
                if (center+scale>hi[i]) hi[i]=center+scale;
            }
            glUniform4fv(u->reach_min,1,lo);
            glUniform4fv(u->reach_max,1,hi);
            glBindTextures(9,1,&sun.static_depth); glBindSampler(9,0);
            glUniformMatrix4fv(u->sun_frame,1,GL_FALSE,sun.frame);
            glUniform4fv(u->sun_color_radius,1,(const float[4]){color[0],color[1],color[2],sun.radius});
            glUniform1f(u->sun_untinted_strength,sun.untinted_strength);
            glUniform1i(u->sun_soft,sun.soft);
            glUniform1i(u->sun_multisampled,environment.multisampled_depth);
            glUniform4fv(u->sun_close,1,sun.close);
            glUniform4fv(u->sun_contact,1,sun.contact);
            glUniform4fv(u->sun_detail,1,sun.detail);
        }
        else
        {
            glUniform1i(u->soft,environment.soft);
            glUniform4fv(u->color,1,rgba);
        }
        if (sun.projecting || handoff)
        {
            glUniform4fv(u->sun_region,4,sun.region);
            glUniform4fv(u->sun_eye,1,sun.eye);
        }
        glUniform1i(u->reversed_depth,xgpu_reversed_depth);
        for (draw=0;draw<4;draw++) viewport[draw]=(float)environment.viewport[draw];
        viewport[0] += environment.pixel_center[0]; viewport[1] += environment.pixel_center[1];
        glUniform4fv(u->viewport,1,viewport);
        glUniformMatrix4fv(u->frame,1,GL_FALSE,environment.frame);
        glUniformMatrix4fv(u->camera,1,GL_FALSE,camera);
        glUniformMatrix4fv(u->projection,1,GL_FALSE,projection);
        glUniform1f(u->radius,environment.radius);
        success = environment_draw_receiver(handoff);
    }
    if (sun.projecting) glDisable(GL_DEPTH_CLAMP);
    glClipControl(GL_UPPER_LEFT,GL_ZERO_TO_ONE);
    xgpu_gl_end_external_pass();
    drawing=environment_drawing=0;
    return success;
}

static void sun_prepare_detail_range(long range);

/* Share the posed atlas' depth attachment while drawing static detail. Only
   the signed BSP visibility is retained between frames. */
static void sun_prepare_static_detail(void)
{
    if (sun.atlas_tiles > 1 && !sun.static_detail)
        sun.static_detail = environment_resize_texture(&sun.static_depth,&sun.object_fbo,
            (1+sun.detail_scale)*sun.size,sun.detail_scale*sun.size,1);
}

static int sun_depth_resources(long detail_range)
{
    if (sun.size != environment.size || !sun.static_depth || !sun.object_depth)
    {
        sun_release_far();
        if (!environment_resize_texture(&sun.static_depth, &environment.depth_fbo, environment.size, environment.size, 1)) return 0;
        sun.valid = sun.object_checked = 0;
        sun.checked_receiver_target = environment.checked_handoff_target = 0;
        /* Allocate at map preparation so looking down never resizes the atlas. */
        for (sun.atlas_tiles=3; sun.atlas_tiles>0; sun.atlas_tiles--)
            if (environment_resize_texture(&sun.object_depth,&sun.object_fbo,sun.atlas_tiles*environment.size,environment.size,0)) break;
        if (!sun.atlas_tiles) return 0;
        sun.contact_side = 0;
        sun.detail_scale = 1;
        sun.static_detail = 0;
        sun.size = environment.size;
        sun_prepare_detail_range(detail_range);
    }
    return 1;
}

/* The normal atlas holds wide, radial and player depth side by side. For a
   wider radial projection, stack wide and player in the first column and
   devote the remaining square to detail at the same texel density. */
static void sun_prepare_detail_range(long range)
{
    GLint max_texture, viewport[2];
    int scale;
    if (range < 8 || range > 20 || range % 4 != 0) return;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max_texture);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS,viewport);
    for (scale=(int)range/4; scale>1; scale--)
    {
        int width = (scale+1)*sun.size, height = scale*sun.size;
        if (width > max_texture || height > viewport[0] || height > viewport[1]) continue;
        if (!environment_resize_texture(&sun.object_depth,&sun.object_fbo,width,height,0)) continue;
        sun.detail_scale = scale;
        sun.atlas_tiles = 3;
        sun.object_checked = 0;
        break;
    }
    if (sun.atlas_tiles > 1)
        platform_log("GPU: sun shadow detail range %ld world units, %d pixels across",range,sun.size*sun.detail_scale);
    else
        platform_log("GPU: object detail tile unavailable at %d; using the wide sun map",sun.size);
}

/* Share a sampler with the distant depth map. Its N-by-N lower corner
   stays at the original address. A near-only view uses the whole texture.
   A failed resize leaves the distant map attached and usable. */
static void sun_prepare_contact(int cheaper_filter)
{
    GLint limit, viewport[2];
    int side, offset = sun.far_available ? sun.size : 0;
    sun.contact_side = 0;
    if (cheaper_filter || sun.atlas_tiles < 2) return;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS,viewport);
    for (side=sun.size>2048 ? 6144 : 3*sun.size;side>=sun.size;side=side>sun.size ? sun.size : 0)
    {
        if (side>viewport[0] || side>viewport[1] || side+offset>limit) continue;
        if (!environment_resize_texture(&sun.far_objects,&sun.far_fbo,side,side+offset,0)) continue;
        sun.contact_side = side;
        return;
    }
}

/* Halve the change in texel pitch on a log scale. Both handoffs overlap,
   so the original fine texels survive up close and the transition covers
   several world units at the extended ranges. */
float modern_environment_sun_contact_extent(float inner, float range)
{
    float radial, radius;
    if (inner<=0.f || !sun.contact_side || !sun.size) return 0.f;
    radial = modern_sun_detail_extent(range)/(float)sun.detail_scale;
    if (radial<=inner) return 0.f;
    radius = sqrtf(inner*radial)*(float)sun.contact_side/(float)sun.size;
    return radius<range ? radius : range;
}

/* Only map preparation calls this. Gameplay can keep using near sunlight
   even when the second allocation fails after the first has succeeded. */
static void sun_prepare_far(void)
{
    if (environment_resize_texture(&sun.far_bsp,&environment.depth_fbo,sun.size,sun.size,1) &&
        environment_resize_texture(&sun.far_objects,&sun.far_fbo,sun.size,sun.size,0))
    {
        sun.far_available = 1;
        platform_log("GPU: distant sun shadows prepared at %d x %d",sun.size,sun.size);
    }
    else
    {
        sun_release_far();
        platform_log("GPU: distant sun maps unavailable; using near sun shadows");
    }
}

static void sun_fit_tile(float tile_frame[16], float tile[4], const float frame[16], float radius,
    const float offset[2], float tile_radius)
{
    memcpy(tile_frame,frame,16*sizeof(float));
    for (int i=0;i<3;i++) {
        tile_frame[12+i] += frame[i]*offset[0]+frame[4+i]*offset[1];
        tile_frame[8+i] *= tile_radius/radius;
    }
    tile[0] = .5f+.5f*offset[0]/radius;
    tile[1] = .5f+.5f*offset[1]/radius;
    tile[2] = radius/tile_radius;
}

float modern_environment_sun_outer_radius(float near_radius)
{
    return sun.far_available ? 36.f : near_radius;
}

float modern_environment_sun_detail_radius(void)
{
    long range = sun.requested_detail_range;
    return range >= 4 && range <= 20 && range % 4 == 0 ? (float)range : 4.f;
}

/* Return the dirty BSP tiles, SUN_TILES_CACHED on a hit, or zero on failure. */
int modern_environment_sun_begin(const float frame[16], const float far_origin[3], float radius, const float region[16], const float detail[2], float *object_detail_radius, const float eye[3], const float close[3], const float contact[3], int reusable, int sky, int soft)
{
    float detail_radius;
    if (drawing || !xgpu_gl_ready()) return 0;
    sun.projecting = 1;
    if (!environment_resources()) goto fail;
    if (!sun_depth_resources(sun.requested_detail_range)) goto fail;
    *object_detail_radius = detail_radius = modern_environment_sun_detail_radius();
    memcpy(environment.frame,frame,sizeof(environment.frame));
    environment.radius = radius;
    environment.soft = soft;
    drawing = environment_drawing = 1;
    draw_count = failed = 0;
    sun.partial = 0;
    sun.soft = soft;
    sun_detail_caster = sun_detail_in_batch = sun.detail_drawn = 0;
    memcpy(sun.eye,eye,3*sizeof(float));
    sun.eye[3] = 1.f/(detail_radius*detail_radius);
    /* Leave a texel border for snapped centres and the Soft filter. */
    detail_radius = modern_sun_detail_extent(detail_radius);
    memcpy(sun.region,region,sizeof(sun.region));
    sun.region[14] = (float)sun.detail_scale;
    int required = SUN_TILE_NEAR;
    if (sky != sun.sky || radius != sun.radius) sun.valid = 0;
    sun.valid &= reusable;
    if (memcmp(sun.frame,frame,sizeof(sun.frame))) sun.valid &= ~SUN_TILE_NEAR;
    sun.region[10] = 1.f;
    if (sun.far_available)
    {
        /* Reconstructing this translation from the near origin makes it
           depend on rounding in a different grid cell during a scoped pan. */
        float far_frame[16];
        float far_scale = radius / modern_environment_sun_outer_radius(radius);
        memcpy(far_frame,frame,sizeof(far_frame));
        memcpy(far_frame+12,far_origin,3*sizeof(float));
        for (int i=0; i<3; i++) far_frame[8+i] /= far_scale;
        sun.region[8] = .5f+.5f*region[8]/radius;
        sun.region[9] = .5f+.5f*region[9]/radius;
        sun.region[10] = far_scale;
        required |= SUN_TILE_FAR;
        if (memcmp(far_frame,sun.far_frame,sizeof(far_frame))) sun.valid &= ~SUN_TILE_FAR;
        memcpy(sun.far_frame,far_frame,sizeof(far_frame));
    }
    sun.detail_radius = detail_radius;
    sun.close_radius = close[2];
    {
        float detail_frame[16];
        sun_fit_tile(detail_frame,sun.detail,frame,radius,detail,detail_radius);
        if (sun.static_detail)
        {
            required |= SUN_TILE_DETAIL;
            if (memcmp(sun.detail_frame,detail_frame,sizeof(detail_frame))) sun.valid &= ~SUN_TILE_DETAIL;
        }
        memcpy(sun.detail_frame,detail_frame,sizeof(detail_frame));
    }
    sun.close[2] = 0.f;
    sun.contact[2] = 0.f;
    sun.contact_radius = contact[2];
    if (sun.contact_side && contact[2]>0.f)
        sun_fit_tile(sun.contact_frame,sun.contact,frame,radius,contact,contact[2]);
    sun.contact[3] = (float)sun.contact_side;
    sun.close[3] = 1.f;
    if (close[2] > 0.f && sun.atlas_tiles==3)
        sun_fit_tile(sun.close_frame,sun.close,frame,radius,close,close[2]);
    sun.contact_drawn = 0;
    sun.detail[3] = 1.f/(float)(sun.detail_scale > 1 ? sun.detail_scale+1 : sun.atlas_tiles);
    sun.writing = required & ~sun.valid;
    if (!sun.writing) return SUN_TILES_CACHED;
    sun.sky=sky;
    memcpy(sun.frame,frame,sizeof(sun.frame));
    sun.radius = radius;
    return sun.writing;
fail:
    sun.projecting = 0;
    xgpu_gl_end_external_pass();
    return 0;
}

void modern_environment_sun_surfaces(const unsigned char *owners, int tiles)
{
    if (sun.writing && draw_count>0 && draw_count<=SHADOW_DRAWS)
    {
        sun.surface_sky[draw_count-1]=owners;
        sun.surface_tiles[draw_count-1]=(unsigned char)tiles;
    }
}

/* sun_weights reaches zero at 1.02 radii. Project that sphere onto both
   axes of the snapped tile used by sun_light. Only a joint BSP and object
   tile can supply the whole near projection. */
static int sun_detail_covers_near(void)
{
    int i, j;
    if (!sun.static_detail || !(sun.detail[2] > 0.f)) return 0;
    for (i=0; i<2; i++)
    {
        float center = 0.f, length2 = 0.f, magnitude = 0.f, extent;
        for (j=0; j<3; j++)
        {
            float axis = sun.frame[4*i+j];
            float term = (sun.eye[j]-sun.frame[12+j])*axis;
            center += term;
            magnitude += fabsf(term);
            length2 += axis*axis;
        }
        /* Leave room for rounding before the shader's .495 cutoff.
           Keep wide depth if large terms cancel in the projection. */
        center = (center*.5f/sun.radius+.5f-sun.detail[i])*sun.detail[2];
        extent = .51f*sqrtf(length2/sun.eye[3])*sun.detail[2]/sun.radius;
        if (!(magnitude < 64.f*sun.radius && fabsf(center)+extent < .4948f)) return 0;
    }
    return 1;
}

/* Flush in bounded batches so dense BSPs and large scenery collections share
   the same map without dropping later casters. Clear each attachment once. */
static int sun_draw_batch(void)
{
    /* An empty tail after a flush still has casters. Static BSP passes
       can also write depth into the posed maps' attachments. */
    int empty = !sun.writing && !sun.partial && !draw_count && !failed;
    if (!sun.projecting || !environment_drawing) return 0;
    if (!sun.partial) sun.detail_covers_near = !sun.writing && sun_detail_covers_near();
    if (empty && sun.object_maps_clear) return 1;
    /* All posed tiles share one queue until the batch is flushed. */
    sun.opaque_count = environment_order_casters();
    if (sun.opaque_count > 1) order_sun_casters(environment.order, sun.opaque_count, environment.frame);
    if (sun.writing & SUN_TILE_NEAR)
    {
        glBindFramebuffer(GL_FRAMEBUFFER,environment.depth_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sun.static_depth,0);
        GLenum target=GL_COLOR_ATTACHMENT0;
        glDrawBuffers(1,&target);
    }
    int ok = 1;
    if (!sun.writing || (sun.writing & SUN_TILE_NEAR))
        ok = environment_draw_depth(sun.writing ? environment.depth_fbo : sun.object_fbo);
    if (ok && (sun.writing & SUN_TILE_DETAIL))
    {
        GLenum output = GL_COLOR_ATTACHMENT0;
        glBindFramebuffer(GL_FRAMEBUFFER,sun.object_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sun.static_depth,0);
        glDrawBuffers(1,&output);
        sun.drawing_detail = 1;
        ok = environment_draw_depth(sun.object_fbo);
        sun.drawing_detail = 0;
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,0,0);
        output = GL_NONE;
        glDrawBuffers(1,&output);
    }
    /* Finish the wide atlas before switching to the far and contact atlas.
       The first draw on each attachment clears all its tiles. */
    if (!sun.writing) for (int tile=1; ok && tile<sun.atlas_tiles; tile++)
    {
        if (!(sun_detail_in_batch & tile) || (tile==2 && sun.close_radius<=0.f)) continue;
        sun.drawing_detail = tile;
        ok = environment_draw_depth(sun.object_fbo);
        sun.drawing_detail = 0;
        sun.detail_drawn |= tile;
    }
    if (ok && sun.far_available && (!sun.writing || (sun.writing & SUN_TILE_FAR)))
    {
        sun.drawing_far = 1;
        if (sun.writing)
        {
            GLenum target = GL_COLOR_ATTACHMENT0;
            glBindFramebuffer(GL_FRAMEBUFFER,sun.far_fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sun.far_bsp,0);
            glDrawBuffers(1,&target);
        }
        ok = environment_draw_depth(sun.far_fbo);
        if (sun.writing)
        {
            GLenum target = GL_NONE;
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,0,0);
            glDrawBuffers(1,&target);
        }
        sun.drawing_far = 0;
    }
    if (!sun.writing && ok && sun.contact[2]>0.f && (sun_detail_in_batch & 8))
    {
        sun.drawing_detail = 8;
        ok = environment_draw_depth(sun.far_fbo);
        sun.contact_drawn = 1;
        sun.drawing_detail = 0;
        sun.detail_drawn |= 8;
    }
    sun.object_maps_clear = ok && empty;
    sun_detail_in_batch = 0;
    sun.partial = 1;
    draw_count = 0;
    return ok;
}

int modern_environment_sun_static(int complete)
{
    /* Static detail borrows one scissored tile. The far BSP clear covers
       both regions of its shared attachment. The wide BSP has its own depth. */
    if (sun.writing & SUN_TILE_DETAIL) sun.valid_pose_tiles &= ~POSED_DETAIL;
    if (sun.writing & SUN_TILE_FAR) sun.valid_pose_tiles &= ~(POSED_FAR | POSED_CONTACT);
    int ok = complete && sun_draw_batch() && glGetError()==GL_NO_ERROR;
    if (ok) sun.valid |= sun.writing;
    glBindFramebuffer(GL_FRAMEBUFFER,environment.depth_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,0,0);
    GLenum none=GL_NONE;
    glDrawBuffers(1,&none);
    sun.partial = sun.writing = draw_count = 0;
    return ok;
}

struct sun_caster_pose
{
    int mesh, nodes, tiles, opaque;
    float matrices[SHADOW_NODES * 16];
};

/* Compare complete batches in submission order. A changed or removed caster
   invalidates its old coverage as well as the tiles that receive its new pose. */
static unsigned int sun_unchanged_object_tiles(void)
{
    static struct sun_caster_pose poses[SHADOW_DRAWS];
    static int last_count, last_detail;
    static float last_frame[5][16], last_radius[5];
    const float *frame[] = {environment.frame,sun.detail_frame,sun.close_frame,sun.far_frame,sun.contact_frame};
    float radius[] = {environment.radius,sun.detail_radius,sun.close_radius,
        modern_environment_sun_outer_radius(environment.radius),sun.contact_radius};
    unsigned long serial = xgpu_texture_lookup_serial();
    /* A detail region that just lost its last caster is cleared by the
       normal whole-atlas clear, even when no draws visit that region. */
    unsigned int unchanged = (last_detail & ~sun_detail_in_batch) ? 0 : sun.valid_pose_tiles;
    int i;
    for (i=0; i<5; i++)
    {
        if (last_radius[i] != radius[i] || memcmp(last_frame[i],frame[i],sizeof(last_frame[i])))
            unchanged &= ~(1u << i);
        last_radius[i] = radius[i];
        memcpy(last_frame[i],frame[i],sizeof(last_frame[i]));
    }
    for (i=0; i<draw_count; i++)
    {
        struct sun_caster_pose *pose = &poses[i];
        int detail = draws[i].sun_detail;
        int tiles = POSED_FAR | ((detail & 4) ? 0 : POSED_WIDE) | ((detail & 3) << 1) |
            ((detail & 8) ? POSED_CONTACT : 0);
        int opaque = !draws[i].alpha || (draws[i].opacity_serial && draws[i].opacity_serial == serial);
        size_t bytes = draws[i].nodes * 16 * sizeof(float);
        /* A GL name cannot establish that a cutout's texels are unchanged. */
        if (i >= last_count || !opaque || !pose->opaque || pose->mesh != draws[i].mesh ||
            pose->nodes != draws[i].nodes || memcmp(pose->matrices,draws[i].matrices,bytes))
        {
            unchanged &= ~(tiles | pose->tiles);
            memcpy(pose->matrices,draws[i].matrices,bytes);
        }
        else unchanged &= ~(tiles ^ pose->tiles);
        pose->mesh = draws[i].mesh;
        pose->nodes = draws[i].nodes;
        pose->tiles = tiles;
        pose->opaque = opaque;
    }
    for (; i<last_count; i++) unchanged &= ~poses[i].tiles;
    last_count = draw_count;
    last_detail = sun_detail_in_batch;
    return unchanged;
}

int modern_environment_sun_finish(int complete, const float color[3], float untinted_strength)
{
    int required = SUN_TILE_NEAR | (sun.far_available ? SUN_TILE_FAR : 0) | (sun.static_detail ? SUN_TILE_DETAIL : 0);
    /* The retained pose list only covers the original queue. */
    int single_batch = !sun.partial && draw_count <= SHADOW_DRAWS;
    if (complete && single_batch) sun.retained_tiles = sun_unchanged_object_tiles();
    sun.ready = complete && sun.valid == required && sun_draw_batch();
    sun.retained_tiles = 0;
    /* Validate the first posed draw on each new target. Later draws use the
       same checked framebuffer and program. Polling the GL worker for an
       error every frame serializes unrelated lighting work ahead of this pass. */
    if (sun.ready && !sun.object_checked)
        sun.object_checked = sun.ready = glGetError() == GL_NO_ERROR;
    sun.valid_pose_tiles = single_batch && sun.ready ? POSED_ALL : 0;
    if (sun.detail_covers_near) sun.valid_pose_tiles &= ~POSED_WIDE;
    sun.detail_covers_near = 0;
    if (!sun.ready) sun.object_maps_clear = 0;
    if (!(sun.detail_drawn & 1) && !sun.static_detail) sun.detail[2] = 0.f;
    if (!(sun.detail_drawn & 8)) sun.contact[2] = 0.f;
    if (!(sun.detail_drawn & 2)) sun.close[2] = 0.f;
    sun_detail_caster = 0;
    memcpy(sun.tint,color,sizeof(sun.tint));
    sun.untinted_strength = untinted_strength;
    sun.partial = sun.projecting = drawing = environment_drawing = draw_count = 0;
    glClipControl(GL_UPPER_LEFT,GL_ZERO_TO_ONE);
    xgpu_gl_end_external_pass();
    /* Units 14 and 15 belong exclusively to sunlight through this view. */
    if (sun.ready)
    {
        if (sun.far_available)
        {
            glBindTextures(4,1,&sun.far_bsp); glBindSampler(4,0);
        }
        if (sun.far_available || sun.contact_side) { glBindTextures(5,1,&sun.far_objects); glBindSampler(5,0); }
        glBindTextures(14,1,&sun.static_depth); glBindSampler(14,0);
        glBindTextures(15,1,&sun.object_depth); glBindSampler(15,0);
        /* The last depth snapshot tells us whether to expect an MSAA
           resolve. Start the sun draws before its error check can stall
           the CPU. Single-sample copies normally skip that check. */
        if (environment.sample_count > 1) glFlush();
    }
    return sun.ready;
}

int modern_environment_sun_project(const float camera[16], const float projection[16])
{
    if (drawing || !sun.ready) return 0;
    sun.projecting = drawing = environment_drawing = 1;
    failed = draw_count = 0;
    memcpy(environment.frame,sun.far_available ? sun.far_frame : sun.frame,sizeof(sun.frame));
    environment.radius = modern_environment_sun_outer_radius(sun.radius);
    int ok = modern_environment_end(environment_snapshot(),camera,projection,sun.tint,0);
    sun.projecting = 0;
    return ok;
}

/* Skip the old projection only if its complete receiver volume is inside
   the full-strength sun region. The volume has half-width one and extends
   four radii down its axis, so every corner is within sqrt(18) radii. */
int modern_environment_sun_interior(const float frame[16], float radius)
{
    float limit;
    if (!sun.far_available)
    {
        float dx = frame[12] - sun.eye[0];
        float dy = frame[13] - sun.eye[1];
        float dz = frame[14] - sun.eye[2];
        limit = modern_environment_sun_detail_radius() - 4.25f * radius;
        return limit > 0.f && dx*dx + dy*dy + dz*dz <= limit*limit;
    }
    limit = .60f / sun.region[10] - 4.25f * radius / sun.radius;
    for (int i=0;i<2;i++)
    {
        const float *axis = sun.region + 4*i;
        float distance = axis[3]+axis[0]*frame[12]+axis[1]*frame[13]+axis[2]*frame[14];
        distance += sun.region[12+i];
        if (distance < -limit || distance > limit) return 0;
    }
    return 1;
}

void modern_environment_sun_model(int eligible) { sun.model = sun.ready && eligible; }
void modern_environment_model_clear(void) { environment_model.enabled = sun.model = 0; }
int modern_environment_model_active(void) { return environment_model.enabled || sun.model; }
int modern_environment_model_reuse(void) { environment_model.enabled = environment_model.valid; return environment_model.enabled != 0; }

static int environment_model_resources(void)
{
    int i;
    if (environment_model.size != environment.size)
    {
        glDeleteTextures(2, environment_model.depth);
        glDeleteFramebuffers(2, environment_model.framebuffer);
        memset(environment_model.depth, 0, sizeof(environment_model.depth));
        memset(environment_model.framebuffer, 0, sizeof(environment_model.framebuffer));
        environment_model.size = environment.size;
        environment_model.unavailable = 0;
    }
    if (environment_model.unavailable) return 0;
    for (i = 0; i < 2; i++) if (!environment_model.depth[i])
    {
        glGenTextures(1, &environment_model.depth[i]);
        glActiveTexture(GL_TEXTURE9);
        glBindTexture(GL_TEXTURE_2D, environment_model.depth[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, environment.size, environment.size, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &environment_model.framebuffer[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, environment_model.framebuffer[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, environment_model.depth[i], 0);
        { GLenum none = GL_NONE; glDrawBuffers(1, &none); }
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE || glGetError() != GL_NO_ERROR)
        {
            glDeleteTextures(2, environment_model.depth);
            glDeleteFramebuffers(2, environment_model.framebuffer);
            memset(environment_model.depth, 0, sizeof(environment_model.depth));
            memset(environment_model.framebuffer, 0, sizeof(environment_model.framebuffer));
            environment_model.unavailable = 1;
            xgpu_gl_end_external_pass();
            return 0;
        }
    }
    return 1;
}

int modern_environment_model_begin(const float frames[32], float radius, int soft)
{
    environment_model.enabled = environment_model.valid = 0;
    if (drawing || !xgpu_gl_ready() || environment_model.count >= 32) return 0;
    environment_model.count++;
    if ((!environment.caster || !program || environment.size != 128 * (int)halo_shadow_resolution_scale()) &&
        !environment_resources()) { xgpu_gl_end_external_pass(); return 0; }
    if (!environment_model_resources()) return 0;
    memcpy(environment_model.frames, frames, sizeof(environment_model.frames));
    environment_model.radius = radius;
    environment_model.soft = soft;
    drawing = environment_drawing = 1;
    draw_count = failed = 0;
    return 1;
}

void modern_environment_model_end(int complete, int mask)
{
    int i, success = complete && !failed && draw_count > 0;
    if (!environment_drawing) return;
    for (i = 0; success && i < 2; i++) if (mask & (1 << i))
    {
        memcpy(environment.frame, environment_model.frames + i * 16, sizeof(environment.frame));
        environment.radius = environment_model.radius;
        success = environment_draw_depth(environment_model.framebuffer[i]);
    }
    environment_model.enabled = environment_model.valid = success ? mask : 0;
    glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE);
    xgpu_gl_end_external_pass();
    drawing = environment_drawing = 0;
}
