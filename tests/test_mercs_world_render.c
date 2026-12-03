/* Actual GPU regression for Mercs accelerated world fog.
 *
 * The references below are hand-computed meshes already clipped at z=60 cm.
 * No clipping code is copied from the renderer. The optional archive also
 * exercises the original office tower windows.
 * Rendering the original triangle must match rendering that reference: the
 * original engine clips first, then evaluates fog on the resulting vertices.
 * Evaluating fog before hardware clipping gives different colours, especially
 * when a vertex lies behind the eye.  A white texture and black fog isolate
 * this error from lighting, texture sampling, and the backdrop.
 */
#define SDL_MAIN_HANDLED
#include "sdl3_test.h"
#include "gpu_test.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "glr.h"
#include "prj.h"
#include <math.h>

enum { MAX_W = 640, MAX_H = 480 };

typedef struct { int x, y, z; } point;
typedef struct {
    const char *name;
    point original[3];
    point clipped[4];
    int clipped_count;
    int crosses;
} clip_fixture;

static const clip_fixture clips[] = {
    /* At (-60 -> 180), z=60 is halfway along either crossing edge. */
    {"one behind eye",
     {{0,120,-60}, {-120,-120,180}, {120,-120,180}},
     {{-60,0,60}, {-120,-120,180}, {120,-120,180}, {60,0,60}}, 4, 1},
    /* The same exact intersections, with side-plane clipping too. This
     * catches a GPU noperspective clipping failure that the small fixtures
     * do not expose; explicit fog*w transport must survive those planes. */
    {"near and side planes",
     {{0,480,-60}, {-480,-480,180}, {480,-480,180}},
     {{-240,0,60}, {-480,-480,180}, {480,-480,180}, {240,0,60}}, 4, 1},
    {"two behind eye",
     {{-80,-180,-60}, {80,-180,-60}, {0,120,180}},
     {{-40,-30,60}, {40,-30,60}, {0,120,180}}, 3, 1},
    /* At (0 -> 180), z=60 is one third along the crossing edges. */
    {"one on eye plane",
     {{0,120,0}, {-180,-120,180}, {180,-120,180}},
     {{-60,40,60}, {-180,-120,180}, {180,-120,180}, {60,40,60}}, 4, 1},
    /* At (30 -> 150), z=60 is one quarter along the crossing edges. */
    {"one between eye and near",
     {{0,90,30}, {-120,-90,150}, {120,-90,150}},
     {{-30,45,60}, {-120,-90,150}, {120,-90,150}, {30,45,60}}, 4, 1},
    {"none behind near",
     {{-50,-50,100}, {50,-50,100}, {0,50,200}},
     {{-50,-50,100}, {50,-50,100}, {0,50,200}}, 3, 0},
    {"all behind near",
     {{-50,-50,-60}, {50,-50,0}, {0,50,30}},
     {{0,0,0}}, 0, 0},
    {"one exactly on near",
     {{0,45,60}, {-90,-75,180}, {90,-75,180}},
     {{0,45,60}, {-90,-75,180}, {90,-75,180}}, 3, 0},
    {"all exactly on near",
     {{-40,-30,60}, {40,-30,60}, {0,40,60}},
     {{-40,-30,60}, {40,-30,60}, {0,40,60}}, 3, 0},
    {"near vertex and behind vertex",
     {{-30,30,60}, {0,-90,-60}, {90,-30,180}},
     {{-30,30,60}, {45,-60,60}, {90,-30,180}}, 3, 1},
    {"two near vertices and behind vertex",
     {{-40,-30,60}, {40,-30,60}, {0,40,-60}},
     {{0,0,0}}, 0, 0}
};

static unsigned char palette[256][3];
static uint32_t white_pixels[4] = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu};
static texture white_texture;
static texture *slots[GLR_SLOTS];
static unsigned char actual[MAX_W * MAX_H * 4];
static unsigned char expected[MAX_W * MAX_H * 4];

static int render(glr *renderer, glr_view *view, const point *points, int count,
                  int width, int height, unsigned char *pixels)
{
    wtb_vertex vertices[4];
    wtb_poly polygon;
    wtb_object object;
    mech3d_part part;
    mech3d model;
    int i;
    memset(vertices, 0, sizeof vertices);
    memset(&polygon, 0, sizeof polygon);
    memset(&object, 0, sizeof object);
    memset(&part, 0, sizeof part);
    memset(&model, 0, sizeof model);
    for (i = 0; i < count; i++) {
        vertices[i].x = points[i].x;
        vertices[i].y = points[i].y;
        vertices[i].z = points[i].z;
        polygon.idx[i] = (uint16_t)i;
    }
    polygon.n = (uint16_t)count;
    polygon.color = 0x5010; /* opaque constant white, Titanium slot16 */
    object.verts = vertices;
    object.vert_count = count;
    object.polys = &polygon;
    object.poly_count = count ? 1 : 0;
    part.model.objects = &object;
    part.model.object_count = 1;
    part.ti = 1;
    part.objtype = 0x800; /* terrain, on the world layer */
    /* An explicit identity avoids the renderer's special y=0 ground lift,
     * so the height fog fixtures exercise their authored height exactly. */
    part.has_rot = 1;
    part.rot[0] = part.rot[4] = part.rot[8] = 1;
    model.parts = &part;
    model.part_count = 1;
    if (glr_set_mech(renderer, &model, palette, slots, 0, 0) < 0) return -1;
    gpu_test_draw(renderer, view, width, height);
    gpu_test_read_rgba(0, 0, width, height, pixels);
    return gpu_test_ok() ? 0 : -1;
}

static int is_clear(const unsigned char *pixel)
{
    return pixel[0] == 17 && pixel[1] == 23 && pixel[2] == 31;
}

