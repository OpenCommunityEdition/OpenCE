/* Localized baked emitters and the submitted flashlight have separate
   ownership from both the directional sun and the eight dynamic lights. */
#include "devices/devices.h"
#include "devices/device_light_fixtures.h"
#include "shader_emission.h"

#include "interface/first_person_weapons.h"
#include "physics/collisions.h"

/* Stock pulls the first-person projector back half a unit along the sight
   line. A shadow cast from behind the eye disappears behind its caster.
   Use the weapon's rendered mount and keep the authored beam direction. */
void modern_flashlight_mount(long wearer, struct rasterizer_light_submit_parameters *light)
{
    struct object_marker mount;
    struct collision_result hit;
    real_vector3d offset;
    real_point3d origin;
    long weapon;
    if (!setting() || render.local_player_index == NONE ||
        player_control_get_unit_index(render.local_player_index) != wearer ||
        !lighting_fixture_shadows_enabled() || !game_engine_allow_dynamic_lighting()) return;
    point_from_line3d(&light->position,&light->forward,.5f,&origin);
    if (distance_squared3d(&origin,&render.camera.position) < .0025f)
    {
        short slot = unit_get(wearer)->unit.current_weapon_index;
        if (slot >= 0 && slot < MAXIMUM_WEAPONS_PER_UNIT)
        {
            weapon = unit_inventory_get_weapon(wearer,slot);
            if (weapon != NONE && first_person_weapon_get_marker_by_name_render(weapon,"primary trigger",&mount,1)>0)
                origin = mount.matrix.position;
        }
    }
    vector_from_points3d(&render.camera.position,&origin,&offset);
    if (collision_test_vector(FLAG(_collision_test_structure_bit)|FLAG(_collision_test_front_facing_surfaces_bit),
        &render.camera.position,&offset,wearer,&hit))
        point_from_line3d(&render.camera.position,&offset,MAX(0.f,hit.t-.01f),&origin);
    light->position=origin;
}

struct spot_source
{
    real_point3d origin;
    real_vector3d axis, up;
    float range, angle, color[4], distance, emitting_area;
    int placed, priority;
};
struct spot_definition
{
    long flags;
    real radius, modifier[2], falloff, cutoff, flare_radius, cos_inner, cos_outer, specular_scale, sin_outer;
    byte reserved[8];
    long interpolation;
    real_argb_color low, high;
    byte reserved58[0x7c];
    real baked_intensity;
    real_rgb_color baked_color;
};
typedef char spot_color_offset[offsetof(struct spot_definition,low)==0x38 ? 1 : -1];
typedef char spot_intensity_offset[offsetof(struct spot_definition,baked_intensity)==0xd4 ? 1 : -1];

enum { spot_dynamic = 1 << 0, spot_first_person_flashlight = 1 << 4 };

/* The camera beam is positioned after cluster visibility collects light markers.
   Include its live attachment even when its third-person marker was culled. */
short modern_flashlight_include(short view, long *lights, short count, short capacity)
{
    if (!setting() || view == NONE || !lighting_fixture_shadows_enabled() || capacity <= 0)
        return count;
    long wearer = player_control_get_unit_index(view);
    struct unit_datum *unit = wearer == NONE ? NULL : unit_get(wearer);
    if (!unit || unit->unit.integrated_light_power <= 0.f) return count;
    const struct tag_block *attachments = &object_definition_get(unit->definition_index)->object.attachments;
    for (int i = 0; i < MIN(attachments->count, MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT); i++)
    {
        if (unit->object.attachment_types[i] != _object_attachment_type_light) continue;
        long handle = unit->object.attachment_indices[i];
        if (handle == NONE || light_port_emitter_object(handle) != wearer) continue;
        const struct object_attachment_definition *a = TAG_BLOCK_GET_ELEMENT(attachments,i,struct object_attachment_definition);
        if (a->type.index == NONE || a->type.group_tag != LIGHT_DEFINITION_TAG) continue;
        const struct spot_definition *d = tag_get(LIGHT_DEFINITION_TAG,a->type.index);
        if (!(d->flags & spot_first_person_flashlight)) continue;
        int pos = 0;
        while (pos < count && lights[pos] != handle) pos++;
        if (pos == count && count < capacity) count++;
        if (pos == capacity) pos--;
        memmove(lights+1, lights, pos*sizeof(*lights));
        lights[0] = handle;
        break;
    }
    return count;
}

