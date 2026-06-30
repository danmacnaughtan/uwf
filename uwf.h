/*
    uwf.h - interpret UW binary font files 

    https://wiki.ultimacodex.com/wiki/Ultima_Underworld_internal_formats#Font_files_.28.sys_extensions.29
    https://github.com/vividos/UnderworldAdventures/blob/main/uwadv/docs/uw-formats.txt
    ---------------------------------------------------------------------------
    Exerpt:
  
    > Fonts are stored in "font*.sys" files, and can be non-proportional (chars
    > can have different lengths). The header looks as this:
    >
    > 0000  Int16   unknown, always 1 (might be size of character width field)
    > 0002  Int16   size of single character, in bytes (=charsize)
    > 0004  Int16   width of the blank (space) character, in pixels
    > 0006  Int16   font height in pixels
    > 0008  Int16   width of a character row in bytes
    > 000A  Int16   maximum width of a character in pixels (=maxwidth)
    >
    > Then follow all bitmaps for each character. The number of chars can be
    > determined by (filelen-12) / (charsize+1). Bitmaps are stored as 1-bit
    > patterns, starting at the most significant bit in the current byte. When
    > a new line in character bitmap begins, remaining bits are unused and a new
    > byte in the file is taken.
    >
    > After 'charsize' number of bytes, there is another Int8 that says the width
    > for the current character in pixels.
    >
    > Note: at least the fonts "fontbig.sys" and "font5x6p.sys" contain overly
    > large characters, and for these the remaining bits at a line are used. The
    > maxwidth field should be corrected for loading.
*/

#ifndef UWF_H
#define UWF_H

#include <GL/gl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>

enum {
    uwf_off_unknown   = 0x00,
    uwf_off_charsize  = 0x02,
    uwf_off_spacesize = 0x04,
    uwf_off_height    = 0x06,
    uwf_off_rowsize   = 0x08,
    uwf_off_maxwidth  = 0x0A,
    uwf_off_chardata  = 0x0C,
};

static struct uwf_cfg_s {
    int sw, sh;
} uwf_cfg = { 100, 100 };

typedef struct {
    float h;
    int nchars;
    GLuint *textures;
    GLuint dlist_head;
} uwf_font_t;

typedef struct {
    int charsize, spacesize, height, rowsize, maxwidth;
} uwf_header_t;

typedef struct {
    int width, height;
    GLubyte *data;
} uwf_bmp_t;

typedef struct {
    int width, height;
    uwf_bmp_t bmp;
} uwf_glyph_t;

void uwf_init(int sw, int sh) {
    uwf_cfg.sw = sw, uwf_cfg.sh = sh;
}

/* get the bytes of the given file */
unsigned char *uwf_slurp(const char *path, size_t *n) {
    FILE *fd = fopen(path, "r");
    assert(fd && fseek(fd, 0, SEEK_END) == 0);
    *n = ftell(fd);
    unsigned char *data = malloc(*n);
    assert(data);
    rewind(fd);
    assert(fread(data, sizeof(unsigned char), *n, fd) == *n);
    fclose(fd);
    return data;
}

/* get the first power of 2 >= the given int */
unsigned int uwf_next_p2(unsigned int a) {
    unsigned int rval = 1;
    while (rval < a)
        rval <<= 1;
    return rval;
}

#define uwf_extract_header(lvalue, offset, fdata) { \
    lvalue |= (*(fdata + offset));                  \
    lvalue |= (*(fdata + offset + 1)) << 8;         \
}

/* parse the font metadata from file header */
uwf_header_t uwf_parse_header(const unsigned char *fdata) {
    uwf_header_t header = {0};
    uwf_extract_header(header.charsize, uwf_off_charsize, fdata);
    uwf_extract_header(header.spacesize, uwf_off_spacesize, fdata);
    uwf_extract_header(header.height, uwf_off_height, fdata);
    uwf_extract_header(header.rowsize, uwf_off_rowsize, fdata);
    uwf_extract_header(header.maxwidth, uwf_off_maxwidth, fdata);
    //printf("header: ");
    //printf("charsize=%d, spacesize=%d, height=%d, rowsize=%d, maxwidth=%d\n",
    //        header.charsize, header.spacesize, header.height,
    //        header.rowsize, header.maxwidth);
    return header;
}

void uwf_load_glyphs(uwf_glyph_t *glyphs, int nchars,
        uwf_header_t hdr, unsigned char *fdata) {
    /* interpret the size we need for our texture bitmap */
    int bw = hdr.rowsize * 8;
    int bh = uwf_next_p2(hdr.height);
    /* parse the character data */
    unsigned char *cdata = fdata + uwf_off_chardata;
    for (int c = 0; c < nchars; ++c) {
        uwf_glyph_t *glyph = &glyphs[c];
        /* using a two channel bitmap (luminosity and alpha) */
        glyph->bmp.width = bw;
        glyph->bmp.height = bh;
        glyph->bmp.data = calloc(bw*bh*2, sizeof(GLubyte));
        assert(glyph->bmp.data);
        /* read the file data for the current char */
        for (int row = 0; row < hdr.height; ++row) {
            int x = 0; /* dst x index */
            for (int col = 0; col < hdr.rowsize; ++col) {
                for (int bit = 8; bit > 0; --bit) {
                    GLubyte val = ((*cdata) >> (bit-1)) & 1;
                    val = val ? 255 : 0;
                    glyph->bmp.data[(row * bw + x)*2] = val;
                    glyph->bmp.data[(row * bw + x)*2+1] = val;
                    x++;
                }
                cdata++;
            }
        }
        /* read the width of the char */
        glyph->width = *(cdata++);
        glyph->height = hdr.height;
    }
}