static int compare(const clip_fixture *fixture, int fog_mode, int fog_on,
                   int width, int height)
{
    /* Unaffected geometry and fog-off rendering must be exact. A two-level
     * tolerance for clipped fog allows the two triangle fans' interpolation
     * and framebuffer rounding, never missing geometry or a dark wedge. */
    const int tolerance = fixture->crosses && fog_on ? 2 : 0;
    int pixel, channel, bad = 0, coverage_bad = 0, max_delta = 0, visible = 0;
    for (pixel = 0; pixel < width * height; pixel++) {
        const unsigned char *a = actual + pixel * 4;
        const unsigned char *e = expected + pixel * 4;
        int pixel_bad = 0;
        if (!is_clear(e)) visible++;
        if (is_clear(a) != is_clear(e)) coverage_bad++;
        for (channel = 0; channel < 3; channel++) {
            int delta = abs((int)a[channel] - (int)e[channel]);
            if (delta > max_delta) max_delta = delta;
            if (delta > tolerance) pixel_bad = 1;
        }
        if (pixel_bad || a[3] != e[3]) bad++;
    }
    if (bad || coverage_bad || (fixture->clipped_count && visible < 100) ||
        (!fixture->clipped_count && visible)) {
        fprintf(stderr, "%s fog=%s %dx%d %s: mismatched=%d coverage=%d max_delta=%d reference_pixels=%d\n",
                fog_mode == 2 ? "dedicated 3dfx" : "Titanium",
                fog_on ? "on" : "off", width, height, fixture->name,
                bad, coverage_bad, max_delta, visible);
        return 0;
    }
    return 1;
}

static void fog_goldens(glr *renderer, glr_view *view, int *passed, int *failed)
{
    /* Dedicated values are actual original-binary results: effective Z=1000
     * and depths 1000/2000/4000 cm yield visibility bytes 255/127/63 (the
     * original truncates to a byte). Titanium's linear equation with
     * effective Z=4000 gives 191.25/127.5/0 before integer conversion.
     * These test the renderer's centimetre units and curve; the SKYGND
     * parameter loader is a separate adapter and is not exercised here.
     * See tests/fixtures/world-renderer/verify_original_world_clip_fog.py.
     * GPU framebuffer conversion may round the equivalent fraction upward
     * by one byte; the tolerance does not permit a different fog curve. */
    static const int depths[] = {1000, 2000, 4000};
    static const int values[2][3] = {{191, 127, 0}, {255, 127, 63}};
    int mode, i;
    for (mode = 1; mode <= 2; mode++) {
        view->ti_fog_vtx = mode;
        view->ti_fog[0] = 1;
        view->ti_fog[1] = mode == 2 ? 1000.0f : 4000.0f;
        view->ti_fog[2] = 1;
        for (i = 0; i < 3; i++) {
            const int z = depths[i], half = z / 2;
            const point plane[4] = {{-half,-half,z}, {half,-half,z}, {half,half,z}, {-half,half,z}};
            const unsigned char *pixel;
            int want = values[mode - 1][i];
            if (render(renderer, view, plane, 4, 128, 128, actual) < 0) {
                fprintf(stderr, "fog golden render failed\n"); (*failed)++; continue;
            }
            pixel = actual + (64 * 128 + 64) * 4;
            if (abs((int)pixel[0] - want) > 1 ||
                abs((int)pixel[1] - want) > 1 ||
                abs((int)pixel[2] - want) > 1 || pixel[3] != 255) {
                fprintf(stderr, "%s depth%d cm: got%u,%u,%u expected%d +/-1\n",
                        mode == 2 ? "dedicated 3dfx" : "Titanium", z,
                        pixel[0], pixel[1], pixel[2], want);
                (*failed)++;
            } else (*passed)++;
        }
    }
}

static void translated_clip(glr *renderer, glr_view *view, int *passed, int *failed)
{
    /* Translate the preceding side-plane fixture and camera together.
     * Coordinates and edge midpoints are literal, independent of the
     * renderer's clipping code. The visible geometry is unchanged. */
    static const clip_fixture fixture = {"near and side planes, translated camera",
        {{-60000,2480,164940}, {-60480,1520,165180}, {-59520,1520,165180}},
        {{-60240,2000,165060}, {-60480,1520,165180},
         {-59520,1520,165180}, {-59760,2000,165060}}, 4, 1};
    static const int dimensions[2][2] = {{128,128}, {256,192}};
    glr_view saved = *view;
    int mode, on, size;
    view->eye[0] = -60000;
    view->eye[1] = 2000;
    view->eye[2] = 165000;
    for (mode = 1; mode <= 2; mode++) {
        view->ti_fog_vtx = mode;
        view->ti_fog[1] = mode == 2 ? 120.0f : 240.0f;
        view->ti_fog[2] = 1;
        for (on = 0; on <= 1; on++) {
            view->ti_fog[0] = (float)on;
            for (size = 0; size < 2; size++) {
                int width = dimensions[size][0], height = dimensions[size][1];
                if (render(renderer, view, fixture.original, 3, width, height, actual) < 0 ||
                    render(renderer, view, fixture.clipped, fixture.clipped_count, width, height, expected) < 0) {
                    fprintf(stderr, "translated clipping: GPU readback error\n"); (*failed)++; continue;
                }
                if (compare(&fixture, mode, on, width, height)) (*passed)++; else (*failed)++;
            }
        }
    }
    *view = saved;
}

static void height_goldens(glr *renderer, glr_view *view, int *passed, int *failed)
{
    /* Exact original dedicated output bytes, including the original
     * minimum >1 branch and low-byte wrap (not saturation). Executed by
     * verify_original_world_clip_fog.py, dedicated_height_byte_cases in
     * tests/fixtures/world-renderer/original_clip_fog_results.json.
     * Z=0 disables the distance term; every corner of a horizontal plane
     * has the same world height, isolating H(worldY)*cameraH. */
    static const struct {
        float density_y, minimum, camera_factor;
        int world_y, byte;
    } cases[] = {
        {2000, 0, 1, 1000, 255},
        {2000, 0, 1, 3000, 170},
        {2000, 0, 1, 10000, 51},
        {2000, 0.25f, 1, 10000, 63},
        {2000, 1.5f, 1, 3000, 126},
        {2000, 2.0f, 1, 3000, 254},
        {2000, 1.5f, 1.5f, 3000, 61},
        {-0.005f, 0.1f, 1, 0, 25},
        {-0.005f, 0.1f, 1, 50, 63},
        {-0.005f, 1.5f, 1, 0, 126}
    };
    glr_view saved = *view;
    size_t i;
    view->ti_fog_vtx = 2;
    view->ti_fog[0] = 1;
    view->ti_fog[1] = 0;
    view->look_pitch = -45;
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const int y = cases[i].world_y;
        const point plane[4] = {{-1000,y,0}, {1000,y,0}, {1000,y,2000}, {-1000,y,2000}};
        const unsigned char *pixel;
        view->eye[1] = (float)(y + 1000);
        view->ti_fog_height[0] = cases[i].density_y;
        view->ti_fog_height[1] = cases[i].minimum;
        view->ti_fog[2] = cases[i].camera_factor;
        if (render(renderer, view, plane, 4, 128, 128, actual) < 0) {
            fprintf(stderr, "height golden%zu: GPU readback error\n", i); (*failed)++; continue;
        }
        pixel = actual + (64 * 128 + 64) * 4;
        if (abs((int)pixel[0] - cases[i].byte) > 1 ||
            abs((int)pixel[1] - cases[i].byte) > 1 ||
            abs((int)pixel[2] - cases[i].byte) > 1 || pixel[3] != 255) {
            fprintf(stderr, "height golden%zu Y%g M%g worldY%d cameraH%g: got%u,%u,%u expected%d +/-1\n",
                    i, (double)cases[i].density_y, (double)cases[i].minimum,
                    y, (double)cases[i].camera_factor,
                    pixel[0], pixel[1], pixel[2], cases[i].byte);
            (*failed)++;
        } else (*passed)++;
    }
    *view = saved;
}