static void spot_frame(const struct spot_source *s,float frame[16])
{
    real_vector3d x,y;
    float near=.005f, far=s->range, scale=1.f/tanf(s->angle);
    /* The submitted flashlight supplies a continuous roll reference. */
    cross_product3d(&s->axis,&s->up,&x);
    if (normalize3d(&x)==0.f)
    {
        perpendicular3d(&s->axis,&x);
        normalize3d(&x);
    }
    cross_product3d(&s->axis,&x,&y);
    memset(frame+12,0,4*sizeof(float));
    frame[14]=near*far/(far-near);
    for (int j=0;j<3;j++)
    {
        frame[4*j]=scale*x.n[j];
        frame[4*j+1]=scale*y.n[j];
        frame[4*j+2]=-s->axis.n[j]*near/(far-near);
        frame[4*j+3]=s->axis.n[j];
        for (int i=0;i<4;i++) frame[12+i]-=s->origin.n[j]*frame[4*j+i];
    }
}

/* Source selection and map drawing use the same interpolated family bounds.
   They live for one render view and are collected only if a fixture needs them. */
struct fixture_family
{
    long object;
    real_point3d center;
    real radius;
};
static struct fixture_family fixture_families[MAXIMUM_OBJECTS_PER_MAP];
static int fixture_family_count, expanded_fixtures;

static int collect_fixture_families(void)
{
    struct object_iterator it;
    struct object_datum *object;
    int count=0;
    object_iterator_new(&it,_object_mask_all,0);
    while ((object=object_iterator_next(&it))!=NULL)
    {
        int remaining=128;
        int parent=object->object.first_child_object_index!=NONE;
        int invisible=TEST_FLAG(object->object.flags,_object_invisible_bit);
        if (object->object.parent_object_index!=NONE ||
            (invisible && (!expanded_fixtures || !parent))) continue;
        if (!parent && object_definition_get(object->definition_index)->object.model.index==NONE) continue;
        struct fixture_family *family=&fixture_families[count];
        object_get_render_bounding_sphere(it.index,&family->center,&family->radius);
        render_interpolation_object_point(it.index,&family->center);
        if (parent && !environmental_family_bounds(it.index,&family->center,&family->radius,&remaining))
        {
            if (!expanded_fixtures) return 0;
            continue;
        }
        family->object=it.index;
        count++;
    }
    return count;
}

static int fixture_casters(const struct spot_source *s,long *families)
{
    int count=0;
    float cone_cos=cosf(s->angle),cone_sin=sinf(s->angle);
    if (fixture_family_count==NONE) fixture_family_count=collect_fixture_families();
    for (int i=0;i<fixture_family_count;i++)
    {
        const struct fixture_family *f=&fixture_families[i];
        float radius=f->radius;
        if (distance_squared3d(&f->center,&s->origin)>(s->range+radius)*(s->range+radius)) continue;
        real_vector3d delta;
        vector_from_points3d(&s->origin,&f->center,&delta);
        float along=dot_product3d(&s->axis,&delta);
        float lateral=sqrtf(MAX(0.f,dot_product3d(&delta,&delta)-along*along));
        if (along < -radius || along > s->range+radius || lateral*cone_cos-along*cone_sin>radius) continue;
        if (!families) return 1;
        families[count++]=f->object;
    }
    return count;
}

