/* Synthetic original-binary decisions and real GPU ground regressions. */
#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif
#include "sdl3_test.h"
#include "gpu_test.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "glr.h"
#include "mercs_ground_original.h"

static int passed, failed;
static void check(int condition, const char *name)
{
    if (condition) passed++;
    else { fprintf(stderr, "FAIL: %s\n", name); failed++; }
}
static void originals(void)
{
    size_t i;
    for (i = 0; i < sizeof original_ground_grid / sizeof original_ground_grid[0]; i++) {
        int32_t tiles[4][2];
        check(mercs_ground_tiles(original_ground_grid[i].x,original_ground_grid[i].z,
                                original_ground_grid[i].side,tiles)==4 &&
              memcmp(tiles,original_ground_grid[i].tiles,sizeof tiles)==0, "executed original DOS ground grid");
    }
    for (i = 0; i < sizeof original_ground_shade / sizeof original_ground_shade[0]; i++)
        check(mercs_ground_shade(original_ground_shade[i].ambient,original_ground_shade[i].delta,
              original_ground_shade[i].near_cm,original_ground_shade[i].far_cm,original_ground_shade[i].first,
              original_ground_shade[i].depth)==original_ground_shade[i].value, "executed original DOS ground shade");
}

static int read_ground(glr *r, glr_view *v, int x, int y)
{
    unsigned char p[4];
    gpu_test_draw(r,v,320,320);
    gpu_test_read_rgba(x, y, 1, 1, p);
    if (!gpu_test_ok() || p[0]!=p[1] || p[1]!=p[2] || p[3]!=255) return -1000;
    return p[0];
}

static void dos_shadows(glr *r)
{
    uint8_t palette[256][3], luma[16 * 256];
    wtb_vertex vertices[4] = {
        {.x = -400, .y = 2000, .z = 400}, {.x = 400, .y = 2000, .z = 400},
        {.x = 400, .y = 2000, .z = -400}, {.x = -400, .y = 2000, .z = -400},
    };
    wtb_poly polygon = {.color = 0x20, .n = 4, .idx = {0, 1, 2, 3}};
    wtb_object object = {.verts = vertices, .vert_count = 4, .polys = &polygon, .poly_count = 1};
    mech3d_part casters[2] = {
        {.model = {.objects = &object, .object_count = 1}, .pos = {-300, 0, 0}, .casts = 1},
        {.model = {.objects = &object, .object_count = 1}, .pos = {300, 0, 0}, .casts = 1},
    };
    mech3d actors = {.parts = casters, .part_count = 2};
    texture *slots[GLR_SLOTS] = {0};
    glr_view view;
    for (int i = 0; i < 256; i++) {
        memset(palette[i], i, 3);
        for (int shade = 0; shade < 16; shade++) luma[shade * 256 + i] = (uint8_t)i;
    }
    luma[7 * 256 + 208] = 188;
    luma[7 * 256 + 188] = 77;
    glr_set_dos(r, palette, luma);
    glr_set_dos_shadow(r, 7);
    check(glr_set_actors(r, &actors, palette, slots, 0, 0) == 0, "projected shadow geometry loads");
    glr_default_view(&view);
    view.free_cam = 1;
    view.vfov = 90;
    view.eye[1] = 1000;
    view.look_pitch = -90;
    view.dos_ground_index = 208;
    check(read_ground(r, &view, 220, 160) == 188, "one DOS shadow applies the selected LUMA row once");
    check(read_ground(r, &view, 160, 160) == 77, "two DOS shadows remap the previous shadow's palette index");
    check(read_ground(r, &view, 290, 160) == 208, "ground beyond the projected shadow keeps its original index");
    view.no_shadows = 1;
    check(read_ground(r, &view, 160, 160) == 208, "the Shadows switch skips the palette remap");

    mech3d hidden = {0};
    check(glr_set_actors(r, &hidden, palette, slots, 0, 0) == 0, "hide the caster's visible model");
    glr_add_dos_shadow_caster(r, &casters[0], 0.0f);
    uint32_t tile = 0xff00002a;
    texture ground_tile = {.w = 1, .h = 1, .rgba = &tile};
    mercs_ground ground = {.mode = 1, .size = 320000, .repeats = {117, 117}, .clip = {2500, 20000, 50000}};
    glr_set_mercs_ground(r, &ground_tile, &ground);
    view.no_shadows = 0;
    rb_frame(320, 320);
    rb_target(0);
    glr_draw_rect(r, &view, 10, 10, 160, 160);
    unsigned char center[4], outside[4];
    gpu_test_read_rgba(90, 90, 1, 1, center);
    gpu_test_read_rgba(164, 90, 1, 1, outside);
    if (center[0] != 0 || outside[0] != 208)
        fprintf(stderr, "DOS inset shadow: center %u, outside %u\n", center[0], outside[0]);
    check(gpu_test_ok() && center[0] == 0 && outside[0] == 208,
          "DOS inset paints the hidden unit's solid shadow on flat ground");
    glr_set_mercs_ground(r, NULL, NULL);
}