static int window_pixel(const unsigned char *pixels, int pixel)
{
    const unsigned char *c = pixels + pixel * 4;
    return c[0] > 200 && c[1] < 20 && c[2] < 20;
}

static void dos_far_polygons(glr *renderer, int *passed, int *failed)
{
    static const struct { int left_z, right_z, visible; } cases[] = {
        {950, 950, 1}, {1000, 1000, 1}, {1050, 1050, 0}, {950, 1050, 1}
    };
    wtb_vertex vertices[4] = {{0}};
    wtb_poly polygon = {0};
    wtb_object object = {0};
    mech3d_part part = {0};
    mech3d model = {0};
    glr_view view;
    const int width = 128;

    glr_set_titanium(renderer, NULL, NULL);
    glr_set_dos(renderer, palette, NULL);
    glr_default_view(&view);
    view.free_cam = 1;
    view.vfov = 90;
    view.far_cull = 1000;
    view.dos_amb = 128;
    view.dos_ground_index = view.dos_sky_index = 0;

    for (int i = 0; i < 4; i++) polygon.idx[i] = (uint16_t)i;
    polygon.n = 4;
    polygon.color = 0x0e00;
    object.verts = vertices;
    object.vert_count = 4;
    object.polys = &polygon;
    object.poly_count = 1;
    part.model.objects = &object;
    part.model.object_count = 1;
    model.parts = &part;
    model.part_count = 1;

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        /* The sphere overlaps the range even when the entire wall is past it. */
        vertices[0].x = vertices[1].x = -450;
        vertices[2].x = vertices[3].x = 450;
        vertices[0].y = vertices[3].y = 450;
        vertices[1].y = vertices[2].y = -450;
        vertices[0].z = vertices[1].z = cases[i].left_z;
        vertices[2].z = vertices[3].z = cases[i].right_z;
        if (glr_set_mech(renderer, &model, palette, slots, 0, 0) < 0) {
            (*failed)++;
            break;
        }
        gpu_test_draw(renderer, &view, width, width);
        gpu_test_read_rgba(0, 0, width, width, actual);
        /* Both sides of a crossing polygon remain visible in DOS. */
        int left = actual[(64 * width + 48) * 4] != 0;
        int right = actual[(64 * width + 80) * 4] != 0;
        if (!gpu_test_ok() || left != cases[i].visible || right != cases[i].visible) {
            fprintf(stderr, "DOS far plane %d/%d: visibility %d/%d, expected %d\n",
                    cases[i].left_z, cases[i].right_z, left, right, cases[i].visible);
            (*failed)++;
        } else (*passed)++;
    }
}

static void dos_painter_depth(glr *renderer, int *passed, int *failed)
{
    enum { WIDTH = 128 };
    /* The slanted panel is closer at the center ray but has the farther
     * corner (15 m vs. 10 m). DOS paints the flat panel over the overlap. */
    wtb_vertex vertices[] = {
        {.x = -300, .y = 400, .z = 500}, {.x = -300, .y = -400, .z = 500},
        {.x = 600, .y = -400, .z = 1500}, {.x = 600, .y = 400, .z = 1500},
        {.x = -400, .y = 400, .z = 1000}, {.x = -400, .y = -400, .z = 1000},
        {.x = 400, .y = -400, .z = 1000}, {.x = 400, .y = 400, .z = 1000}
    };
    wtb_poly polygons[] = {
        {.n = 4, .color = 0x0240, .idx = {0, 1, 2, 3}},
        {.n = 4, .color = 0x0c00, .idx = {4, 5, 6, 7}}
    };
    wtb_object object = {.verts = vertices, .vert_count = 8, .polys = polygons, .poly_count = 2};
    mech3d_part part = {.model = {.objects = &object, .object_count = 1}};
    mech3d model = {.parts = &part, .part_count = 1};
    glr_view view;

    glr_set_dos(renderer, palette, NULL);
    glr_default_view(&view);
    view.free_cam = 1;
    view.vfov = 90;
    view.dos_ground_index = view.dos_sky_index = 0;
    for (int order = 0; order < 2; order++) {
        if (glr_set_mech(renderer, &model, palette, NULL, 0, 0) < 0) { (*failed)++; return; }
        gpu_test_draw(renderer, &view, WIDTH, WIDTH);
        gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
        int center = actual[(64 * WIDTH + 64) * 4];
        int left = actual[(64 * WIDTH + 32) * 4];
        if (!gpu_test_ok() || center != 0xc0 || left != 0x24) {
            fprintf(stderr, "DOS painter depth, order %d: center index %d, left index %d\n", order, center, left);
            (*failed)++;
        } else (*passed)++;
        wtb_poly first = polygons[0];
        polygons[0] = polygons[1];
        polygons[1] = first;
    }
}