static void admit_fixture(struct spot_source chosen[2], struct spot_source s)
{
    real_point3d end;
    s.distance=distance_squared3d(&render.camera.position,&s.origin);
    s.priority=s.placed && s.distance<=4.f*s.range*s.range;
    if (chosen[1].range && (chosen[1].priority>s.priority ||
        (chosen[1].priority==s.priority && chosen[1].distance<=s.distance))) return;
    float base=s.range*tanf(s.angle);
    point_from_line3d(&s.origin,&s.axis,s.range,&end);
    for (int plane=0;plane<6;plane++)
    {
        const real_plane3d *p=&render.frustum.world_planes[plane];
        float axial=dot_product3d(&p->n,&s.axis);
        float width=base*sqrtf(MAX(0.f,1.f-axial*axial));
        if (plane3d_distance_to_point(p,&s.origin)>0 && plane3d_distance_to_point(p,&end)>width) return;
    }
    /* An authored fixture near this view takes precedence over inferred
       radiosity patches. A distant fixture cannot monopolize a room's slots. */
    for (int i=0;i<2;i++)
    {
        if (chosen[i].range && distance_squared3d(&chosen[i].origin,&s.origin)<.015625f) return;
        if (chosen[i].range && (chosen[i].priority>s.priority ||
            (chosen[i].priority==s.priority && chosen[i].distance<=s.distance))) continue;
        /* A nearer decorative patch with no casters must not displace a
           light that can shadow something in view. */
        if (expanded_fixtures && !fixture_casters(&s,NULL)) return;
        if (!i) chosen[1]=chosen[0];
        chosen[i]=s;
        return;
    }
}

/* Discover connected emitting faces at BSP preparation. Bound each adjacency
   search while admitting patches throughout the BSP, including large materials. */
enum { PATCH_TRIANGLES=64, PATCH_SPLIT_DEPTH=6, LEGACY_PATCH_LIMIT=256 };
/* Half of the maximum patch light range, in world units. */
#define PATCH_SPAN 4.f

static void append_patch(const struct spot_source *s)
{
    if (patch_count == patch_capacity)
    {
        int capacity;
        struct spot_source *grown;
        if ((size_t)patch_capacity > SIZE_MAX / (2 * sizeof(*patches))) return;
        capacity = MAX(32, 2 * patch_capacity);
        grown = realloc(patches, capacity * sizeof(*patches));
        if (!grown) return;
        patches = grown;
        patch_capacity = capacity;
    }
    patches[patch_count++] = *s;
}

static void store_patch(real_point3d center, real_vector3d axis, real area, real power, const real_rgb_color *emission)
{
    struct spot_source s={0};
    s.axis=axis;
    point_from_line3d(&center,&axis,.01f,&s.origin);
    s.angle=1.20f;
    s.emitting_area=area;
    s.range=PIN(sqrtf(power*area),.25f,8.f);
    for (int k=0;k<3;k++) s.color[k]=.4f*emission->n[k];
    s.color[3]=s.range;
    append_patch(&s);
}

/* Bisect the longest edge. Both centers stay on the authored face and the
   children share its area. Bound the work even for enormous map surfaces. */
static void split_patch(const real_point3d v[3], real_vector3d axis, real area,
    real power, const real_rgb_color *emission, int depth)
{
    int edge=0;
    real length=0.f;
    real_point3d point;
    for (int i=0;i<3;i++)
    {
        float d=distance_squared3d(&v[i],&v[(i+1)%3]);
        if (d>length) { length=d; edge=i; }
    }
    if (length>PATCH_SPAN*PATCH_SPAN && depth<PATCH_SPLIT_DEPTH)
    {
        int end=(edge+1)%3;
        real_point3d child[3]={v[0],v[1],v[2]};
        for (int k=0;k<3;k++) point.n[k]=.5f*(v[edge].n[k]+v[end].n[k]);
        child[end]=point;
        split_patch(child,axis,area*.5f,power,emission,depth+1);
        child[end]=v[end];
        child[edge]=point;
        split_patch(child,axis,area*.5f,power,emission,depth+1);
        return;
    }
    for (int k=0;k<3;k++) point.n[k]=(v[0].n[k]+v[1].n[k]+v[2].n[k])/3.f;
    store_patch(point,axis,area,power,emission);
}

