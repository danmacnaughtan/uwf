/* uwf-make.c
 * Make bitmap font for raylib from the original Underworld font files
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <GL/gl.h>
#include <GL/glut.h>
#include "uwf.h"

enum { DEFAULT_SW = 128, DEFAULT_SH = 128, DEFAULT_YOFF = 0 };

struct {
    uwf_font_t *f;
    char *fname;
    int sw, sh, yoff;
} state = {0};

#define SW state.sw
#define SH state.sh
#define YOFF state.yoff

#define help_usage fprintf(stderr,                      \
        "Usage: %s [-s SIZE] [-y YOFF] [PATH]\n"        \
        "Options:\n"                                    \
        "\t-s\tsize of out image WxH (e.g., 256x256)\n" \
        "\t-y\ty offset\n",                             \
        argv[0])

char *parse_fname(const char *path) {
    char *s, *token, *last, *saveptr;
    s = last = saveptr = NULL;
    for (s = strdup(path);; s = NULL) {
        token = strtok_r(s, "/", &saveptr);
        if (token == NULL) break;
        last = token;
    }
    token = strtok_r(last, ".", &saveptr);
    free(s);
    return token;
}

/* write pixel buffer to file in PPM format */
void ppm(const char *path, unsigned char *pixels, int w, int h, int ps) {
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6\n");
    fprintf(f, "%d %d\n", w, h);
    fprintf(f, "255\n");
    for (int y = h-1; y >= 0; --y) {
        for (int x = 0; x < w; ++x) {
            unsigned char r = pixels[y * w*ps + x*ps];
            unsigned char g = pixels[y * w*ps + x*ps + 1];
            unsigned char b = pixels[y * w*ps + x*ps + 2];
            fputc(r, f), fputc(g, f), fputc(b, f);
        }
    }
    fclose(f);
}

void capture(void) {
    char path[256];
    assert(strlen(state.fname) <= 256 && "fname is pretty big...");
    snprintf(path, sizeof(path), "%s.ppm", parse_fname(state.fname));
    int bufsize = SW*SH*4;
    unsigned char *pixels = calloc(bufsize, sizeof(unsigned char));
    assert(pixels && "out of memory");
    glReadPixels(0, 0, SW, SH, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    ppm(path, pixels, SW, SH, 4);
    printf("captured: %s\n", path);
    free(pixels);
}

void display(void) {
    glClearColor(1.0, 0.0, 1.0, 1.0); /* magenta */
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glColor3f(1, 1, 1);
    float x = 1, y = 1;
    for (int c = 32; c < 127; ++c) {
        char s[2] = {c, 0};
        /* render invisible char to get offset  */
        glColor3f(1, 0, 1); /* magenta */
        float offset = uwf_print(state.f, x, y+YOFF, s);
        /* render a character background color; this is what we will be able
         * to turn to alpha in post */
        glPushMatrix();
        glTranslatef(x, SH - state.f->h - y, 0);
        glColor3f(1, 0, 0); /* red */
        glBegin(GL_POLYGON);
            glVertex3f(0, state.f->h, 0);
            glVertex3f(0, 0, 0);
            glVertex3f(offset, 0, 0);
            glVertex3f(offset, state.f->h, 0);
        glEnd();
        glPopMatrix();
        /* render the character */
        glColor3f(1, 1, 1);
        uwf_print(state.f, x, y+YOFF, s);
        /* update next character position */
        x += offset + 1;
        if (x + (offset*1.5) >= SW)
            y += state.f->h + 1, x = 1;
    }
    glFlush();
    capture();
    exit(0);
}

void parse_args(int argc, char **argv) {
    char *save = NULL;
    int c = 0; /* current opt char */
    int n = 0; /* n possible additional opt args */
    opterr = 0;
    while((c = getopt(argc, argv, "hs:y:")) != -1) {
        switch (c) {
            case 'h': help_usage; exit(1);
            case 's': SW = atoi(strtok_r(optarg, "x", &save)), SH = atoi(optarg), n += 2; break;
            case 'y': YOFF = atoi(optarg), n+=2; break;
            case '?':
                if (optopt == 's' || optopt == 'y')
                    fprintf(stderr, "Option -%c requires an argument.\n", optopt);
                else if (isprint(optopt))
                    fprintf(stderr, "Unknown option `-%c`.\n", optopt);
                else
                    fprintf(stderr, "Unknown option character '\\x%x'.\n", optopt);
                help_usage, exit(1);
            default: abort();
        }
    }
    if (!SW || !SH) SW = DEFAULT_SW, SH = DEFAULT_SH;
    if (!YOFF) YOFF = DEFAULT_YOFF;
    /* positional arg is font path */
    if (argc != 2 + n)
        fprintf(stderr, "Missing font path arg\n"), help_usage, exit(1);
    state.fname = argv[argc-1];
}

int main(int argc, char** argv) {
    parse_args(argc, argv);
    /* setup glut; using opengl v1 api */
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_SINGLE | GLUT_RGBA);
    glutInitWindowSize(SW, SH);
    glutInitWindowPosition(0, 0);
    glutCreateWindow("uwf-make");
    /* rendering mode */
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, SW, 0, SH, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    /* load target font */
    uwf_init(SW, SH);
    state.f = uwf_load(state.fname);
    /* start */
    glutDisplayFunc(display), glutMainLoop();
    return 0;
}