static void dos_texture_across_eye(glr *renderer, int *passed, int *failed)
{
    enum { WIDTH = 128 };
    uint32_t pixels[16 * 16];
    uint8_t luma[16 * 256];
    texture stripes = {.w = 16, .h = 16, .rgba = pixels};
    texture *tex_slots[GLR_SLOTS] = {[1] = &stripes};
    wtb_vertex vertices[4] = {
        {.x = -750, .y = 225, .z = -750},
        {.x = -750, .y = -225, .z = -750},
        {.x = 375, .y = -225, .z = 750, .a = 16},
        {.x = 375, .y = 225, .z = 750, .a = 16}
    };
    wtb_poly polygon = {.n = 4, .color = 0x5001, .idx = {0, 1, 2, 3}};
    wtb_object object = {.verts = vertices, .vert_count = 4, .polys = &polygon, .poly_count = 1};
    mech3d_part part = {.model = {.objects = &object, .object_count = 1}};
    mech3d model = {.parts = &part, .part_count = 1};
    glr_view view;

    for (int i = 0; i < 16 * 16; i++) pixels[i] = 0xff000000u | (unsigned)(i % 16) * 16u;
    pixels[0] = 0xff0000a7u;
    for (int i = 0; i < 16 * 256; i++) luma[i] = (uint8_t)i;
    glr_set_dos(renderer, palette, luma);
    glr_default_view(&view);
    view.free_cam = 1;
    view.vfov = 90;
    view.far_cull = 1000;
    view.dos_amb = 128;
    view.dos_ground_index = view.dos_sky_index = 0;
    static const unsigned right_u[] = {16, 64};
    for (size_t i = 0; i < sizeof right_u / sizeof right_u[0]; i++) {
        vertices[2].a = vertices[3].a = (uint16_t)right_u[i];
        if (glr_set_mech(renderer, &model, palette, tex_slots, 0, 0) < 0) {
            (*failed)++;
            return;
        }
        gpu_test_draw(renderer, &view, WIDTH, WIDTH);
        gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
        /* The centre ray crosses two thirds of the way from u=0 to the
         * right edge. Both 11 and 43 wrap to texel 11 in this texture. */
        unsigned int centre = actual[(64 * WIDTH + 64) * 4];
        if (!gpu_test_ok() || centre != 11 * 16) {
            fprintf(stderr, "DOS texture across the eye, right u=%u: centre index %u, expected 176\n",
                    right_u[i], centre);
            (*failed)++;
        } else (*passed)++;
    }

    /* Identical projected width at two different depths. Type 6 uses the
     * screen midpoint (u=8), including when the right edge is clipped. */
    wtb_vertex saved_vertices[4];
    memcpy(saved_vertices, vertices, sizeof vertices);
    const wtb_vertex affine_vertices[4] = {
        {.x = -500, .y = 375, .z = 1000}, {.x = -500, .y = -375, .z = 1000},
        {.x = 1000, .y = -750, .z = 2000, .a = 16}, {.x = 1000, .y = 750, .z = 2000, .a = 16}
    };
    polygon.color = 0x6001;
    for (int clipped = 0; clipped <= 1; clipped++) {
        memcpy(vertices, affine_vertices, sizeof vertices);
        if (clipped) vertices[2].x = vertices[3].x = 3000;
        if (glr_set_mech(renderer, &model, palette, tex_slots, 0, 0) < 0) { (*failed)++; return; }
        gpu_test_draw(renderer, &view, WIDTH, WIDTH);
        gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
        unsigned int centre = actual[(64 * WIDTH + 64) * 4];
        unsigned int wanted = clipped ? 4 * 16 : 8 * 16;
        if (!gpu_test_ok() || centre != wanted) {
            fprintf(stderr, "DOS affine texture, clipped=%d: centre index %u, expected %u\n", clipped, centre, wanted);
            (*failed)++;
        } else (*passed)++;
        if (!clipped) {
            view.dos_texture_linear = 1;
            gpu_test_draw(renderer, &view, WIDTH, WIDTH);
            gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
            centre = actual[(64 * WIDTH + 64) * 4];
            if (!gpu_test_ok() || centre < 112 || centre > 136) {
                fprintf(stderr, "DOS filtered affine texture: centre value %u, expected around 120\n", centre);
                (*failed)++;
            } else (*passed)++;
            view.dos_texture_linear = 0;
        }
    }
    /* A native-resolution span can have more than 64 groups of 16 pixels.
     * The sample at x=1400 is at texel 27, which wraps to texel 11. */
    const wtb_vertex wide_vertices[4] = {
        {.x = -768, .y = 24, .z = 768}, {.x = -768, .y = -24, .z = 768},
        {.x = 767, .y = -24, .z = 768, .a = 30}, {.x = 767, .y = 24, .z = 768, .a = 30}
    };
    memcpy(vertices, wide_vertices, sizeof vertices);
    polygon.color = 0x5001;
    view.vfov = 73.7398f;
    if (glr_set_mech(renderer, &model, palette, tex_slots, 0, 0) < 0) { (*failed)++; return; }
    gpu_test_draw(renderer, &view, 1536, 1152);
    unsigned char pixel[4];
    gpu_test_read_rgba(1400, 576, 1, 1, pixel);
    if (!gpu_test_ok() || pixel[0] != 176) {
        fprintf(stderr, "Wide DOS texture span: index %u, expected 176\n", pixel[0]);
        (*failed)++;
    } else (*passed)++;
    view.vfov = 90;
    memcpy(vertices, saved_vertices, sizeof vertices);
    polygon.color = 0x5001;
    if (glr_set_mech(renderer, &model, palette, tex_slots, 0, 0) < 0) { (*failed)++; return; }
    /* FOG.TBL and STANDARD.TBL both remap some texels at level 15. */
    memset(luma + 15 * 256, 193, 256);
    glr_set_dos(renderer, palette, luma);
    view.dos_amb = 255;
    for (int linear = 0; linear <= 1; linear++) {
        view.dos_texture_linear = linear;
        gpu_test_draw(renderer, &view, WIDTH, WIDTH);
        gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
        unsigned int centre = actual[(64 * WIDTH + 64) * 4];
        if (!gpu_test_ok() || centre != 193) {
            fprintf(stderr, "DOS LUMA row 15, linear=%d: centre index %u, expected 193\n", linear, centre);
            (*failed)++;
        } else (*passed)++;
    }
    memset(luma, 193, sizeof luma);
    view.dos_texture_linear = 0;
    view.dos_amb = 16;
    for (int fog = 0; fog <= 1; fog++) {
        luma[0] = (uint8_t)fog;
        glr_set_dos(renderer, palette, luma);
        glr_set_dos_dark_textures_flat(renderer, 1);
        if (glr_set_mech(renderer, &model, palette, tex_slots, 0, 0) < 0) {
            (*failed)++;
            return;
        }
        gpu_test_draw(renderer, &view, WIDTH, WIDTH);
        gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
        unsigned int centre = actual[(64 * WIDTH + 64) * 4];
        unsigned int expected = fog ? 0xaf : 0xa0;
        if (!gpu_test_ok() || centre != expected) {
            fprintf(stderr, "DOS dark texture, fog=%d: centre index %u, expected %u\n", fog, centre, expected);
            (*failed)++;
        } else (*passed)++;
    }
}