static int patch_connected(const real_point3d a[3],const real_point3d b[3])
{
    int shared=0;
    for (int i=0;i<3;i++)
        for (int j=0;j<3;j++)
            if (distance_squared3d(&a[i],&b[j])<1.e-10f) { shared++; break; }
    return shared>=2;
}

static int patch_triangle(const struct structure_material *m,const BYTE *vertices,int stride,
    const struct structure_surface *surface,real_point3d triangle[3],real_vector3d *normal_sum)
{
    int j;
    *normal_sum=*global_zero_vector3d;
    for (j=0;j<3;j++)
    {
        int v=surface->vertex_indices[j];
        if (v>=m->vertices.count) return 0;
        BYTE const *vertex=vertices+v*stride;
        memcpy(&triangle[j],vertex,sizeof(real_point3d));
        real_vector3d normal;
        if (m->vertices.type==_rasterizer_vertex_type_environment_compressed)
        {
            unsigned long packed;
            memcpy(&packed,vertex+12,sizeof(packed));
            normal=uncompress_int32_to_real_vector3d(packed);
        }
        else memcpy(&normal,vertex+12,sizeof(normal));
        add_vectors3d(normal_sum,&normal,normal_sum);
    }
    return 1;
}

static void material_patch_batch(const struct structure_material *m, const BYTE *vertices,
    int stride, int first, int count, real power, const real_rgb_color *emission)
{
    real_point3d triangles[PATCH_TRIANGLES][3];
    int groups[PATCH_TRIANGLES];
    float areas[PATCH_TRIANGLES];
    real_point3d minimum[PATCH_TRIANGLES],maximum[PATCH_TRIANGLES];
    real_vector3d normals[PATCH_TRIANGLES];
    struct structure_surface const *surfaces=(const struct structure_surface *)cached_bsp->surfaces.address+first;
    int i, j;
    for (i=0;i<count;i++)
    {
        groups[i]=i;
        if (!patch_triangle(m,vertices,stride,&surfaces[i],triangles[i],&normals[i])) return;
        {
            real_vector3d a,b,n;
            vector_from_points3d(&triangles[i][0],&triangles[i][1],&a);
            vector_from_points3d(&triangles[i][0],&triangles[i][2],&b);
            cross_product3d(&a,&b,&n);
            if (dot_product3d(&n,&normals[i])<0) scale_vector3d(&n,-1.f,&n);
            areas[i]=normalize3d(&n);
            normals[i]=n;
            for (int k=0;k<3;k++)
            {
                minimum[i].n[k]=MIN(triangles[i][0].n[k],MIN(triangles[i][1].n[k],triangles[i][2].n[k]));
                maximum[i].n[k]=MAX(triangles[i][0].n[k],MAX(triangles[i][1].n[k],triangles[i][2].n[k]));
            }
            if (!(areas[i]>.00001f)) groups[i]=NONE;
            else if (distance_squared3d(&minimum[i],&maximum[i])>PATCH_SPAN*PATCH_SPAN)
            {
                split_patch(triangles[i],n,.5f*areas[i],power,emission,0);
                groups[i]=NONE;
            }
        }
    }
    for (i=0;i<count;i++)
        for (j=0;j<i;j++)
            if (groups[i]!=NONE && groups[j]!=NONE && groups[i]!=groups[j] && dot_product3d(&normals[groups[i]],&normals[groups[j]])>.999f &&
                patch_connected(triangles[i],triangles[j]))
            {
                int from=groups[i],to=groups[j];
                real_point3d low,high;
                for (int k=0;k<3;k++)
                {
                    low.n[k]=MIN(minimum[from].n[k],minimum[to].n[k]);
                    high.n[k]=MAX(maximum[from].n[k],maximum[to].n[k]);
                }
                if (distance_squared3d(&low,&high)>PATCH_SPAN*PATCH_SPAN) continue;
                minimum[to]=low;
                maximum[to]=high;
                for (int face=0;face<=i;face++) if (groups[face]==from) groups[face]=to;
            }
    for (i=0;i<count;i++)
    {
        if (groups[i]!=i) continue;
        real_vector3d axis={0};
        real_point3d center={0};
        float total=0;
        for (j=0;j<count;j++)
        {
            float area=areas[j];
            if (groups[j]!=i) continue;
            total+=area;
            for (int k=0;k<3;k++)
            {
                axis.n[k]+=area*normals[j].n[k];
                center.n[k]+=area*(triangles[j][0].n[k]+triangles[j][1].n[k]+triangles[j][2].n[k])/3.f;
            }
        }
        if (!(total>.00001f) || normalize3d(&axis)<=0.f) continue;
        for (int k=0;k<3;k++) center.n[k]/=total;
        store_patch(center,axis,total*.5f,power,emission);
    }
}

