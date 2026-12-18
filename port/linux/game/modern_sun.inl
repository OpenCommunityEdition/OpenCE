/* One near-field orthographic map, independent of the feature-light selector.
   Reserve the full light-space depth of the BSP so distant cliffs still block
   sunlight. Families at the edge share a receiver-space fade with their old projection. */
extern int config_boolean(const char *name);
extern boolean render_sky_sun(short sky_index, real_vector3d *direction, real_rgb_color *color, real *power);
static long sun_families[MAXIMUM_OBJECTS_PER_MAP];
static int prepared_families;
int modern_shadows_sun_casters(void) { return sun_count; }

static int sun_owns(long object)
{
    for (int i = 0; i < sun_count; i++)
        if (sun_families[i] == object) return 1;
    return 0;
}

/* Clip the swept caster sphere against the viewing frustum. An offscreen
   caster can survive if a ray travelling away from the sun enters the view. */
static int sun_reaches_view(real_point3d const *center, real radius, real_vector3d const *toward)
{
    real first = 0.f, last = REAL_MAX;
    for (int i = 0; i < 6; i++)
    {
        real_plane3d const *plane = &render.frustum.world_planes[i];
        real slope = dot_product3d(&plane->n, toward);
        real distance = plane3d_distance_to_point(plane, center) - radius;
        if (slope > 0.f) first = MAX(first, distance / slope);
        else if (slope < 0.f) last = MIN(last, distance / slope);
        else if (distance > 0.f) return 0;
        if (first > last) return 0;
    }
    return 1;
}

/* A fixed grate stays in the cached visibility map. A change to its evaluated
   UV transform or texture invalidates it before any receiver can use it. */
static int sun_static_unchanged(const struct sun_cutout_list *list)
{
    int i;
    if (list->count > SUN_CUTOUTS) return 0;
    for (i=0; i<list->count; i++)
    {
        const struct sun_cutout *item = &list->items[i];
        const struct structure_material *m = item->material;
        const void *alpha;
        float uv[8];
        if (material(shader_definition_get(m->shader.index),m->permutation_index,0,&alpha,NULL,NULL,uv)!=1 ||
            alpha!=item->texture || memcmp(uv,item->uv,sizeof(uv))) return 0;
    }
    return 1;
}

static short sun_cluster_sky(int cluster)
{
    if (!VALID_INDEX(cluster, cached_bsp->clusters.count)) return NONE;
    return TAG_BLOCK_GET_ELEMENT(&cached_bsp->clusters,cluster,struct structure_cluster)->sky_index;
}

/* References identify which cluster(s) own each BSP triangle. Ambiguous
   shared surfaces block the light but retain their original bake. */
static int sun_classify_surfaces(void)
{
    struct sun_reference { long surface, node; };
    const struct sun_reference *refs = cached_bsp->surface_references.address;
    const int count = cached_bsp->surfaces.count;
    int leaf;
    if (sun_surface_sky) return 1;
    if (count <= 0 || !refs || !(sun_surface_sky=malloc(count))) return 0;
    memset(sun_surface_sky,254,count);
    for (leaf=0; leaf<cached_bsp->leaves.count; leaf++)
    {
        struct structure_leaf const *l=TAG_BLOCK_GET_ELEMENT(&cached_bsp->leaves,leaf,struct structure_leaf);
        int first=l->first_surface_reference_index, n=l->surface_reference_count, j;
        int sky=sun_cluster_sky(l->cluster_index);
        unsigned char owner=sky>=0 && sky<254 ? (unsigned char)sky : 255;
        if (first<0 || n<0 || first>cached_bsp->surface_references.count-n) continue;
        for (j=0; j<n; j++)
        {
            long surface=refs[first+j].surface;
            if (!VALID_INDEX(surface,count)) continue;
            if (sun_surface_sky[surface]==254) sun_surface_sky[surface]=owner;
            else if (sun_surface_sky[surface]!=owner) sun_surface_sky[surface]=255;
        }
    }
    return 1;
}

/* A scope changes the receiver footprint in this view only. Keep the wide
   map centred on the camera, even while the two finer projections follow aim. */