static void dos_texture_span_edges(glr *renderer, int *passed, int *failed)
{
    enum { WIDTH = 128 };
    static const wtb_vertex slope[] = {
        {.x = -704, .y = 704, .z = 1024},
        {.x = 0, .y = 0, .z = 1024},
        {.x = 704, .y = -704, .z = 1024},
        {.x = 944, .y = -704, .z = 1024},
        {.x = -464, .y = 704, .z = 1024},
    };
    wtb_vertex vertices[5];
    wtb_poly polygon = {.color = 0x5001};
    wtb_object object = {.verts = vertices, .vert_count = 5, .polys = &polygon, .poly_count = 1};
    mech3d_part part = {.model = {.objects = &object, .object_count = 1}};
    mech3d model = {.parts = &part, .part_count = 1};
    texture *textures[GLR_SLOTS] = {[1] = &white_texture};
    uint8_t luma[16 * 256];
    glr_view view;

    memset(luma, 193, sizeof luma);
    luma[0] = 0;
    glr_set_dos(renderer, palette, luma);
    glr_default_view(&view);
    view.free_cam = 1;
    view.vfov = 90;
    view.dos_amb = 128;
    view.dos_ground_index = view.dos_sky_index = 0;
    memcpy(vertices, slope, sizeof vertices);
    polygon.n = 5;
    for (int i = 0; i < 5; i++) polygon.idx[i] = (uint16_t)i;
    if (glr_set_mech(renderer, &model, palette, textures, 0, 0) < 0) { (*failed)++; return; }
    gpu_test_draw(renderer, &view, WIDTH, WIDTH);
    gpu_test_read_rgba(0, 0, WIDTH, WIDTH, expected);

    /* DOS skips a zero-row edge when changing segments at 0x7c1c0. */
    polygon.n = 6;
    polygon.idx[5] = 4;
    polygon.idx[4] = 3;
    polygon.idx[3] = 2;
    polygon.idx[2] = 1;
    if (glr_set_mech(renderer, &model, palette, textures, 0, 0) < 0) { (*failed)++; return; }
    gpu_test_draw(renderer, &view, WIDTH, WIDTH);
    gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
    if (!gpu_test_ok() || memcmp(actual, expected, WIDTH * WIDTH * 4)) {
        fputs("DOS textured span shifts after a repeated middle corner\n", stderr);
        (*failed)++;
    } else (*passed)++;

    /* DOS 0x7b510 and 0x7d8c2 return before filling a zero-height polygon. */
    polygon.n = 4;
    object.vert_count = 4;
    for (int i = 0; i < 4; i++) polygon.idx[i] = (uint16_t)i;
    for (int height = 2; height <= 16; height *= 8) {
        vertices[0] = (wtb_vertex){.x = -704, .y = height, .z = 1024};
        vertices[1] = (wtb_vertex){.x = -704, .y = -height, .z = 1024};
        vertices[2] = (wtb_vertex){.x = 704, .y = -height, .z = 1024};
        vertices[3] = (wtb_vertex){.x = 704, .y = height, .z = 1024};
        if (glr_set_mech(renderer, &model, palette, textures, 0, 0) < 0) { (*failed)++; return; }
        gpu_test_draw(renderer, &view, WIDTH, WIDTH);
        gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
        int center = actual[((WIDTH - 1 - WIDTH / 2) * WIDTH + WIDTH / 2) * 4];
        if (!gpu_test_ok() || center != (height == 2 ? 0 : 193)) {
            fprintf(stderr, "DOS textured span height %d: palette %d\n", height, center);
            (*failed)++;
        } else (*passed)++;
    }
}

static void dos_shallow_texture_span(glr *renderer, int *passed, int *failed)
{
    enum { WIDTH = 640, HEIGHT = 480 };
    /* BET3's TL1PLAIN triangle in camera-relative coordinates. At this
     * viewport it projects to (148,249), (1291,249), (649,245). The DOS
     * scan converter includes the horizontal bottom edge. */
    wtb_vertex vertices[] = {
        {.x = -16412, .z = 30423},
        {.x = 89556, .z = 29518},
        {.x = 53480, .z = 51998}
    };
    wtb_poly polygon = {.n = 3, .color = 0x5001, .idx = {0, 1, 2}};
    wtb_object object = {.verts = vertices, .vert_count = 3, .polys = &polygon, .poly_count = 1};
    mech3d_part part = {.model = {.objects = &object, .object_count = 1}};
    mech3d model = {.parts = &part, .part_count = 1};
    texture *textures[GLR_SLOTS] = {[1] = &white_texture};
    uint8_t luma[16 * 256];
    glr_view view;

    memset(luma, 193, sizeof luma);
    luma[0] = 0;
    glr_set_dos(renderer, palette, luma);
    glr_default_view(&view);
    view.free_cam = 1;
    view.eye[1] = 875;
    view.vfov = 73.74f;
    view.dos_amb = 128;
    view.dos_ground_index = view.dos_sky_index = 0;
    if (glr_set_mech(renderer, &model, palette, textures, 0, 0) < 0) { (*failed)++; return; }
    gpu_test_draw(renderer, &view, WIDTH, HEIGHT);
    gpu_test_read_rgba(0, 0, WIDTH, HEIGHT, actual);

    int bottom = actual[((HEIGHT - 1 - 249) * WIDTH + 550) * 4];
    int below = actual[((HEIGHT - 1 - 250) * WIDTH + 550) * 4];
    if (!gpu_test_ok() || bottom != 193 || below != 0) {
        fprintf(stderr, "DOS shallow texture: bottom index %d, next row %d\n", bottom, below);
        (*failed)++;
    } else (*passed)++;
}