static void material_patches(const struct structure_material *m)
{
    BYTE *vertices=NULL;
    const struct shader_radiosity_properties *r;
    real_rgb_color emission;
    int stride, offset;
    if (m->shader.index==NONE || m->surface_count<=0 || !m->vertices.hardware_format ||
        m->first_surface_index<0 || m->first_surface_index>cached_bsp->surfaces.count-m->surface_count ||
        m->vertices.count<=0 || m->vertices.count>65535) return;
    r=&shader_definition_get(m->shader.index)->base.radiosity;
    if (!shader_emission(r,&emission)) return;
    if (m->vertices.type!=_rasterizer_vertex_type_environment_compressed &&
        m->vertices.type!=_rasterizer_vertex_type_environment_uncompressed) return;
    stride=rasterizer_geometry_get_vertex_size(m->vertices.type);
    if (stride<sizeof(real_point3d)+sizeof(real_vector3d)) return;
    IDirect3DVertexBuffer8_Lock(m->vertices.hardware_format,0,m->vertices.count*stride,&vertices,D3DLOCK_READONLY);
    if (!vertices) return;
    for (offset=0;offset<m->surface_count;offset+=PATCH_TRIANGLES)
        material_patch_batch(m,vertices,stride,m->first_surface_index+offset,MIN(PATCH_TRIANGLES,m->surface_count-offset),r->power,&emission);
    IDirect3DVertexBuffer8_Unlock(m->vertices.hardware_format);
}

/* Original Fixture Shadows. Connected faces share a projector
   only when they form one plane, within the original 64-face material limit. */
