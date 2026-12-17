/* Only the model's transparent receivers should take extra loading slots. */
#include "harness.h"

#define UNSIGNED_SHORT_MAX 65535
#define BIT_VECTOR_SIZE_IN_LONGS(n) (((n)+31)/32)
#define BIT_VECTOR_SET_FLAG(a,i,v) ((a)[(i)/32]|=(unsigned long)(v)<<((i)%32))
#define BIT_VECTOR_TEST_FLAG(a,i) ((a)[(i)/32] & (1UL<<((i)%32)))
#define TAG_BLOCK_GET_ELEMENT(b,i,t) ((t *)(b)->address+(i))
enum { MODELS_GROUP_TAG=1, MAXIMUM_SHADERS_PER_MODEL=6 };
struct tag_iterator { long group, next; };
struct model_shader_reference { struct { long index; } shader; };
struct model { struct { long count; struct model_shader_reference *address; } shaders; };
struct shader { struct { int type; } base; };

static struct model_shader_reference references[]={ {{1}},{{3}},{{3}},{{5}},{{NONE}},{{0x1234fffe}} };
static struct model model={{6,references}};
static struct shader shaders[]={ {{4}},{{5}},{{6}},{{7}},{{5}} };
static long indices[]={1,2,3,5,0x1234fffe};

static void tag_iterator_new(struct tag_iterator *it,long group)
{
    it->group=group;
    it->next=0;
}
static long tag_iterator_next(struct tag_iterator *it)
{
    if (it->group==MODELS_GROUP_TAG) return it->next++ ? NONE : 0;
    return it->next<5 ? indices[it->next++] : NONE;
}
static void *tag_get(long group,long index)
{
    unsigned i;
    if (group==MODELS_GROUP_TAG) return &model;
    for (i=0;i<5;i++) if (indices[i]==index) return &shaders[i];
    CHECK(0,"unexpected shader reference");
    return NULL;
}
#include "under_test.inc"

int main(void)
{
    struct shader *materials[3]={NULL,NULL,NULL};
    CHECK(!transparent_model_materials(materials,0) && !materials[0],"no slots left");
    CHECK(transparent_model_materials(materials,1)==1 && materials[0]==&shaders[2] && !materials[1],
        "respect the remaining material budget");
    CHECK(transparent_model_materials(materials,3)==2 && materials[0]==&shaders[2] &&
        materials[1]==&shaders[4] && !materials[2],"each supported model receiver once, including high indices");
    model.shaders.count++;
    CHECK(!transparent_model_materials(materials,3),"ignore an oversized block");
    model.shaders.count=1;
    model.shaders.address=NULL;
    CHECK(!transparent_model_materials(materials,3),"no stale references after a map change");
    return 0;
}
