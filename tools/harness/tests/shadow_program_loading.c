/* The initial load links distinct programs in bounded groups. A cached
program, a failed link and a driver without completion polling share the pass. */
#include "harness.h"
typedef unsigned GLuint;
typedef int GLint, BOOL;
typedef void (*PFNGLMAXSHADERCOMPILERTHREADSARBPROC)(GLuint);
enum { GL_COMPLETION_STATUS_ARB, GL_MAX_SHADER_COMPILER_THREADS_ARB, GL_DRAW_FRAMEBUFFER, GL_TRIANGLES };
static unsigned prepare_fbo=1, prepare_draw_target=2, prepare_array=3, target=2;
static unsigned active_links, peak_links, lookups, draws, polls, waits, thread_limit, thread_requests;
static struct { BOOL shadow_compiler_requested; } device;
static int parallel, finished_third, refilled;
static float progress;
struct program_entry { GLuint program; int shadow_draw_prepared; };
struct shadow_program_pair;
static struct program_entry *program_get(GLuint, GLuint, BOOL, BOOL, struct shadow_program_pair *);
static struct program_entry entries[20];
static void compiler_threads(GLuint n) { thread_limit=n; thread_requests++; }
static int SDL_GL_ExtensionSupported(const char *name) { return parallel; }
static PFNGLMAXSHADERCOMPILERTHREADSARBPROC SDL_GL_GetProcAddress(const char *name) { return compiler_threads; }
static void glGetIntegerv(unsigned name, GLint *v) { *v=thread_limit; }
static void glGetProgramiv(GLuint program,unsigned name,GLint *done) {
    CHECK(parallel && name==GL_COMPLETION_STATUS_ARB && active_links, "polled an unavailable link");
    *done=++polls%2==0;
}
static void SDL_Delay(unsigned ms) { waits++; }
static void map_loading_pulse(void) { CHECK(target==prepare_draw_target,"poll drew into the warm-up target"); }
static int program_finish_link(struct program_entry *entry) {
    CHECK(active_links, "finished twice");
    if (entry==&entries[3]) finished_third=1;
    if (entry==&entries[2] && parallel) CHECK(finished_third, "a ready link waited behind a slow link");
    active_links--;
    return entry!=&entries[9];
}
static void program_initialize(struct program_entry *entry,BOOL plasma,BOOL modern) {
    CHECK(entry->program && modern,"invalid receiver program");
}
static void map_loading_shadows(float value) {
    CHECK(value>=progress && value<1.f && target==prepare_draw_target,"invalid presentation");
    progress=value;
}
static void state_program(GLuint p) { CHECK(p,"missing program"); }
static void glBindFramebuffer(unsigned type,unsigned fbo) { target=fbo; }
static void glBindVertexArray(unsigned vao) { CHECK(vao==prepare_array,"wrong VAO"); }
static void glDrawArrays(int type,int start,int count) { CHECK(target==prepare_fbo,"visible warm-up draw");draws++; }
static void xgpu_gl_end_external_pass(void) {}
#include "under_test.inc"

static struct program_entry *program_get(GLuint v,GLuint f,BOOL plasma,BOOL modern,struct shadow_program_pair *pair) {
    struct program_entry *entry=&entries[v];
    if (v==9 && active_links) refilled=1;
    if (parallel) CHECK(thread_requests && thread_limit==~0u,"missing compiler request before linking");
    lookups++;
    if (v==1) {entry->program=v;return entry;}
    pair->entry=entry;
    pair->link=v;
    active_links++;
    if (active_links>peak_links) peak_links=active_links;
    return NULL;
}
int main(int argc,char **argv) {
    unsigned i, pass, initial, expected_requests=0;
    int unlimited=argc==2 && !strcmp(argv[1],"unlimited");
    parallel=unlimited || (argc==2 && !strcmp(argv[1],"parallel"));
    initial=unlimited ? ~0u : 3;
    thread_limit=initial;
    for (pass=0;pass<2;pass++) {
        memset(entries,0,sizeof(entries));
        lookups=draws=waits=peak_links=0;
        polls=finished_third=refilled=0;
        progress=0;
        if (parallel) expected_requests=unlimited ? 1 : expected_requests+2;
        for (i=1;i<=19;i++) {queue_shadow_program(i,i,0);queue_shadow_program(i,i,0);}
        finish_shadow_programs();
        CHECK(lookups==19 && draws==18 && !active_links,"missing, repeated or failed draw");
        CHECK(peak_links>1 && peak_links<=8 && thread_limit==initial,"unbounded links or compiler setting leaked");
        CHECK(!parallel || refilled,"waited for the entire batch before submitting more work");
        CHECK(thread_requests==expected_requests,"unexpected compiler reset between maps");
        CHECK((waits!=0)==parallel && !shadow_pairs && !shadow_pair_count,"completion or cleanup");
    }
    return 0;
}