static void legacy_material_patches(const struct structure_material *m)
{
    const struct shader_radiosity_properties *r;
    if (m->shader.index==NONE || m->surface_count<=0 || m->surface_count>PATCH_TRIANGLES ||
        !m->vertices.hardware_format || m->first_surface_index<0 ||
        m->first_surface_index>cached_bsp->surfaces.count-m->surface_count) return;
    r=&shader_definition_get(m->shader.index)->base.radiosity;
    if (!(r->power>0.f)) return;
    if (m->vertices.type!=_rasterizer_vertex_type_environment_compressed &&
        m->vertices.type!=_rasterizer_vertex_type_environment_uncompressed) return;
    int stride=rasterizer_geometry_get_vertex_size(m->vertices.type);
    if (stride<(int)(sizeof(real_point3d)+sizeof(real_vector3d)) || m->vertices.count<=0 || m->vertices.count>65535) return;
    BYTE *vertices=NULL;
    real_point3d triangles[PATCH_TRIANGLES][3];
    int groups[PATCH_TRIANGLES];
    real_vector3d normals[PATCH_TRIANGLES];
    struct structure_surface const *surfaces=(const struct structure_surface *)cached_bsp->surfaces.address+m->first_surface_index;
    IDirect3DVertexBuffer8_Lock(m->vertices.hardware_format,0,m->vertices.count*stride,&vertices,D3DLOCK_READONLY);
    if (!vertices) return;
    int ok=1, i, j;
    for (i=0;i<m->surface_count && ok;i++)
    {
        groups[i]=i;
        ok=patch_triangle(m,vertices,stride,&surfaces[i],triangles[i],&normals[i]);
    }
    IDirect3DVertexBuffer8_Unlock(m->vertices.hardware_format);
    if (!ok) return;
    for (i=0;i<m->surface_count;i++)
        for (j=0;j<i;j++)
            if (groups[i]!=groups[j] && patch_connected(triangles[i],triangles[j]))
            {
                int from=groups[i],to=groups[j];
                for (int k=0;k<=i;k++) if (groups[k]==from) groups[k]=to;
            }
    for (i=0;i<m->surface_count && patch_count<LEGACY_PATCH_LIMIT;i++)
    {
        if (groups[i]!=i) continue;
        struct spot_source s={0};
        float total=0;
        for (j=0;j<m->surface_count;j++)
        {
            real_vector3d a,b,n;
            if (groups[j]!=i) continue;
            vector_from_points3d(&triangles[j][0],&triangles[j][1],&a);
            vector_from_points3d(&triangles[j][0],&triangles[j][2],&b);
            cross_product3d(&a,&b,&n);
            if (dot_product3d(&n,&normals[j])<0) scale_vector3d(&n,-1.f,&n);
            float area=magnitude3d(&n);
            total+=area;
            for (int k=0;k<3;k++)
            {
                s.axis.n[k]+=n.n[k];
                s.origin.n[k]+=area*(triangles[j][0].n[k]+triangles[j][1].n[k]+triangles[j][2].n[k])/3.f;
            }
        }
        if (!(total>.00001f) || normalize3d(&s.axis)<.999f*total) continue;
        for (int k=0;k<3;k++)
        {
            s.origin.n[k]/=total;
            s.color[k]=.4f*PIN(r->color_of_emitted_light.n[k],0.f,1.f);
        }
        point_from_line3d(&s.origin,&s.axis,.01f,&s.origin);
        s.angle=1.20f;
        s.range=PIN(sqrtf(r->power*total*.5f),.25f,8.f);
        s.color[3]=s.range;
        append_patch(&s);
    }
}

static void prepare_fixture_patches(void)
{
    int lm, m;
    int expanded;
    if (patches_ready) return;
    expanded=lighting_config_boolean("display.emissive_shader_shadows");
    patch_count=0;
    for (lm=0;lm<cached_bsp->lightmaps.count;lm++)
    {
        const struct structure_lightmap *l=TAG_BLOCK_GET_ELEMENT(&cached_bsp->lightmaps,lm,struct structure_lightmap);
        for (m=0;m<l->materials.count;m++)
        {
            const struct structure_material *material=TAG_BLOCK_GET_ELEMENT(&l->materials,m,struct structure_material);
            if (expanded) material_patches(material);
            else if (patch_count<LEGACY_PATCH_LIMIT) legacy_material_patches(material);
        }
    }
    patches_ready=1;
}

static void admit_patches(struct spot_source chosen[2])
{
    prepare_fixture_patches();
    for (int i=0;i<patch_count;i++) admit_fixture(chosen,patches[i]);
}