static void dos_flat_point_light(glr *renderer, int *passed, int *failed)
{
    enum { WIDTH = 128 };
    wtb_vertex vertices[4] = {
        {.x = -450, .y = 450, .z = 1000},
        {.x = -450, .y = -450, .z = 1000},
        {.x = 450, .y = -450, .z = 1000},
        {.x = 450, .y = 450, .z = 1000}
    };
    wtb_poly polygon = {.n = 4, .color = 0x16ff, .idx = {0, 1, 2, 3}};
    wtb_object object = {.verts = vertices, .vert_count = 4, .polys = &polygon, .poly_count = 1};
    mech3d_part part = {.model = {.objects = &object, .object_count = 1}};
    mech3d model = {.parts = &part, .part_count = 1};
    glr_view view;

    glr_set_dos(renderer, palette, NULL);
    glr_default_view(&view);
    view.free_cam = 1;
    view.vfov = 90;
    view.dos_amb = 0;
    view.dos_ground_index = view.dos_sky_index = 0;
    for (int local = 0; local <= 1; local++) {
        view.dos_lpos[0] = local ? 999999.0f : -450.0f;
        view.dos_lpos[1] = local ? 999999.0f : 450.0f;
        view.dos_lpos[2] = local ? 999999.0f : 900.0f;
        view.dos_mlit_n = local;
        view.dos_mlit[0][0] = -450;
        view.dos_mlit[0][1] = 450;
        view.dos_mlit[0][2] = 900;
        view.dos_mlit[0][3] = 200;
        if (glr_set_mech(renderer, &model, palette, slots, 0, 0) < 0) {
            (*failed)++;
            return;
        }
        gpu_test_draw(renderer, &view, WIDTH, WIDTH);
        gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
        /* The first corner gives trunc((255 >> 1) * 128 / 1088) = 14.
         * Index 96 + 14 selects the DOS solid fill. */
        unsigned int left = actual[(64 * WIDTH + 48) * 4];
        unsigned int right = actual[(64 * WIDTH + 80) * 4];
        if (!gpu_test_ok() || left != 110 || right != 110) {
            fprintf(stderr, "DOS flat %s light: palette %u/%u, expected 110 on both sides\n",
                    local ? "MLIT" : "LITE", left, right);
            (*failed)++;
        } else (*passed)++;
    }

    /* With one light beside the first corner, 0x4f855 uses the same
     * direction everywhere on the textured face. Per-corner light vectors
     * instead make the far side of the face darker. */
    uint8_t luma[16 * 256];
    texture *textures[GLR_SLOTS] = {[1] = &white_texture};
    for (int level = 0; level < 16; level++)
        memset(luma + level * 256, 100 + level, 256);
    luma[0] = 0;
    glr_set_dos(renderer, palette, luma);
    polygon.color = 0x5001;
    view.dos_mlit[0][0] = -550;
    view.dos_mlit[0][2] = 1000;
    if (glr_set_mech(renderer, &model, palette, textures, 0, 0) < 0) { (*failed)++; return; }
    for (int light = 0; light < GLR_DOS_LOCAL_LIGHTS; light += GLR_DOS_LOCAL_LIGHTS - 1) {
        view.dos_mlit_n = light + 1;
        if (light != 0) {
            memcpy(view.dos_mlit[light], view.dos_mlit[0], sizeof view.dos_mlit[0]);
            /* Other lights are outside the polygon's light boxes. */
            for (int i = 0; i < light; i++) view.dos_mlit[i][0] = 10000;
        }
        gpu_test_draw(renderer, &view, WIDTH, WIDTH);
        gpu_test_read_rgba(0, 0, WIDTH, WIDTH, actual);
        int lower = actual[(42 * WIDTH + 48) * 4];
        int upper = actual[(85 * WIDTH + 48) * 4];
        if (!gpu_test_ok() || lower != 114 || upper != 114) {
            fprintf(stderr, "DOS textured local light %d: lower index %d, upper %d, expected 114\n", light, lower, upper);
            (*failed)++;
        } else (*passed)++;
    }
}

static void dos_rec1_roof(glr *renderer, const char *archive, int *passed, int *failed)
{
    enum { WIDTH = 640, HEIGHT = 480, SAMPLE_X = 305, SAMPLE_Y = 330 };
    static unsigned char pixels[WIDTH * HEIGHT * 4];
    static const uint8_t fog_luma[16 * 256] = {1};
    mech3d_part part = {.pos = {-8600, 3226, -52300}, .yaw = 180};
    mech3d model = {.parts = &part, .part_count = 1};
    prj_record record = {0};
    char error[256] = {0};
    prj_archive *a = prj_open(archive, error, sizeof error);
    glr_view camera;

    if (!a || prj_read_named(a, "POLY", "S_1CRSDW", &record) != PRJ_OK ||
        wtb_parse(record.data, record.size, &part.model)) {
        fprintf(stderr, "Cannot load the REC1 roof from %s %s\n", archive, error);
        (*failed)++;
        goto done;
    }
    glr_set_dos(renderer, palette, fog_luma);
    glr_default_view(&camera);
    camera.free_cam = 1;
    camera.vfov = 73.7398f;
    camera.eye[0] = -7150;
    camera.eye[1] = 9064;
    camera.eye[2] = -52300;
    camera.look_yaw = -90;
    camera.look_pitch = -79.62f;
    camera.dos_lpos[1] = 20000;
    camera.dos_dir = 1;
    camera.dos_amb = 95;
    camera.dos_fogdist = 50000;
    if (glr_set_mech(renderer, &model, palette, slots, 0, 0) < 0) {
        (*failed)++;
        goto done;
    }
    gpu_test_draw(renderer, &camera, WIDTH, HEIGHT);
    gpu_test_read_rgba(0, 0, WIDTH, HEIGHT, pixels);
    /* DOS's 0x4966e routes material 0x1460 through its fog palette ramp. */
    unsigned int index = pixels[((HEIGHT - 1 - SAMPLE_Y) * WIDTH + SAMPLE_X) * 4];
    if (!gpu_test_ok() || index != 0x48) {
        fprintf(stderr, "DOS REC1 roof: palette 0x%02x, expected 0x48\n", index);
        (*failed)++;
    } else (*passed)++;

done:
    wtb_free(&part.model);
    prj_record_free(&record);
    if (a) prj_close(a);
}

