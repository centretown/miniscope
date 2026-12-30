#

#define STB_TRUETYPE_IMPLEMENTATION // force following include to generate
                                    // implementation
#include "../vendor/stb_truetype.h"
#include <stdio.h>

unsigned char ttf_buffer[1 << 25];

int main(int argc, char **argv) {
  stbtt_fontinfo font;
  unsigned char *bitmap;
  int w, h, i, j, c = (argc > 1 ? atoi(argv[1]) : 'a'),
                  s = (argc > 2 ? atoi(argv[2]) : 20);

  FILE *font_file =
      fopen(argc > 3 ? argv[3] : "LiberationSans-Regular.ttf", "rb");
  int status = fread(ttf_buffer, 1, 1 << 25, font_file);

  stbtt_InitFont(&font, ttf_buffer, stbtt_GetFontOffsetForIndex(ttf_buffer, 0));
  bitmap = stbtt_GetCodepointBitmap(
      &font, 0, stbtt_ScaleForPixelHeight(&font, s), c, &w, &h, 0, 0);

  for (j = 0; j < h; ++j) {
    for (i = 0; i < w; ++i) {
      putchar(" .:ioVM@"[bitmap[j * w + i] >> 5]);
    }
    putchar('\n');
  }

  stbtt_FreeBitmap(bitmap, NULL);
  fclose(font_file);
  return 0;
}
