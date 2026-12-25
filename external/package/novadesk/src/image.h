/*
 * image.h - a small, self-contained BMP loader + nearest-neighbor
 * image scaler, used for novadesk's "Set Wallpaper" feature and for
 * thumbnailing images in the file manager.
 *
 * Deliberately supports only uncompressed (BI_RGB) 24bpp and 32bpp
 * BMP, both row orders. That's a narrow format on purpose: rather
 * than hand-write (and risk subtly breaking) a JPEG/PNG/GIF decoder
 * I have no way to test against real files of those formats in this
 * sandbox, novadesk converts anything else to BMP first with the
 * `img2wallpaper` helper script (netpbm, included in the Buildroot
 * config) before handing it to this loader - see README.
 *
 * This loader itself WAS tested offline against real .bmp files
 * written by Pillow (24bpp, bottom-up, row-padded) - see
 * novadesk_test.c's image-loading scene.
 */
#ifndef NOVA_IMAGE_H
#define NOVA_IMAGE_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include "render.h"

typedef struct {
    int w, h;
    uint32_t *pix; /* 0x00RRGGBB, top-down row order, same as Canvas */
} Image;

static inline uint32_t img__rd_u16(const uint8_t *p) { return p[0] | (p[1] << 8); }
static inline uint32_t img__rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline int32_t img__rd_i32(const uint8_t *p) { return (int32_t)img__rd_u32(p); }

/* returns 1 on success, 0 on failure (and prints why to stderr) */
static inline int image_load_bmp(const char *path, Image *out) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "image_load_bmp: %s: %s\n", path, strerror(errno)); return 0; }

    uint8_t hdr[54];
    if (fread(hdr, 1, 54, f) != 54 || hdr[0] != 'B' || hdr[1] != 'M') {
        fprintf(stderr, "image_load_bmp: %s: not a BMP file\n", path);
        fclose(f);
        return 0;
    }

    uint32_t data_offset = img__rd_u32(hdr + 10);
    uint32_t dib_size    = img__rd_u32(hdr + 14);
    int32_t  width       = img__rd_i32(hdr + 18);
    int32_t  height_raw   = img__rd_i32(hdr + 22);
    uint16_t bpp         = (uint16_t)img__rd_u16(hdr + 28);
    uint32_t compression = img__rd_u32(hdr + 30);

    if (dib_size < 40 || (bpp != 24 && bpp != 32) || compression != 0 /* BI_RGB */) {
        fprintf(stderr, "image_load_bmp: %s: unsupported BMP variant (bpp=%u comp=%u) - "
                        "convert it first with img2wallpaper\n", path, bpp, compression);
        fclose(f);
        return 0;
    }

    int bottom_up = height_raw > 0;
    int height = bottom_up ? height_raw : -height_raw;
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192) {
        fprintf(stderr, "image_load_bmp: %s: bad dimensions %dx%d\n", path, width, height);
        fclose(f);
        return 0;
    }

    int bytes_per_px = bpp / 8;
    size_t row_bytes_raw = (size_t)width * bytes_per_px;
    size_t row_stride = (row_bytes_raw + 3) & ~(size_t)3; /* BMP rows pad to 4 bytes */

    uint8_t *rowbuf = malloc(row_stride);
    uint32_t *pix = malloc((size_t)width * height * sizeof(uint32_t));
    if (!rowbuf || !pix) {
        fprintf(stderr, "image_load_bmp: out of memory\n");
        free(rowbuf); free(pix); fclose(f);
        return 0;
    }

    if (fseek(f, (long)data_offset, SEEK_SET) != 0) {
        fprintf(stderr, "image_load_bmp: %s: bad data offset\n", path);
        free(rowbuf); free(pix); fclose(f);
        return 0;
    }

    for (int row = 0; row < height; row++) {
        if (fread(rowbuf, 1, row_stride, f) != row_stride) {
            fprintf(stderr, "image_load_bmp: %s: truncated pixel data\n", path);
            free(rowbuf); free(pix); fclose(f);
            return 0;
        }
        int dst_row = bottom_up ? (height - 1 - row) : row;
        for (int x = 0; x < width; x++) {
            uint8_t *p = rowbuf + (size_t)x * bytes_per_px;
            uint8_t b = p[0], g = p[1], r = p[2]; /* BMP stores BGR(A) */
            pix[dst_row * width + x] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
    }

    fclose(f);
    free(rowbuf);
    out->w = width;
    out->h = height;
    out->pix = pix;
    return 1;
}

