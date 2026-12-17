/* Three independently projected sources. Static and moving fixture depths are
   kept separate so existing occlusion in the bake is never applied twice. */
/* Keep crop lookup in the fixture loop. Drivers can specialize the flashlight
   call with slot 2 and reject even an unreachable spot_crops[2] access. */
static const char spot_shader[] =
"uniform sampler2DArray spot_maps; uniform mat4 spot_frames[3],spot_camera,spot_projection;\n"
"uniform vec4 spot_colors[3],spot_origins[3],spot_viewport; uniform int spot_mask,spot_flash_slots,spot_reversed;\n"
"#ifdef HARD_MODEL_SHADOWS\n"
"const int spot_soft=0;\n"
"#else\n"
"uniform int spot_soft;\n"
"#endif\n"
"uniform vec4 spot_crops[2];\n"
/* Reversed perspective depth is affine in inverse distance. The difference
   gives 1/blocker - 1/receiver after undoing the projection in spot_frame.
   Cropped moving casters use the same footprint in the original light plane. */
"float spot_depth(int layer,vec2 uv,float depth,vec2 grad,bool combine,bool baked,vec2 projected) {\n"
"    ivec2 size=textureSize(spot_maps,0).xy;\n"
"    vec2 radius=vec2(0);\n"
"    float bias=max(.000001,.0005*depth);\n"
"    if(spot_soft!=0) {\n"
"        vec2 limit=shadow_limit(spot_soft)/vec2(size);\n"
"        float total=0., blockers=0.;\n"
"        for(int i=0;i<shadow_taps(spot_soft);i++) {\n"
"            vec2 sample_uv=uv+limit*shadow_disk(i,spot_soft);\n"
"            ivec2 cell=clamp(ivec2(floor(sample_uv*vec2(size))),ivec2(0),size-1);\n"
"            float z=depth+dot((vec2(cell)+.5)/vec2(size)-uv,grad);\n"
"            float stored=texelFetch(spot_maps,ivec3(cell,layer),0).r;\n"
"            if(combine && !baked) stored=max(stored,texelFetch(spot_maps,ivec3(cell,layer+2),0).r);\n"
"            if(stored>z+bias && stored>0.) { total+=stored-z; blockers+=1.; }\n"
"        }\n"
"        if(blockers>0.) radius=min(projected*(total/blockers),limit);\n"
"    }\n"
"    int taps=radius.x>0. ? shadow_taps(spot_soft) : 1;\n"
"    float blocked=0.;\n"
"    for(int i=0;i<taps;i++) {\n"
"        vec2 pos=(uv+radius*shadow_disk(i,spot_soft))*vec2(size)-.5;\n"
"        ivec2 base=ivec2(floor(pos));\n"
"        vec2 f=fract(pos);\n"
"        for(int j=0;j<4;j++) {\n"
"            ivec2 off=ivec2(j&1,j>>1), cell=clamp(base+off,ivec2(0),size-1);\n"
"            float z=depth+dot((vec2(cell)+.5)/vec2(size)-uv,grad)+bias;\n"
"            float v=texelFetch(spot_maps,ivec3(cell,layer),0).r>z?1.:0.;\n"
"            if(combine && texelFetch(spot_maps,ivec3(cell,layer+2),0).r>z) v=baked?0.:1.;\n"
"            vec2 weight=mix(1.-f,f,vec2(off));\n"
"            blocked+=v*(weight.x*weight.y);\n"
"        }\n"
"    }\n"
"    return blocked/float(taps);\n"
"}\n"
"float spot_blocked(int i,vec4 crop,vec3 p,vec3 normal,bool baked,out float weight){vec4 clip=spot_frames[i]*vec4(p,1);\n"
"vec3 q=clip.xyz/max(clip.w,.00001);vec2 uv=q.xy*.5+.5;\n"
"#ifdef SCENE_RECEIVER\n"
"mat4 rows=transpose(spot_frames[i]);vec3 w=rows[3].xyz;\n"
"vec2 grad=2.*scene_shadow_gradient(normal,rows[0].xyz-q.x*w,rows[1].xyz-q.y*w,rows[2].xyz-q.z*w);\n"
"#else\n"
"vec3 dx=dFdx(vec3(uv,q.z)),dy=dFdy(vec3(uv,q.z));\n"
"float det=dx.x*dy.y-dy.x*dx.y; vec2 grad=abs(det)>1.e-14?vec2(dx.z*dy.y-dy.z*dx.y,dx.x*dy.z-dy.x*dx.z)/det:vec2(0);\n"
"#endif\n"
"weight=0.;if(clip.w<=0.||q.z<=0.||q.z>=1.||dot(q.xy,q.xy)>=1.)return 0.;\n"
"weight=(1.-smoothstep(.3,1.,length(q.xy)))*(1.-smoothstep(.25,1.,distance(p,spot_origins[i].xyz)/spot_colors[i].w));\n"
"%s"
"float emitter=i==2?.012:clamp(sqrt(max(spot_origins[i].w,0.)/3.141593),.025,.25);\n"
"float projection=.5*length(transpose(spot_frames[i])[0].xyz);\n"
"vec2 projected=vec2(emitter*projection*(1./.005-1./max(spot_colors[i].w,.005)));\n"
/* Only cropped fixtures need two filter passes. The flashlight has its
   own layer and an uncropped fixture compares both depths at each tap. */