#include "physics/collisions.h"
#include "game/game.h"
#include "cutscene/cinematics.h"

static float sun_scope_distance(void)
{
    short player = render.local_player_index;
    long tick = game_time_get(), unit;
    float target = 0.f, magnification;
    struct sun_scope_view *state;
    if (!VALID_INDEX(player,MAXIMUM_LOCAL_PLAYERS)) return 0.f;
    state = &sun_scope_views[player];
    unit = player_control_get_unit_index(player);
    if (unit == NONE || !object_try_and_get(unit) || cinematic_in_progress() ||
        director_get_perspective(player) != _director_perspective_first_person)
    {
        state->unit = NONE;
        return 0.f;
    }
    if (state->unit != unit || tick < state->tick || tick-state->tick > TICKS_PER_SECOND)
    {
        state->unit = unit;
        state->tick = tick-1;
        state->previous = state->distance = 0.f;
    }
    if (state->tick != tick)
    {
        long elapsed = tick-state->tick;
        short zoom = unit_get_zoom_level(unit);
        magnification = zoom >= 0 ? unit_get_zoom_magnification(unit,zoom) : 1.f;
        if (magnification > 1.f)
        {
            struct collision_result hit;
            real_vector3d ray;
            float limit = MIN(96.f,36.f*magnification);
            unsigned long flags = FLAG(_collision_test_front_facing_surfaces_bit) |
                FLAG(_collision_test_ignore_invisible_surfaces_bit) | FLAG(_collision_test_structure_bit) |
                FLAG(_collision_test_objects_bit) | _collision_test_objects_all_types_flags;
            scale_vector3d(&render.camera.forward,limit,&ray);
            if (collision_test_vector(flags,&render.camera.position,&ray,unit,&hit))
                target = PIN(hit.t,0.f,1.f)*limit;
        }
        float catchup = 4.f*(elapsed-1);
        state->previous = state->distance + PIN(target-state->distance,-catchup,catchup);
        /* Bound a sudden change of depth when the reticle crosses a ridge.
           Interpolate between simulation ticks independently of render FPS. */
        state->distance = state->previous + PIN(target-state->previous,-4.f,4.f);
        state->tick = tick;
    }
    return state->previous+(state->distance-state->previous)*render_interpolation_fraction();
}

/* Anchor contact detail to the unit in light space. Changing camera pitch
   must not resize its texels or move the tile across nearby silhouettes. */
static float sun_player_detail(real_point3d *focus)
{
    long unit;
    float extent;
    if (render.local_player_index == NONE) return 0.f;
    unit = player_control_get_unit_index(render.local_player_index);
    if (unit == NONE || !object_try_and_get(unit)) return 0.f;
    object_get_bounding_sphere(unit,focus,&extent);
    render_interpolation_object_point(unit,focus);
    if (!(extent > 0.f && extent < 3.f)) return 0.f;
    return MAX(.25f,extent*1.15f);
}

static float sun_snap_detail(float along, float extent)
{
    /* One texel at 128 pixels across is a whole number of texels at every
       supported resolution, including partially allocated extended atlases. */
    float step = extent / 64.f;
    return floorf(along/step+.5f)*step;
}