static void find_fixtures(struct spot_source chosen[2])
{
    struct object_iterator it;
    struct object_datum *object;
    /* Fixed map geometry can contribute to the BSP bake. Held items and
       transient projectiles also carry radiosity values in retail tags. */
    object_iterator_new(&it,_object_mask_device | _object_mask_scenery |
        _object_mask_sound_scenery | _object_mask_placeholder,0);
    while ((object=object_iterator_next(&it))!=NULL)
    {
        struct tag_block const *attachments=&object_definition_get(object->definition_index)->object.attachments;
        for (int j=0;j<MIN(attachments->count,MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT);j++)
        {
            struct object_attachment_definition const *a=TAG_BLOCK_GET_ELEMENT(attachments,j,struct object_attachment_definition);
            if (a->type.index==NONE || a->type.group_tag!=LIGHT_DEFINITION_TAG) continue;
            const struct spot_definition *d=tag_get(LIGHT_DEFINITION_TAG,a->type.index);
            struct object_marker marker;
            const struct light_fixture_datum *fixture = object->object.type == _object_type_light_fixture ?
                (const struct light_fixture_datum *)object : NULL;
            if (d->flags & (spot_dynamic | spot_first_person_flashlight)) continue;
            if (!fixture && !(d->baked_intensity > 0.f)) continue;
            struct spot_source s={0};
            s.placed=object->object.location.cluster_index!=NONE && render_location_visible(&object->object.location);
            if (a->marker_name[0])
            {
                if (object_definition_get(object->definition_index)->object.model.index==NONE ||
                    object_get_marker_by_name(it.index,a->marker_name,&marker,1)<=0) continue;
            }
            else object_get_world_matrix(it.index,&marker.matrix);
            s.origin=marker.matrix.position; s.axis=marker.matrix.forward;
            if (normalize3d(&s.axis)<=0.f) continue;
            /* Legacy omni fixture tags describe a short runtime gel radius.
               Bound the baked footprint around the authored attachment axis. */
            s.range=PIN(d->radius*4.f,.25f,12.f);
            s.angle=d->cutoff>0 && d->cutoff<1.5f?d->cutoff:1.05f;
            const float *rgb=fixture ? &d->high.red : d->baked_color.n;
            float strength=fixture ? 1.f : d->baked_intensity;
            if (fixture && fixture->light_fixture.intensity>0.f)
            {
                strength=fixture->light_fixture.intensity;
                rgb=fixture->light_fixture.color.n;
                if (fixture->light_fixture.cutoff_angle>.02f && fixture->light_fixture.cutoff_angle<1.5f)
                    s.angle=fixture->light_fixture.cutoff_angle;
            }
            for (int k=0;k<3;k++) s.color[k]=.45f*PIN(rgb[k]*strength,0.f,1.f);
            if (!(MAX(s.color[0],MAX(s.color[1],s.color[2]))>0.f)) continue;
            s.color[3]=s.range;
            admit_fixture(chosen,s);
        }
    }
}

/* Resolve the submitted beam's owner per view. Other lights still see its wearer. */
static int flashlight_object_casters(real_point3d const *origin, real radius, long emitter)
{
    const long owners[2] = {NONE, NONE};
    struct object_datum *object = object_try_and_get(emitter);
    long wearer = emitter, held_emitter = NONE;
    if (object && object->object.type == _object_type_weapon)
    {
        wearer = object->object.parent_object_index;
        object = object_try_and_get(wearer);
        if (object && object->object.type == _object_type_biped) held_emitter = emitter;
    }
    if (!object || object->object.type != _object_type_biped) wearer = NONE;
    else if (held_emitter == NONE)
    {
        short slot = unit_get(wearer)->unit.current_weapon_index;
        if (slot >= 0 && slot < MAXIMUM_WEAPONS_PER_UNIT)
        {
            long weapon = unit_inventory_get_weapon(wearer, slot);
            object = object_try_and_get(weapon);
            if (object && object->object.parent_object_index == wearer)
                held_emitter = weapon;
        }
    }
    return object_casters(origin, radius, owners, NONE, wearer, held_emitter);
}