static int original_fog(int mode, int depth, int z)
{
    size_t i;
    for (i=0;i<sizeof original_ground_fog/sizeof original_ground_fog[0];i++)
        if (original_ground_fog[i].depth==depth && original_ground_fog[i].z==z &&
            original_ground_fog[i].y==0 && original_ground_fog[i].camera==1)
            return mode==2 ? original_ground_fog[i].dedicated : original_ground_fog[i].titanium;
    return -10000;
}

static void accelerated(glr *r, glr_view *v, texture *white, mercs_ground *ground)
{
    size_t i;
    int mode;
    for (mode=2;mode<=3;mode++) {
        ground->mode=mode; ground->size=mode==2?320000:640000;
        glr_set_mercs_ground(r,white,ground);
        v->ti_fog_vtx=mode==2?2:1; v->look_pitch=-90;
        for (i=0;i<sizeof original_ground_fog/sizeof original_ground_fog[0];i++) {
            int got,want;
            /* Beyond all dedicated bands / native far is a geometry case,
             * not a uniform-plane fog fixture. */
            if (original_ground_fog[i].depth>=20000) continue;
            v->eye[1]=original_ground_fog[i].depth==60?60.1f:original_ground_fog[i].depth;
            v->ti_fog[0]=1; v->ti_fog[1]=original_ground_fog[i].z; v->ti_fog[2]=original_ground_fog[i].camera;
            v->ti_fog_height[0]=original_ground_fog[i].y; v->ti_fog_height[1]=original_ground_fog[i].minimum;
            want=mode==2?original_ground_fog[i].dedicated:original_ground_fog[i].titanium;
            got=read_ground(r,v,160,160);
            if (abs(got-want)>1) fprintf(stderr,"mode%d original-fog%zu depth%g got%d wanted%d\n",mode,i,(double)v->eye[1],got,want);
            check(abs(got-want)<=1,"GPU ground original fog byte / H(0) / camera factor");
        }
    }
    /* At a45-degree downward camera, depth(y)=sqrt(2)*height/(1-NDCy).
     * Screen-linear interpolation between executed-original endpoint bytes
     * is an independent reference. A per-fragment reciprocal/linear fog
     * curve produces substantially different pixels and fails these checks. */
    v->eye[1]=1000; v->look_pitch=-45;
    v->ti_fog[0]=1; v->ti_fog[2]=1; v->ti_fog_height[0]=0;
    for (mode=2;mode<=3;mode++) {
        static const int sample_y[]={16,32,60,120,160,230,300};
        ground->mode=mode; ground->size=mode==2?320000:640000;
        glr_set_mercs_ground(r,white,ground);
        v->ti_fog_vtx=mode==2?2:1; v->ti_fog[1]=mode==2?1000:4000;
        for (i=0;i<sizeof sample_y/sizeof sample_y[0];i++) {
            const float sy=(2.0f*sample_y[i]+1)/320-1;
            const float d=sqrtf(2.0f)*1000/(1-sy);
            int lo,hi,a,b,got,want;
            float yl,yh,t;
            if (mode==2) {
                if (d<1250) {lo=60;hi=1250;}
                else if (d<2500) {lo=1250;hi=2700;}
                else if (d<11250) {lo=2500;hi=11250;}
                else {lo=11250;hi=20000;}
            } else {
                if (d<2500) {lo=60;hi=2500;}
                else if (d<8000) {lo=2500;hi=8000;}
                else {lo=8000;hi=10000000;}
            }
            a=original_fog(mode,lo,(int)v->ti_fog[1]); b=original_fog(mode,hi,(int)v->ti_fog[1]);
            yl=1-sqrtf(2.0f)*1000/lo; yh=1-sqrtf(2.0f)*1000/hi;
            t=(sy-yl)/(yh-yl); want=(int)lroundf(a+(b-a)*t);
            got=read_ground(r,v,160,sample_y[i]);
            if (abs(got-want)>2) fprintf(stderr,"mode%d band%d..%d depth%.2f got%d expected%d\n",mode,lo,hi,(double)d,got,want);
            check(abs(got-want)<=2,"GPU original ground bands interpolate fog in screen space");
        }
    }
}