static void sun_prepare(void)
{
    float radius;
    float detail_radius, detail_extent;
    float detail[2], close[3]={0}, contact[3]={0}, region[16]={0};
    float reach, aim_distance = 0.f;
    real_matrix4x3 basis;
    real_vector3d toward;
    real_rgb_color tint;
    real_point3d focus, wide_focus, detail_focus, player_focus, far_origin;
    struct object_iterator it;
    struct object_datum *obj;
    float frame[16], color[3], power, untinted_strength = 0.f, depth_extent = 1.f;
    int ok = 1, reuse, reusable, i;
    short sky;
    prepared_families = 0;
    prepared_sky = NONE;
    int mode = setting();
    if (!cached_bsp || !mode || !config_boolean("display.environment_sun") ||
        !game_engine_allow_dynamic_lighting() || !rasterizer_debug_options.draw_environment_shadows ||
        global_window_parameters.rasterizer_target != 0) return;
    sky = sun_cluster_sky(render.cluster_index);
    if (!render_sky_sun(sky,&toward,&tint,&power)) return;
    /* Leave room for camera lead, grid snapping and the filter border. */
    detail_radius = modern_environment_sun_detail_radius();
    detail_extent = modern_sun_detail_extent(detail_radius);
    radius = detail_radius + 4.f;
    basis.scale = 1.f;
    scale_vector3d(&toward,-1.f,&basis.up);
    perpendicular3d(&basis.up,&basis.forward);
    normalize3d(&basis.forward);
    cross_product3d(&basis.up,&basis.forward,&basis.left);
    /* Keep the camera and close peripheral receivers inside both full-strength
       regions. Quantization and the outer handoff still use the same grids. */
    reach = modern_environment_sun_outer_radius(radius);
    if (reach>radius) aim_distance = sun_scope_distance();
    point_from_line3d(&render.camera.position,&render.camera.forward,3.f,&wide_focus);
    point_from_line3d(&render.camera.position,&render.camera.forward,aim_distance,&detail_focus);
    point_from_line3d(&render.camera.position,&render.camera.forward,MAX(3.f,aim_distance),&focus);
    close[2] = sun_player_detail(&player_focus);
    /* Fit the sharp map and its wider transition to the actual resident atlas. */
    if (close[2]<=0.f)
    {
        player_focus = detail_focus;
        close[2] = .75f;
    }
    contact[2] = modern_environment_sun_contact_extent(close[2],detail_radius);
    basis.position = *global_origin3d;
    far_origin = *global_origin3d;
    /* World-anchored tile steps are integral texels at all supported tiers.
       Quantize translation in the shadow plane only. Depth stays BSP-fixed. */
    for (i = 0; i < 2; i++)
    {
        real_vector3d const *axis = i ? &basis.left : &basis.forward;
        float along = dot_product3d(axis,(real_vector3d const *)&focus);
        float wide_step = radius/16.f;
        float snapped = floorf(along/wide_step+.5f)*wide_step;
        float near_along = dot_product3d(axis,(real_vector3d const *)&detail_focus);
        /* Express the finer tile in the wide tile's light plane. Both share
           the same BSP-fixed depth, including blockers far above the camera. */
        if (reach > radius)
        {
            float wide_along = dot_product3d(axis,(real_vector3d const *)&wide_focus);
            float wide_snapped = floorf(wide_along / 4.5f + .5f) * 4.5f;
            region[8+i] = wide_snapped - snapped;
            point_from_line3d(&far_origin,axis,wide_snapped,&far_origin);
            region[12+i] = (along-wide_along)/radius;
        }
        detail[i] = sun_snap_detail(near_along,detail_extent) - snapped;
        {
            float along_player = dot_product3d(axis,(real_vector3d const *)&player_focus);
            float *projections[2] = {close,contact};
            for (int j=0;j<2;j++)
            {
                float *tile=projections[j];
                if (tile[2]<=0.f) continue;
                tile[i] = sun_snap_detail(along_player,tile[2])-snapped;
                if (fabsf(tile[i]-detail[i])>detail_extent+tile[2]) tile[2]=0.f;
            }
        }
        /* Cache the BSP on a snapped grid, but move coverage continuously.
           Even the far end of the fade stays inside the snapped depth map. */
        for (int j=0;j<3;j++) region[4*i+j] = axis->n[j]/radius;
        region[4*i+3] = -along/radius;
        point_from_line3d(&basis.position,axis,snapped,&basis.position);
    }
    const real_rectangle3d *bounds = &cached_bsp->world_bounds;
    float mid = 0.f;
    for (i = 0; i < 3; i++)
    {
        mid += basis.up.n[i] * (bounds->n[2*i+1]+bounds->n[2*i])*.5f;
        depth_extent += fabsf(basis.up.n[i]) * (bounds->n[2*i+1]-bounds->n[2*i])*.5f;
    }
    point_from_line3d(&basis.position,&basis.up,mid,&basis.position);
    point_from_line3d(&far_origin,&basis.up,mid,&far_origin);
    matrix_to_gl(&basis,frame);
    for (i = 0; i < 3; i++) frame[8+i] *= radius/depth_extent;
    if (!sun_classify_surfaces()) return;
    reusable = sun_static_unchanged(&sun_cutouts[0]) ? SUN_TILE_NEAR : 0;
    if (sun_static_unchanged(&sun_cutouts[1])) reusable |= SUN_TILE_FAR;
    if (sun_static_unchanged(&sun_cutouts[2])) reusable |= SUN_TILE_DETAIL;
    reuse = modern_environment_sun_begin(frame,far_origin.n,radius,region,detail,&detail_radius,detail_focus.n,close,contact,reusable,sky,map_soft_filter);
    if (!reuse) return;
    reach = modern_environment_sun_outer_radius(radius);
    if (reuse != SUN_TILES_CACHED)
    {
        struct sun_bsp_clip clip = {frame, far_origin.n, reach, reuse, detail, detail_extent};
        for (i=0; i<3; i++) if (reuse & (1<<i)) sun_cutouts[i].count = 0;
        ok = modern_environment_sun_static(world_casters_clipped(cached_bsp,&basis.position,radius,&clip));
    }
    /* Intersect the caster with the tile. A large or offscreen mesh may
       shadow a visible receiver even when its origin lies outside the tile. */
    object_iterator_new(&it,_object_mask_all,0);
    while (ok && (obj = object_iterator_next(&it)) != NULL)
    {
        real_point3d center;
        real_vector3d delta;
        real extent;
        int remaining = 128;
        if (obj->object.parent_object_index != NONE) continue;
        if (obj->object.first_child_object_index == NONE &&
            (TEST_FLAG(obj->object.flags,_object_invisible_bit) ||
             object_definition_get(obj->definition_index)->object.model.index == NONE)) continue;
        object_get_render_bounding_sphere(it.index,&center,&extent);
        render_interpolation_object_point(it.index,&center);
        if (obj->object.first_child_object_index != NONE &&
            !environmental_family_bounds(it.index,&center,&extent,&remaining)) continue;
        vector_from_points3d(&basis.position,&center,&delta);
        float x = dot_product3d(&basis.forward,&delta);
        float y = dot_product3d(&basis.left,&delta);
        float z = fabsf(dot_product3d(&basis.up,&delta));
        float outer_x = x - (reach>radius ? region[8] : 0.f);
        float outer_y = y - (reach>radius ? region[9] : 0.f);
        int outside_near = fabsf(x)>radius+extent || fabsf(y)>radius+extent;
        float dx=x-detail[0], dy=y-detail[1];
        float radial_reach=detail_extent+extent;
        int radial = dx*dx+dy*dy <= radial_reach*radial_reach;
        if ((!radial && outside_near && (fabsf(outer_x)>reach+extent || fabsf(outer_y)>reach+extent)) ||
            z>depth_extent+extent || !sun_reaches_view(&center,extent,&toward)) continue;
        remaining = 128;
        int player = close[2]>0.f && fabsf(x-close[0])<=close[2]+extent && fabsf(y-close[1])<=close[2]+extent;
        int outer = contact[2]>0.f && fabsf(x-contact[0])<=contact[2]+extent && fabsf(y-contact[1])<=contact[2]+extent;
        modern_environment_sun_detail_caster(radial | (player<<1) | (outside_near ? 4 : 0) | (outer<<3));
        ok = environmental_casters(it.index,&remaining,NONE);
        if (z+extent < depth_extent &&
            sun_cluster_sky(obj->object.location.cluster_index) == sky)
            sun_families[prepared_families++] = it.index;
    }
    if (config_boolean("display.sun_colour_tint"))
        for (i=0;i<3;i++) color[i] = .65f*PIN(tint.n[i],0.f,1.f);
    else
    {
        memset(color,0,sizeof(color));
        untinted_strength = .65f*PIN(power,0.f,1.f);
    }
    if (modern_environment_sun_finish(ok,color,untinted_strength)) prepared_sky = sky;
}

void modern_shadows_sun_project(void)
{
    float camera[16];
    if (prepared_sky == NONE) return;
    matrix_to_gl(&global_window_parameters.frustum.view_to_world,camera);
    if (modern_environment_sun_project(camera,(const float *)global_window_parameters.frustum.projection_matrix))
        sun_count = prepared_families;
}