"bool flash=i==2, combine=!flash && all(equal(crop.zw,vec2(1)));\n"
"int passes=flash || combine ? 1 : 2;\n"
"vec2 object_uv=uv*crop.zw-crop.xy;\n"
"float moving=0., world=0.;\n"
"for(int pass=0;pass<passes;pass++) {\n"
"    bool cropped=passes==2 && pass==0;\n"
"    if(cropped && (any(lessThan(object_uv,vec2(0))) || any(greaterThanEqual(object_uv,vec2(1))))) continue;\n"
"    int layer=flash ? textureSize(spot_maps,0).z-1 : i+2*pass;\n"
"    float blocked=spot_depth(layer,cropped?object_uv:uv,q.z,cropped?grad/crop.zw:grad,\n"
"        combine,baked,cropped?projected*crop.zw:projected);\n"
"    if(pass==0) moving=blocked; else world=blocked;\n"
"}\n"
"return baked?moving*(1.-world):max(moving,world);}\n"
"vec3 fixture_visibility(vec3 p,vec3 n,bool baked){vec3 removed=vec3(0);\n"
"int count=(spot_mask&2)!=0?2:1;\n"
"for(int i=0;i<count;i++){if((spot_mask&(1<<i))==0)continue;\n"
"float weight;float blocked=spot_blocked(i,spot_crops[i],p,n,baked,weight);vec3 l=spot_origins[i].xyz-p;float d2=max(dot(l,l),1.e-12);\n"
"float facing=max(0.,dot(n,l)*inversesqrt(d2));float area=spot_origins[i].w;\n"
"if(area>0.)weight*=area/(area+3.141593*d2);\n"
"removed+=spot_colors[i].rgb*(weight*blocked*facing);}\n"
"return sqrt(max(vec3(.30),1.-removed));}\n"
"float beam_visibility(vec3 p){float w;return 1.-spot_blocked(2,vec4(0),p,vec3(0),false,w);}\n";

void modern_spot_emit(struct xgpu_text *text, int early_coverage)
{
    xgpu_text_append(text,spot_shader,early_coverage ? "if(!model_covered)return 0.;\n" : "");
}
int modern_spot_mask(void) { return spots.mask; }