static void dos(glr *r, glr_view *v, mercs_ground *ground)
{
    unsigned char palette[256][3],luma[4096];
    uint32_t p=0xff00002au;
    texture indexed;
    int i,j;
    static const struct {int height,ambient,delta,expected;} cases[]={
        {1000,0,0,10},{1000,40,40,170},{1000,50,70,42},
        {10000,40,40,122},{19000,40,40,42},{1000,-10,0,10}
    };
    memset(&indexed,0,sizeof indexed); indexed.w=indexed.h=1; indexed.rgba=&p;
    for (i=0;i<256;i++) {
        palette[i][0]=palette[i][1]=palette[i][2]=(unsigned char)i;
        for (j=0;j<16;j++) luma[j*256+i]=(unsigned char)(j==15?i:j*16+i%16);
    }
    glr_set_dos(r,palette,luma);
    ground->mode=1; ground->size=320000; ground->repeats[0]=ground->repeats[1]=117.1875f;
    v->look_pitch=-90; v->ti_fog[0]=0; v->ti_light=0;
    for (i=0;i<(int)(sizeof cases/sizeof cases[0]);i++) {
        int got;
        ground->delta=cases[i].delta;
        glr_set_mercs_ground(r,&indexed,ground);
        v->eye[1]=(float)cases[i].height; v->dos_amb=(float)cases[i].ambient;
        got=read_ground(r,v,160,160);
        if (got!=cases[i].expected) fprintf(stderr,"DOS ground case%d got%d expected%d\n",i,got,cases[i].expected);
        check(got==cases[i].expected,"DOS texture uses original ground LUMA shade");
    }
    v->notex_world=1;
    check(read_ground(r,v,160,160)==208,"DOS TERRAIN TEXTURES off retains palette ground");
    v->notex_world=0; v->flat_ground=1;
    check(read_ground(r,v,160,160)==208,"DOS flat ground setting retains palette ground");
    v->flat_ground=0;
    /* Four indices must survive sampling and LUMA independently. */
    {
        uint32_t checker[4]={0xff00002au,0xff00002bu,0xff00002cu,0xff00002du};
        unsigned char first[320*320*4],second[320*320*4];
        int seen[4]={0},different=0;
        indexed.w=indexed.h=2; indexed.rgba=checker;
        ground->size=3200; ground->repeats[0]=ground->repeats[1]=16; ground->delta=40;
        glr_set_mercs_ground(r,&indexed,ground);
        v->eye[0]=1234;v->eye[2]=2345;v->eye[1]=1000;v->dos_amb=40;
        gpu_test_draw(r,v,320,320);gpu_test_read_rgba(0, 0, 320, 320, first);
        v->eye[0]+=200; /* exactly one world-anchored texture period */
        gpu_test_draw(r,v,320,320);gpu_test_read_rgba(0, 0, 320, 320, second);
        for (i=0;i<320*320;i++) {
            int c=first[i*4]-170;
            if (c>=0&&c<4) seen[c]++;
            if (memcmp(first+i*4,second+i*4,4)!=0) different++;
        }
        for (i=0;i<4;i++) check(seen[i]>1000,"DOS indexed checker texels remain distinct");
        check(different<320,"ground UV remains world anchored after camera translation");
    }
    glr_set_mercs_ground(r,NULL,NULL);
    check(read_ground(r,v,160,160)==208,"clearing scene removes previous textured ground");
    v->look_pitch = 0;
    v->dos_band = 35;
    v->dos_sky_index = 96;
    check(read_ground(r, v, 160, 159) == 126, "DOS haze includes the level horizon row");
    check(read_ground(r, v, 160, 158) == 208, "DOS flat ground starts below the horizon row");
    check(read_ground(r, v, 160, 194) == 97 && read_ground(r, v, 161, 194) == 96,
          "DOS haze dithers from the top edge");

    /* BET1's MCGA view stores horizontal and vertical focal values of
     * 10485760 and 8738080 in 16.16, with a center at (160, 100). */
    v->dos_resolution = 320;
    v->vfov = 73.74f;
    v->eye[0] = v->eye[1] = v->eye[2] = 0;
    gpu_test_draw(r, v, 320, 200);
    int x, y, z;
    const float point[3] = {1000, 1000, -5000};
    check(glr_dos_project(r, point, &x, &y, &z) == 1 && x == 192 && y == 72 && z == 20000,
          "MCGA world markers use the original anisotropic 320 x 200 projection");
    check(glr_dos_project(r, (float[3]){0, 0, -82}, &x, &y, &z) == 1 &&
          glr_dos_project(r, (float[3]){0, 0, -81}, &x, &y, &z) == 0,
          "MCGA camera markers use the original 81 cm near plane");

    wtb_vertex star = {.x = 1000, .y = 1000, .z = 5000};
    wtb_poly point_face = {.color = 0x0550, .n = 1, .idx = {0}};
    wtb_object sky = {.verts = &star, .vert_count = 1, .polys = &point_face, .poly_count = 1};
    mech3d_part stars = {.model = {.objects = &sky, .object_count = 1}};
    mech3d one_star = {.part_count = 1, .parts = &stars};
    texture *slots[GLR_SLOTS] = {0};
    check(glr_set_mech(r, &one_star, palette, slots, 0, 0) == 0,
          "single-corner DOS sky face loads");
    unsigned char area[3 * 3 * 4];
    gpu_test_draw(r, v, 320, 200);
    gpu_test_read_rgba(191, 125, 3, 3, area);
    int matching = 0;
    for (int i = 0; i < 9; i++) matching += area[i * 4] == 85;
    check(gpu_test_ok() && matching == 1 && area[4 * 4] == 85,
          "MCGA star covers one pixel at the original world projection");
    v->dos_resolution = 1024;
    gpu_test_draw(r, v, 1024, 768);
    check(glr_dos_project(r, (float[3]){0, 0, -258}, &x, &y, &z) == 1 &&
          glr_dos_project(r, (float[3]){0, 0, -257}, &x, &y, &z) == 0,
          "XGA camera markers use the original 257 cm near plane");
    gpu_test_read_rgba(613, 484, 3, 3, area);
    matching = 0;
    for (int i = 0; i < 9; i++) matching += area[i * 4] == 85;
    check(gpu_test_ok() && matching == 1 && area[4 * 4] == 85,
          "XGA star covers the same single pixel as the original");

    /* BET1's rear/down camera uses a 103 x 80 viewport at 2x zoom.
     * Its horizontal focal length is 102 and its near plane is 52 cm. */
    star = (wtb_vertex){.x = 40, .y = 10, .z = 100};
    glr_view inset = *v;
    inset.dos_resolution = 0;
    inset.vfov = 41.11209f;
    check(glr_set_mech(r, &one_star, palette, slots, 0, 0) == 0, "DOS inset point loads");
    rb_frame(160, 120);
    rb_target(0);
    glr_draw_rect(r, &inset, 20, 30, 103, 80);
    unsigned char pixel[4];
    gpu_test_read_rgba(112, 79, 1, 1, pixel);
    check(gpu_test_ok() && pixel[0] == 85, "DOS inset uses the original width and near plane");
    gpu_test_read_rgba(22, 107, 1, 1, pixel);
    check(gpu_test_ok() && pixel[0] > 110 && pixel[0] < 120, "DOS inset uses the main display's haze thickness");
    uint32_t zoom;
    glr_dos_view(r, &zoom, &x, &y);
    check(zoom == 33554432 && x == 1024 && y == 768, "DOS inset preserves the main HUD projection");

    mech3d no_stars = {0};
    glr_set_mech(r, &no_stars, palette, slots, 0, 0);
}