void uwf_print_glyphs(uwf_glyph_t *glyphs, int nchars) {
    for (int c = 0; c < nchars; ++c) {
        uwf_glyph_t *glyph = &glyphs[c];
        printf("displaying char: %c\n", c);
        printf("width=%d\n", glyph->width);
        for (int y = 0; y < glyph->bmp.width; ++y) {
            for (int x = 0; x < glyph->bmp.width*2; x+=2) {
                GLuint b = glyph->bmp.data[y * (glyph->bmp.width*2) + x];
                printf("%c", b ? '#' : '.');
            }
            printf("\n");
        }
    }
}

uwf_font_t *uwf_font_create(uwf_header_t hdr, int nchars) {
    uwf_font_t *font = malloc(sizeof(uwf_font_t));
    assert(font);
    font->h = hdr.height;
    font->nchars = nchars;
    font->textures = malloc(sizeof(GLuint)*nchars);
    assert(font->textures);
    glGenTextures(nchars, font->textures);
    font->dlist_head = glGenLists(nchars);
    return font;
}

void uwf_font_free(uwf_font_t *font) {
    glDeleteLists(font->dlist_head, font->nchars);
    glDeleteTextures(font->nchars, font->textures);
    free(font->textures);
    free(font);
}

void uwf_generate_font(uwf_font_t *font, uwf_glyph_t *glyphs) {
    for (int c = 0; c < font->nchars; ++c) {
        uwf_glyph_t *glyph = &glyphs[c];
        /* setup texture params */
        glBindTexture(GL_TEXTURE_2D, font->textures[c]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        /* create the texture */
        /* using GL_LUMINANCE_ALPHA to indicate we are using 2 channel data */
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, glyph->bmp.width, glyph->bmp.height,
                0, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, glyph->bmp.data);
        /* create the display list */
        glNewList(font->dlist_head+c, GL_COMPILE);
        glBindTexture(GL_TEXTURE_2D, font->textures[c]);
        glPushMatrix();
        glBegin(GL_QUADS);
        glTexCoord2d(0, 0); glVertex3f(0, glyph->bmp.height, 0);
        glTexCoord2d(0, 1); glVertex3f(0, 0, 0);
        glTexCoord2d(1, 1); glVertex3f(glyph->bmp.width, 0, 0);
        glTexCoord2d(1, 0); glVertex3f(glyph->bmp.width, glyph->bmp.height, 0);
        glEnd();
        glPopMatrix();
        /* move to the next character position */
        glTranslatef(glyph->width, 0, 0);
        /* increment the raster position as if we were a bitmap font--for
         * calculating the text length */
        glBitmap(0, 0, 0, 0, glyph->width, 0, NULL);
        /* finish the display list */
        glEndList();
    }
}

uwf_font_t *uwf_load(const char *path) {
    /* load the raw file bytes */
    size_t flen = 0;
    unsigned char *fdata = uwf_slurp(path, &flen);
    assert(fdata && flen > 0);
    /* load the file header data */
    uwf_header_t hdr = uwf_parse_header(fdata);
    /* parse the number of characters in the file */
    int nchars = (flen - uwf_off_chardata) / (hdr.charsize + 1);
    /* define glyph array--index is the ascii char */
    uwf_glyph_t *glyphs = calloc(nchars, sizeof(uwf_glyph_t));
    assert(glyphs);
    /* load the glyph array */
    uwf_load_glyphs(glyphs, nchars, hdr, fdata);
    /* test */
    //uwf_print_glyphs(glyphs, nchars);
    /* prepare the font artifact */
    uwf_font_t *font = uwf_font_create(hdr, nchars);
    uwf_generate_font(font, glyphs);
    /* cleanup */
    for (int c = 0; c < nchars; ++c)
        free(glyphs[c].bmp.data);
    free(glyphs);
    free(fdata);
    return font;
}

#define uwf_printf(f, x, y, s, ...) {         \
    char *str;                                \
    if (asprintf(&str, (s), __VA_ARGS__) < 0) \
        abort();                              \
    uwf_print(f, x, y, str);                  \
    free(str);                                \
}

float uwf_print(const uwf_font_t *font, float x, float y, const char *s) {
    if (!s)
        return 0;

    GLuint dlist = font->dlist_head;
    float h = font->h;

    glPushAttrib(GL_LIST_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_TEXTURE_2D);
    glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glListBase(dlist);

    glPushMatrix();
    glTranslatef(x, (uwf_cfg.sh - h - y), 0);

    glRasterPos2f(0, 0); /* for determining length of text */
    glCallLists(strlen(s), GL_UNSIGNED_BYTE, s);
    float rpos[4];
    glGetFloatv(GL_CURRENT_RASTER_POSITION, rpos);
    float len = fabs(x - rpos[0]); /* assuming no rotations have occurred */

    glPopMatrix();

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glPopAttrib();

    return len;
}

#endif /* UWF_H */