static void spot_depth_resources(int size, int layers)
{
    if (!spots.depth || spots.size != size || spots.layers != layers)
    {
        if (spots.depth) glDeleteTextures(1,&spots.depth);
        spots.size=size; spots.layers=layers; spots.valid_static=spots.checked_layers=0;
        glGenTextures(1,&spots.depth);
        glActiveTexture(GL_TEXTURE13); glBindTexture(GL_TEXTURE_2D_ARRAY,spots.depth);
        glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_DEPTH_COMPONENT24,size,size,layers,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,NULL);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    }
    if (!spots.fbo) glGenFramebuffers(1,&spots.fbo);
}

int modern_spot_begin(int layer, const float frame[16], int cacheable)
{
    int size = 128 * (int)halo_shadow_resolution_scale();
    int fixture = layer - 2;
    /* A flashlight-only scene needs one layer. Grow on first fixture use. */
    int layers = layer == 4 && spots.layers <= 1 ? 1 : 5;
    if (drawing || !xgpu_gl_ready()) return 0;
    if (cacheable && spots.size == size && fixture >= 0 && fixture < 2 &&
        (spots.valid_static & (1 << fixture)) && !memcmp(frame,spots.static_frames[fixture],64)) return 2;
    if (!environment_resources_for(1)) goto failed_begin;
    spot_depth_resources(size, layers);
    glBindFramebuffer(GL_FRAMEBUFFER,spots.fbo);
    glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,spots.depth,0,layers==1?0:layer);
    if (!(spots.checked_layers & (1<<layer)))
    {
        GLenum none=GL_NONE;
        glDrawBuffers(1,&none); glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE || glGetError()!=GL_NO_ERROR) goto failed_begin;
        spots.checked_layers |= 1<<layer;
    }
    memcpy(environment.frame,frame,sizeof(environment.frame));
    environment.radius=-1.f;
    spots.layer=layer;
    drawing=environment_drawing=spots.rendering=1;
    draw_count=failed=0;
    return 1;
failed_begin:
    xgpu_gl_end_external_pass();
    return 0;
}

/* A fixture or beam can span more parts than a single draw batch.
   Continue writing the same layer until the entire cone has been submitted. */
static int flush_spot_batch(void)
{
    if (!spots.rendering) return 0;
    if (!environment_draw_depth(spots.fbo)) failed=1;
    spots.spot_partial=1;
    draw_count=0;
    return 1;
}

/* Only the moving depth layer is fitted. The BSP map stays in its original
   light frame, including geometry outside the current caster footprint. */
void modern_spot_fit_objects(float crop[4])
{
    static const float origin[3]={0};
    float low[2]={1,1}, high[2]={0,0};
    float *frame=environment.frame;
    if (spots.spot_partial) return;
    for (int i=0;i<draw_count;i++)
    {
        float lo[3],hi[3], projected_lo[3],projected_hi[3];
        if (!posed_mesh_bounds(&meshes[draws[i].mesh],draws[i].matrices,draws[i].nodes,
            origin,lo,hi)) return;
        for (int k=0;k<3;k++)
        {
            int row=k==2 ? 3 : k;
            float a=frame[12+row], b=a;
            for (int axis=0;axis<3;axis++)
            {
                float x=frame[axis*4+row]*lo[axis], y=frame[axis*4+row]*hi[axis];
                a+=fminf(x,y); b+=fmaxf(x,y);
            }
            projected_lo[k]=a; projected_hi[k]=b;
        }
        float near=projected_lo[2],far=projected_hi[2];
        if (far<=0.f || projected_lo[0]>far || projected_hi[0]<-far ||
            projected_lo[1]>far || projected_hi[1]<-far) continue;
        if (near<=.005f) return;
        for (int k=0;k<2;k++)
        {
            float a=projected_lo[k],b=projected_hi[k];
            low[k]=fminf(low[k],.5f+.5f*a/(a<0 ? near : far));
            high[k]=fmaxf(high[k],.5f+.5f*b/(b>0 ? near : far));
        }
    }
    for (int k=0;k<2;k++)
    {
        float a=fmaxf(0,low[k]), b=fminf(1,high[k]);
        if (a>b) return;
        float zoom=8.f;
        while (zoom>1.f && (b-a)*zoom>.875f) zoom*=.5f;
        /* Snap to a sixteenth of a tile. At every supported resolution this
           shifts the map by whole texels and leaves room for the Soft taps. */
        float offset=floorf(((a+b)*.5f*zoom-.5f)*16.f+.5f)/16.f;
        crop[k]=fmaxf(0,fminf(zoom-1.f,offset)); crop[k+2]=zoom;
        for (int j=0;j<4;j++)
            frame[j*4+k]=zoom*frame[j*4+k]+(zoom-1.f-2.f*crop[k])*frame[j*4+3];
    }
}

