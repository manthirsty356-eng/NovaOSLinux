/* image_test.c - offline verification of image.h's BMP loader against
 * real files (written by Pillow, not by us), to catch decoder bugs
 * before they ever reach the real framebuffer target. */
#include <stdio.h>
#include "image.h"

static void write_ppm(const char *path, Canvas *c) {
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", c->w, c->h);
    for (int i = 0; i < c->w * c->h; i++) {
        uint32_t p = c->pix[i];
        unsigned char rgb[3] = { (p >> 16) & 0xff, (p >> 8) & 0xff, p & 0xff };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s file.bmp\n", argv[0]); return 1; }

    Image img;
    if (!image_load_bmp(argv[1], &img)) return 1;
    printf("loaded %s: %dx%d\n", argv[1], img.w, img.h);

    /* 1:1 round-trip, to check pixel values are read correctly */
    Canvas c1 = { .w = img.w, .h = img.h, .pix = malloc((size_t)img.w * img.h * sizeof(uint32_t)) };
    image_blit_scaled(&c1, &img, 0, 0, img.w, img.h);
    write_ppm("image_test_1to1.ppm", &c1);

    /* scaled up into a 1024x768 canvas on a dark background, like a
     * wallpaper fill, to check the scaler doesn't distort or crash */
    Canvas c2 = { .w = 1024, .h = 768, .pix = malloc(1024 * 768 * sizeof(uint32_t)) };
    c_fill(&c2, 0x101010);
    image_blit_scaled(&c2, &img, 0, 0, 1024, 768);
    write_ppm("image_test_scaled.ppm", &c2);

    /* scaled down into a small thumbnail box, like the file manager preview */
    Canvas c3 = { .w = 200, .h = 150, .pix = malloc(200 * 150 * sizeof(uint32_t)) };
    c_fill(&c3, 0x202020);
    image_blit_scaled(&c3, &img, 0, 0, 200, 150);
    write_ppm("image_test_thumb.ppm", &c3);

    image_free(&img);
    printf("wrote image_test_1to1.ppm, image_test_scaled.ppm, image_test_thumb.ppm\n");
    return 0;
}