static void dos_lut1_chasm(glr *renderer, const char *archive, int *passed, int *failed)
{
    enum { WIDTH = 640, HEIGHT = 480 };
    static unsigned char pixels[WIDTH * HEIGHT * 4];
    uint8_t luma[16 * 256];
    texture *textures[GLR_SLOTS] = {[0x4a] = &white_texture};
    mech3d_part part = {.pos = {16397, 563, -27725}, .objtype = 0x800};
    mech3d model = {.parts = &part, .part_count = 1};
    prj_record record = {0};
    prj_archive *a = prj_open(archive, NULL, 0);
    glr_view camera;

    if (!a || prj_read_named(a, "POLY", "TLALUTCH", &record) != PRJ_OK ||
        wtb_parse(record.data, record.size, &part.model)) {
        fprintf(stderr, "Cannot load LUT1 chasm from %s\n", archive);
        (*failed)++;
        goto done;
    }
    /* In the DOSBox capture each LUMA row maps its pixels to 64 + row. */
    for (int i = 0; i < 16; i++) memset(luma + 256 * i, 64 + i, 256);
    luma[0] = 0;
    glr_set_dos(renderer, palette, luma);
    glr_default_view(&camera);
    camera.free_cam = 1;
    camera.vfov = 73.7398f;
    camera.eye[0] = 15900;
    camera.eye[1] = 782;
    camera.eye[2] = -26350;
    camera.dos_dir = 1;
    camera.dos_amb = 60;
    camera.dos_intensity = 70;
    camera.dos_lpos[0] = 100000;
    camera.dos_lpos[1] = 20000;
    camera.dos_fogdist = 400000;
    if (glr_set_mech(renderer, &model, palette, textures, 0, 0) < 0) {
        (*failed)++;
        goto done;
    }
    gpu_test_draw(renderer, &camera, WIDTH, HEIGHT);
    gpu_test_read_rgba(0, 0, WIDTH, HEIGHT, pixels);
    if (!gpu_test_ok()) {
        (*failed)++;
        goto done;
    }
    static const struct { int x, y, index; } samples[] = {
        {406, 341, 74},  /* shade 9.5 plus the span's half-level dither */
        {610, 339, 74}, {610, 341, 73}, {610, 345, 74}, {610, 350, 73},
        {630, 250, 73}, {632, 258, 74}, {633, 258, 73},
    };
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) {
        int index = pixels[((HEIGHT - 1 - samples[i].y) * WIDTH + samples[i].x) * 4];
        if (index != samples[i].index) {
            fprintf(stderr, "DOS LUT1 chasm pixel (%d, %d): palette %d, expected %d\n",
                    samples[i].x, samples[i].y, index, samples[i].index);
            (*failed)++;
        } else (*passed)++;
    }

done:
    wtb_free(&part.model);
    prj_record_free(&record);
    if (a) prj_close(a);
}

static void office_tower_windows(glr *renderer, const char *archive, int *passed, int *failed)
{
    enum { WIDTH = 1080, HEIGHT = 720, WINDOWS = 6, LAST_WALL = 27 };
    static unsigned char alone[WIDTH * HEIGHT * 4], wall[WIDTH * HEIGHT * 4], pal[256][3];
    static const struct { float offset, distance; } views[] = {
        {0, 9000}, {-50, 14000}, {0, 30000}, {-20, 65000}, {20, 65000}
    };
    static const struct { int first_window, wall; float x, z, yaw; } sides[] = {
        {20, 1, -1500, 6900, 180}, {8, 0, -1500, -6800, 0},
        {2, 26, 5600, 50, 270}, {14, 27, -8600, 50, 90}
    };
    static uint32_t texels[4] = {0xff000040, 0xff000040, 0xff000040, 0xff000040};
    texture glass = {0};
    texture *textures[GLR_SLOTS] = {0};
    prj_record record = {0};
    mech3d_part part = {0};
    mech3d model = {0};
    wtb_model tower = {0};
    wtb_object face;
    wtb_poly polys[WINDOWS + 1];
    glr_view camera;
    char error[256] = {0};
    prj_archive *a = prj_open(archive, error, sizeof error);

    if (!a || prj_read_named(a, "POLY", "S_1SMTWR", &record) != PRJ_OK ||
        wtb_parse(record.data, record.size, &tower) || tower.object_count != 1 ||
        tower.objects[0].poly_count <= LAST_WALL) {
        fprintf(stderr, "Cannot load the office tower from %s %s\n", archive, error);
        (*failed)++;
        goto done;
    }

    for (int i = 0; i < 16; i++) {
        pal[0xe0 + i][0] = 225;
        pal[0x40 + i][1] = 180;
    }
    glass.w = glass.h = 2;
    glass.rgba = texels;
    textures[13] = &glass;
    glr_set_titanium(renderer, NULL, NULL);
    glr_set_dos(renderer, pal, NULL);
    glr_set_environment(renderer, &glass, NULL, 1, 1);
    glr_default_view(&camera);
    camera.free_cam = 1;
    camera.vfov = 72;
    camera.dos_amb = 64;
    camera.eye[1] = 3000;
    camera.look_pitch = 8;

    face = tower.objects[0];
    part.model = tower;
    part.model.objects = &face;
    part.objtype = 0x200;
    part.has_rot = 1;
    part.rot[0] = part.rot[4] = part.rot[8] = 1;
    model.parts = &part;
    model.part_count = 1;

    const wtb_poly *authored = face.polys;
    for (size_t side = 0; side < sizeof sides / sizeof sides[0]; side++) {
        /* The east and west faces store their windows before the wall. */
        int wall_first = sides[side].wall < sides[side].first_window;
        polys[wall_first ? 0 : WINDOWS] = authored[sides[side].wall];
        memcpy(polys + wall_first, authored + sides[side].first_window, WINDOWS * sizeof *polys);
        for (size_t i = 0; i < sizeof views / sizeof views[0]; i++) {
            float yaw = sides[side].yaw + views[i].offset;
            float angle = yaw * 0.01745329252f;
            int visible = 0, missing = 0;
            camera.look_yaw = yaw;
            camera.eye[0] = sides[side].x - sinf(angle) * views[i].distance;
            camera.eye[2] = sides[side].z - cosf(angle) * views[i].distance;

            /* The same six authored windows are the reference. The glass wall
             * must not cover their interiors where they sit 1–7 cm in front. */
            face.polys = polys + wall_first;
            face.poly_count = WINDOWS;
            if (glr_set_mech(renderer, &model, pal, textures, 0, 0) < 0) { (*failed)++; break; }
            gpu_test_draw(renderer, &camera, WIDTH, HEIGHT);
            gpu_test_read_rgba(0, 0, WIDTH, HEIGHT, alone);

            face.polys = polys;
            face.poly_count = WINDOWS + 1;
            if (glr_set_mech(renderer, &model, pal, textures, 0, 0) < 0) { (*failed)++; break; }
            gpu_test_draw(renderer, &camera, WIDTH, HEIGHT);
            gpu_test_read_rgba(0, 0, WIDTH, HEIGHT, wall);

            for (int y = 2; y < HEIGHT - 2; y++) for (int x = 2; x < WIDTH - 2; x++) {
                int p = y * WIDTH + x;
                /* Allow the DOS span walk to snap edges differently after the
                 * small physical lift. An interior hole is a depth failure. */
                if (!window_pixel(alone, p) || !window_pixel(alone, p - 2) ||
                    !window_pixel(alone, p + 2) || !window_pixel(alone, p - 2 * WIDTH) ||
                    !window_pixel(alone, p + 2 * WIDTH)) continue;
                visible++;
                if (!window_pixel(wall, p)) missing++;
            }
            if (!gpu_test_ok() || visible < 1000 || missing) {
                fprintf(stderr, "Office tower at %.0f m, yaw %.0f lost %d of %d window pixels\n",
                        (double)views[i].distance / 100.0, (double)yaw, missing, visible);
                (*failed)++;
            } else (*passed)++;
        }
    }

    /* DOSBox capture of the whole tower at 220 m with FOG.TBL. The
     * second band from the bottom crosses a fog threshold between its
     * corners. Its upper rows use 0xed even with the wall behind it. */
    {
        enum { CAPTURE_W = 640, CAPTURE_H = 480 };
        uint8_t fog[16 * 256];
        for (int i = 0; i < 16 * 256; i++) fog[i] = (uint8_t)i;
        fog[0] = 1; /* mark the table as a fog palette */
        for (int i = 0xe0; i <= 0xef; i++) pal[i][0] = (uint8_t)i;
        glr_set_dos(renderer, pal, fog);
        glr_default_view(&camera);
        camera.free_cam = 1;
        camera.vfov = 73.7398f;
        camera.eye[0] = -1500;
        camera.eye[2] = 28900;
        camera.look_yaw = 180;
        camera.look_pitch = 15;
        camera.dos_amb = 95;
        camera.dos_dir = 1;
        camera.dos_lpos[1] = 20000;
        camera.dos_fogdist = 175000;
        face = tower.objects[0];
        if (glr_set_mech(renderer, &model, pal, textures, 0, 0) < 0) {
            (*failed)++;
            goto done;
        }
        gpu_test_draw(renderer, &camera, CAPTURE_W, CAPTURE_H);
        gpu_test_read_rgba(0, 0, CAPTURE_W, CAPTURE_H, alone);
        unsigned upper = alone[((CAPTURE_H - 1 - 223) * CAPTURE_W + 304) * 4];
        unsigned lower = alone[((CAPTURE_H - 1 - 274) * CAPTURE_W + 304) * 4];
        if (!gpu_test_ok() || upper != 0xed || lower != 0xec) {
            fprintf(stderr, "Office tower at 220 m: shades %#x/%#x, expected 0xed/0xec\n", upper, lower);
            (*failed)++;
        } else (*passed)++;
    }
done:
    wtb_free(&tower);
    prj_record_free(&record);
    if (a) prj_close(a);
}