int modern_spot_end(int complete)
{
    int ok=complete && environment_draw_depth(spots.fbo);
    if (spots.layer==2 || spots.layer==3)
    {
        int slot=spots.layer-2, opaque=ok && !spots.spot_partial;
        for (int i=0;opaque && i<draw_count;i++) if (draws[i].alpha) opaque=0;
        spots.valid_static &= ~(1<<slot);
        if (opaque)
        {
            spots.valid_static |= 1<<slot;
            memcpy(spots.static_frames[slot],environment.frame,sizeof(environment.frame));
        }
    }
    spots.spot_partial=0;
    drawing=environment_drawing=spots.rendering=0;
    draw_count=0;
    glClipControl(GL_UPPER_LEFT,GL_ZERO_TO_ONE);
    xgpu_gl_end_external_pass();
    return ok;
}

void modern_spot_publish(int slot, const float frame[16], const float origin[3], float emitting_area, const float color[4], const float crop[4], int soft)
{
    if (crop) memcpy(spots.crops[slot],crop,4*sizeof(float));
    memcpy(spots.frames[slot],frame,sizeof(spots.frames[slot]));
    memcpy(spots.origins[slot],origin,3*sizeof(float));
    spots.origins[slot][3]=emitting_area;
    memcpy(spots.colors[slot],color,sizeof(spots.colors[slot]));
    spots.mask |= 1<<slot;
    spots.soft=soft;
}

void modern_spot_camera(const float camera[16],const float projection[16])
{
    int size[2]; GLuint fbo,depth; GLenum format;
    if (!xgpu_gl_scene_target(&fbo,size,&format,&depth,environment.viewport,environment.pixel_center))
        spots.mask &= 4; /* Only the baked fixtures need scene depth. */
    memcpy(spots.camera,camera,sizeof(spots.camera));
    memcpy(spots.projection,projection,sizeof(spots.projection));
    xgpu_gl_end_external_pass();
}

static void spot_locations(GLuint program, struct modern_shadow_uniforms *u)
{
    u->spot_window=0;
    u->last_flash_slots=-1;
    u->spot_mask=glGetUniformLocation(program,"spot_mask");
    u->spot_crops=glGetUniformLocation(program,"spot_crops");
    u->spot_frames=glGetUniformLocation(program,"spot_frames");
    u->spot_origins=glGetUniformLocation(program,"spot_origins");
    u->spot_colors=glGetUniformLocation(program,"spot_colors");
    u->spot_camera=glGetUniformLocation(program,"spot_camera");
    u->spot_projection=glGetUniformLocation(program,"spot_projection");
    u->spot_viewport=glGetUniformLocation(program,"spot_viewport");
    u->spot_soft=glGetUniformLocation(program,"spot_soft");
    u->spot_reversed=glGetUniformLocation(program,"spot_reversed");
    u->spot_flash_slots=glGetUniformLocation(program,"spot_flash_slots");
    glUniform1i(glGetUniformLocation(program,"spot_maps"),13);
}