static void prepare_spots(int filter)
{
    float frame[16];
    if (!lighting_fixture_shadows_enabled() || !game_engine_allow_dynamic_lighting() ||
        !rasterizer_debug_options.draw_environment_shadows) return;
    {
        struct spot_source chosen[2]={0};
        fixture_family_count=NONE;
        expanded_fixtures=lighting_config_boolean("display.emissive_shader_shadows");
        find_fixtures(chosen);
        admit_patches(chosen);
        for (int i=0;i<2;i++)
        {
            struct spot_source *s=&chosen[i];
            if (!s->range) continue;
            long families[MAXIMUM_OBJECTS_PER_MAP];
            float crop[4]={0.f,0.f,1.f,1.f};
            spot_frame(s,frame);
            int count=fixture_casters(s,families);
            if (!count) continue;
            int begin=modern_spot_begin(i+2,frame,1);
            if (!begin || (begin==1 && !modern_spot_end(world_casters(cached_bsp,&s->origin,s->range)))) continue;
            if (!modern_spot_begin(i,frame,0)) continue;
            int ok=1;
            for (int j=0;ok && j<count;j++)
            {
                int remaining=128;
                ok=environmental_casters(families[j],&remaining,NONE);
            }
            if (ok && s->emitting_area>0.f) modern_spot_fit_objects(crop);
            if (modern_spot_end(ok)) modern_spot_publish(i,frame,s->origin.n,s->emitting_area,s->color,crop,filter);
        }
    }
    float nearest=REAL_MAX;
    long best=NONE;
    for (long i=0;i<rasterizer_lights.light_count;i++)
    {
        const struct rasterizer_light_submit_parameters *light=&rasterizer_lights.lights[i];
        const struct spot_definition *d=(const void *)light->definition;
        if (!d || !(d->flags & spot_first_person_flashlight) || !(light->radius>.005f) ||
            MAX(light->color.red,MAX(light->color.green,light->color.blue))<=0.f) continue;
        float dist=distance_squared3d(&render.camera.position,&light->position);
        if (dist<nearest) { best=i; nearest=dist; }
    }
    if (best!=NONE)
    {
        const struct rasterizer_light_submit_parameters *light=&rasterizer_lights.lights[best];
        const struct spot_definition *d=(const void *)light->definition;
        struct spot_source s={0};
        s.origin=light->position; s.axis=light->forward; s.up=light->up; s.range=light->radius*MAX(1.f,d->specular_scale);
        s.angle=PIN(d->cutoff,.02f,1.55f); s.color[3]=s.range;
        if (normalize3d(&s.axis)>0.f)
        {
            spot_frame(&s,frame);
            long emitter = best < SHADOW_LIGHTS ? light_port_emitter_object(identities[best]) : NONE;
            if (modern_spot_begin(4,frame,0))
            {
                spot_clip_planes(frame);
                clipping_spot=1;
                int complete=world_casters(cached_bsp,&s.origin,s.range) &&
                    flashlight_object_casters(&s.origin,s.range,emitter);
                clipping_spot=0;
                if (modern_spot_end(complete))
                {
                    flashlight_index=best;
                    modern_spot_publish(2,frame,s.origin.n,0.f,s.color,NULL,filter);
                }
            }
        }
    }
    if (modern_spot_mask() & 3)
    {
        float camera[16];
        matrix_to_gl(&global_window_parameters.frustum.view_to_world,camera);
        modern_spot_camera(camera,(const float *)global_window_parameters.frustum.projection_matrix);
    }
}
int modern_spot_is_flashlight(long index) { return (modern_spot_mask() & 4) && index == flashlight_index; }
int modern_spot_flash_slot(int slot) { return modern_spot_is_flashlight(slots[slot]); }
int modern_spot_model_active(void) { return (modern_spot_mask()&3) || modern_spot_flash_slot(0) || modern_spot_flash_slot(1); }
void modern_spot_world_light(long index) { flash_world=modern_spot_is_flashlight(index); }
void modern_spots_project(void) { modern_spot_bsp(); }