int main(int argc, char **argv)
{
    static const int dimensions[2][2] = {{128,128}, {256,192}};
    SDL_Window *window;
    int context;
    glr *renderer;
    glr_view view;
    int mode, on, size, i, passed = 0, failed = 0;
    SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    window = SDL_CreateWindow("Mercs world fog fixture", MAX_W, MAX_H, SDL_WINDOW_HIDDEN);
    context = gpu_test_start();
    if (!context) {
        fprintf(stderr, "GPU device: %s\n", SDL_GetError());
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    renderer = glr_create();
    if (!renderer) { rb_quit(); SDL_DestroyWindow(window); SDL_Quit(); return 1; }
    for (i = 0; i < 256; i++) palette[i][0] = palette[i][1] = palette[i][2] = (unsigned char)i;
    white_texture.w = white_texture.h = 2;
    white_texture.rgba = white_pixels;
    slots[16] = &white_texture;
    glr_set_titanium(renderer, slots, NULL);
    glr_default_view(&view);
    view.free_cam = 1;
    view.vfov = 90;
    view.ambient = 1;
    view.bilinear = 0;
    view.sky_color[0] = 17.0f / 255;
    view.sky_color[1] = 23.0f / 255;
    view.sky_color[2] = 31.0f / 255;
    view.fog_color[0] = view.fog_color[1] = view.fog_color[2] = 0;
    for (mode = 1; mode <= 2; mode++) {
        view.ti_fog_vtx = mode;
        view.ti_fog[1] = mode == 2 ? 120.0f : 240.0f;
        view.ti_fog[2] = 1;
        for (on = 0; on <= 1; on++) {
            view.ti_fog[0] = (float)on;
            for (size = 0; size < 2; size++) {
                const int width = dimensions[size][0], height = dimensions[size][1];
                for (i = 0; i < (int)(sizeof clips / sizeof clips[0]); i++) {
                    const clip_fixture *fixture = &clips[i];
                    if (render(renderer, &view, fixture->original, 3, width, height, actual) < 0 ||
                        render(renderer, &view, fixture->clipped, fixture->clipped_count, width, height, expected) < 0) {
                        fprintf(stderr, "%s: GPU readback error\n", fixture->name); failed++; continue;
                    }
                    if (compare(fixture, mode, on, width, height)) passed++; else failed++;
                }
            }
        }
    }
    fog_goldens(renderer, &view, &passed, &failed);
    translated_clip(renderer, &view, &passed, &failed);
    height_goldens(renderer, &view, &passed, &failed);
    dos_far_polygons(renderer, &passed, &failed);
    dos_painter_depth(renderer, &passed, &failed);
    dos_texture_across_eye(renderer, &passed, &failed);
    dos_texture_span_edges(renderer, &passed, &failed);
    dos_shallow_texture_span(renderer, &passed, &failed);
    dos_flat_point_light(renderer, &passed, &failed);
    if (argc > 1) {
        dos_rec1_roof(renderer, argv[1], &passed, &failed);
        dos_lut1_chasm(renderer, argv[1], &passed, &failed);
        office_tower_windows(renderer, argv[1], &passed, &failed);
    }
    printf("Mercs world renderer: %d passed, %d failed\n", passed, failed);
    glr_destroy(renderer);
    rb_quit();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return failed ? 1 : 0;
}