static void spot_bind(struct modern_shadow_uniforms *u)
{
    float v[4];
    if (u->spot_frames < 0) return;
    /* The two stock point-light bindings can change between models.
       Projector transforms, viewport and maps belong to this render window. */
    if (u->spot_flash_slots>=0)
    {
        int mask=modern_spot_flash_slot(0) | (modern_spot_flash_slot(1)<<1);
        if (u->last_flash_slots!=mask) glUniform1i(u->spot_flash_slots,mask);
        u->last_flash_slots=mask;
    }
    if (u->spot_window==spot_window) return;
    u->spot_window=spot_window;
    /* A model can reuse the same receiver in a view with no projectors.
       Clear the previous mask before skipping the array and transforms. */
    glUniform1i(u->spot_mask,spots.mask);
    if (!spots.mask) return;
    /* Unit 13 is reserved for the projector array throughout the view. */
    glBindTextures(13,1,&spots.depth); glBindSampler(13,0);
    for (int i=0;i<4;i++) v[i]=(float)environment.viewport[i];
    v[0]+=environment.pixel_center[0]; v[1]+=environment.pixel_center[1];
    glUniform4fv(u->spot_crops,2,&spots.crops[0][0]);
    glUniformMatrix4fv(u->spot_frames,3,GL_FALSE,&spots.frames[0][0]);
    glUniform4fv(u->spot_origins,3,&spots.origins[0][0]);
    glUniform4fv(u->spot_colors,3,&spots.colors[0][0]);
    glUniformMatrix4fv(u->spot_camera,1,GL_FALSE,spots.camera);
    glUniformMatrix4fv(u->spot_projection,1,GL_FALSE,spots.projection);
    glUniform4fv(u->spot_viewport,1,v);
    glUniform1i(u->spot_reversed,xgpu_reversed_depth);
    glUniform1i(u->spot_soft,spots.soft);
}

static struct modern_shadow_uniforms spot_receiver_uniforms;
static int spot_receiver_prepare(void)
{
    if (!spots.receiver)
    {
        char frag[sizeof(spot_shader)+sizeof(shadow_filter)+sizeof(scene_receiver)+512];
        int prefix = snprintf(frag,sizeof(frag),"#version 330 core\n%s%s",scene_receiver,shadow_filter);
        snprintf(frag+prefix,sizeof(frag)-prefix,spot_shader,"");
        strcat(frag,"uniform sampler2D scene;out vec4 color;void main(){float d=texelFetch(scene,ivec2(gl_FragCoord.xy),0).r;"
            "vec3 n; vec3 p=scene_position(scene,d,spot_camera,spot_projection,spot_viewport,spot_reversed,n);color=vec4(fixture_visibility(p,n,true),1);}");
        spots.receiver=environment_program("#version 330 core\nvoid main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.-1.,0,1);}",frag);
        if (!spots.receiver) return 0;
        glUseProgram(spots.receiver); spot_locations(spots.receiver,&spot_receiver_uniforms);
        glUniform1i(glGetUniformLocation(spots.receiver,"scene"),10);
    }
    return 1;
}

void modern_spot_bsp(void)
{
    if (!(spots.mask&3) || !spot_receiver_prepare()) return;
    if (environment_snapshot())
    {
        glBindFramebuffer(GL_FRAMEBUFFER,environment.destination); glClipControl(GL_UPPER_LEFT,GL_ZERO_TO_ONE);
        glViewport(environment.viewport[0],environment.viewport[1],environment.viewport[2],environment.viewport[3]);
        glDisable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDepthMask(GL_FALSE);
        glEnable(GL_STENCIL_TEST); glStencilFunc(GL_EQUAL,128,129); glStencilMask(0); glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
        glEnable(GL_BLEND); glBlendEquation(GL_FUNC_ADD); glBlendFunc(GL_ZERO,GL_SRC_COLOR);
        glUseProgram(spots.receiver); glBindTextures(10,1,&environment.scene_depth); glBindSampler(10,0);
        spot_bind(&spot_receiver_uniforms); glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES,0,3);
    }
    xgpu_gl_end_external_pass();
}