/* writes a plain uncompressed 24bpp BI_RGB BMP (bottom-up, the most
 * common/compatible row order) from a Canvas - the counterpart to
 * image_load_bmp, used by "Set as Wallpaper" to persist the chosen
 * background across reboots. Returns 1 on success, 0 on failure. */
static inline int image_save_bmp(const char *path, const Canvas *c) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "image_save_bmp: %s: %s\n", path, strerror(errno)); return 0; }

    int w = c->w, h = c->h;
    size_t row_bytes = (size_t)w * 3;
    size_t row_stride = (row_bytes + 3) & ~(size_t)3;
    size_t pixel_data_size = row_stride * (size_t)h;
    uint32_t file_size = (uint32_t)(54 + pixel_data_size);

    uint8_t hdr[54] = {0};
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = file_size & 0xff; hdr[3] = (file_size >> 8) & 0xff;
    hdr[4] = (file_size >> 16) & 0xff; hdr[5] = (file_size >> 24) & 0xff;
    hdr[10] = 54; /* data offset */
    hdr[14] = 40; /* DIB header size */
    hdr[18] = w & 0xff; hdr[19] = (w >> 8) & 0xff; hdr[20] = (w >> 16) & 0xff; hdr[21] = (w >> 24) & 0xff;
    hdr[22] = h & 0xff; hdr[23] = (h >> 8) & 0xff; hdr[24] = (h >> 16) & 0xff; hdr[25] = (h >> 24) & 0xff;
    hdr[26] = 1;  /* planes */
    hdr[28] = 24; /* bpp */
    hdr[34] = (uint8_t)(pixel_data_size & 0xff);
    hdr[35] = (uint8_t)((pixel_data_size >> 8) & 0xff);
    hdr[36] = (uint8_t)((pixel_data_size >> 16) & 0xff);
    hdr[37] = (uint8_t)((pixel_data_size >> 24) & 0xff);

    if (fwrite(hdr, 1, 54, f) != 54) { fclose(f); return 0; }

    uint8_t *row = calloc(1, row_stride);
    if (!row) { fclose(f); return 0; }
    for (int y = h - 1; y >= 0; y--) { /* bottom-up */
        for (int x = 0; x < w; x++) {
            uint32_t p = c->pix[y * w + x];
            row[x * 3 + 0] = p & 0xff;          /* B */
            row[x * 3 + 1] = (p >> 8) & 0xff;   /* G */
            row[x * 3 + 2] = (p >> 16) & 0xff;  /* R */
        }
        if (fwrite(row, 1, row_stride, f) != row_stride) { free(row); fclose(f); return 0; }
    }
    free(row);
    fclose(f);
    return 1;
}

static inline void image_free(Image *img) {
    free(img->pix);
    img->pix = NULL;
    img->w = img->h = 0;
}

/* nearest-neighbor scale-blit of img into canvas c, filling the
 * destination rectangle (dx,dy,dw,dh) completely (so it works both
 * for "cover the whole screen" wallpapers and small thumbnails) */
static inline void image_blit_scaled(Canvas *c, const Image *img, int dx, int dy, int dw, int dh) {
    if (dw <= 0 || dh <= 0 || img->w <= 0 || img->h <= 0) return;
    for (int y = 0; y < dh; y++) {
        int sy = y * img->h / dh;
        for (int x = 0; x < dw; x++) {
            int sx = x * img->w / dw;
            c_set(c, dx + x, dy + y, img->pix[sy * img->w + sx]);
        }
    }
}

#endif