int main(void)
{
    SDL_Window *window; int context; glr *r; glr_view v;
    uint32_t pixel=0xffffffffu; texture white; mercs_ground ground;
    originals(); SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    window=SDL_CreateWindow("Mercs original ground", 320, 320, SDL_WINDOW_HIDDEN);
    context = gpu_test_start();
    if (!context) {fprintf(stderr,"GPU: %s\n",SDL_GetError());return 1;}
    r=glr_create(); if(!r)return 1;
    memset(&white,0,sizeof white);white.w=white.h=1;white.rgba=&pixel;
    memset(&ground,0,sizeof ground);ground.repeats[0]=ground.repeats[1]=117;
    ground.clip[0]=2500;ground.clip[1]=20000;ground.clip[2]=50000;
    glr_set_environment(r,&white,NULL,1,1);
    glr_default_view(&v);v.free_cam=1;v.vfov=90;v.ambient=1;v.bilinear=0;
    v.eye[0]=12345;v.eye[2]=-6789;v.ti_light=1;v.ti_gnd[0]=v.ti_gnd[1]=v.ti_gnd[2]=1;
    v.fog_color[0]=v.fog_color[1]=v.fog_color[2]=0;
    accelerated(r,&v,&white,&ground);dos(r,&v,&ground);dos_shadows(r);
    glr_destroy(r);rb_quit();SDL_DestroyWindow(window);SDL_Quit();
    printf("Mercs ground: %d passed, %d failed\n",passed,failed);
    return failed?1:0;
}
