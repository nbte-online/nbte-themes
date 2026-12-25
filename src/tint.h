/* The unit's own picture in one colour: a PNG in, a PNG of the same size out, lightness and transparency kept.
 *
 *     unsigned char *tint_png(const unsigned char *png, long size, const unsigned char colour[3], long *out_size);
 *
 * NULL when the picture is damaged, not 8 bit per channel, a palette, interlaced or larger than TINT_SIDE. The result
 * is RGBA without compression (the pictures are small icons). The rule: every channel is the colour times the
 * lightness of the pixel, (77 red + 150 green + 29 blue) / 256; tinted() of nbte/theme_package.py is the same rule.
 * Integers only: the head unit's programs have no floating point library. Needs crc32() of the file that includes it.
 */
#define TINT_SIDE 1024
#define TINT_BLOCK 65535L                               /* the longest stored block of deflate */

typedef struct { const unsigned char *in; long size, at; unsigned bits; int count, bad; } TintBits;
typedef struct { short count[16], symbol[288]; } TintCodes;

/* The next COUNT bits, lowest first; past the end the stream is bad. */
static int tint_bits(TintBits *stream, int count) {
    while (stream->count < count) {
        if (stream->at >= stream->size) { stream->bad = 1; return 0; }
        stream->bits |= (unsigned)stream->in[stream->at++] << stream->count;
        stream->count += 8;
    }
    int value = (int)(stream->bits & ((1u << count) - 1));
    stream->bits >>= count;
    stream->count -= count;
    return value;
}

/* The canonical Huffman code of COUNT code lengths; 0 when the lengths ask for more codes than there are. */
static int tint_codes(TintCodes *codes, const unsigned char *lengths, int count) {
    short first[16];
    int left = 1;
    memset(codes, 0, sizeof *codes);
    for (int i = 0; i < count; i++) codes->count[lengths[i]]++;
    codes->count[0] = 0;
    for (int i = 1; i < 16; i++) {
        left = left * 2 - codes->count[i];
        if (left < 0) return 0;
    }
    first[1] = 0;
    for (int i = 1; i < 15; i++) first[i + 1] = (short)(first[i] + codes->count[i]);
    for (int i = 0; i < count; i++)
        if (lengths[i]) codes->symbol[first[lengths[i]]++] = (short)i;
    return 1;
}

static int tint_symbol(TintBits *stream, const TintCodes *codes) {
    int code = 0, first = 0, index = 0;
    for (int length = 1; length < 16 && !stream->bad; length++) {
        code |= tint_bits(stream, 1);
        int count = codes->count[length];
        if (code - count < first) return codes->symbol[index + code - first];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    stream->bad = 1;
    return 0;
}

/* The two codes of a block: fixed (kind 1) or written in front of it (kind 2). */
static int tint_block_codes(TintBits *stream, int kind, TintCodes *literal, TintCodes *distance) {
    static const unsigned char order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    unsigned char lengths[320];
    if (kind == 1) {
        for (int i = 0; i < 288; i++) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
        tint_codes(literal, lengths, 288);
        memset(lengths, 5, 30);
        return tint_codes(distance, lengths, 30);
    }
    int literals = tint_bits(stream, 5) + 257, distances = tint_bits(stream, 5) + 1, count = tint_bits(stream, 4) + 4;
    if (literals > 286 || distances > 30) return 0;
    memset(lengths, 0, sizeof lengths);
    for (int i = 0; i < count; i++) lengths[order[i]] = (unsigned char)tint_bits(stream, 3);
    if (!tint_codes(literal, lengths, 19)) return 0;
    for (int at = 0; at < literals + distances;) {
        int symbol = tint_symbol(stream, literal), value = 0, repeat;
        if (stream->bad) return 0;
        if (symbol < 16) { lengths[at++] = (unsigned char)symbol; continue; }
        if (symbol == 16) {
            if (!at) return 0;
            value = lengths[at - 1];
        }
        repeat = symbol == 16 ? 3 + tint_bits(stream, 2) : symbol == 17 ? 3 + tint_bits(stream, 3)
                                                                       : 11 + tint_bits(stream, 7);
        if (at + repeat > literals + distances) return 0;
        while (repeat--) lengths[at++] = (unsigned char)value;
    }
    return tint_codes(distance, lengths + literals, distances) && tint_codes(literal, lengths, literals);
}

/* One compressed block into OUT from AT; the new end, -1 when it is damaged or longer than WANT. */
static long tint_block(TintBits *stream, int kind, unsigned char *out, long at, long want) {
    static const short base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83,
                                   99, 115, 131, 163, 195, 227, 258};
    static const short far[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025,
                                  1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    TintCodes literal, distance;
    if (!tint_block_codes(stream, kind, &literal, &distance)) return -1;
    for (;;) {
        int symbol = tint_symbol(stream, &literal);
        if (stream->bad) return -1;
        if (symbol == 256) return at;
        if (symbol < 256) {
            if (at >= want) return -1;
            out[at++] = (unsigned char)symbol;
            continue;
        }
        symbol -= 257;
        if (symbol > 28) return -1;
        int length = base[symbol] + tint_bits(stream, symbol < 8 || symbol == 28 ? 0 : (symbol - 4) / 4);
        int step = tint_symbol(stream, &distance);
        if (step > 29) return -1;
        long back = far[step] + tint_bits(stream, step < 4 ? 0 : step / 2 - 1);
        if (stream->bad || back > at || at + length > want) return -1;
        for (; length--; at++) out[at] = out[at - back];
    }
}

/* Unpacks a zlib stream that must hold exactly WANT bytes. */
static int tint_inflate(const unsigned char *in, long size, unsigned char *out, long want) {
    TintBits stream = {in, size, 2, 0, 0, 0};           /* two bytes of zlib header */
    long at = 0;
    for (int last = 0; !last && !stream.bad;) {
        last = tint_bits(&stream, 1);
        int kind = tint_bits(&stream, 2);
        if (kind == 3) return 0;
        if (kind) {
            if ((at = tint_block(&stream, kind, out, at, want)) < 0) return 0;
            continue;
        }
        stream.bits = 0;                                /* a stored block starts at a whole byte */
        stream.count = 0;
        if (stream.at + 4 > size) return 0;
        long length = in[stream.at] | in[stream.at + 1] << 8;
        stream.at += 4;
        if (length > size - stream.at || length > want - at) return 0;
        memcpy(out + at, in + stream.at, (size_t)length);
        stream.at += length;
        at += length;
    }
    return !stream.bad && at == want;
}

static int tint_far(int a, int b) {
    return a > b ? a - b : b - a;
}

/* Takes the row filters of PNG off, in place. */
static int tint_unfilter(unsigned char *rows, long stride, int height, int step) {
    for (int y = 0; y < height; y++) {
        unsigned char *row = rows + y * (stride + 1) + 1, *up = y ? row - stride - 1 : 0;
        int filter = row[-1];
        if (filter > 4) return 0;
        for (long x = 0; x < stride; x++) {
            int left = x < step ? 0 : row[x - step], above = up ? up[x] : 0;
            int corner = up && x >= step ? up[x - step] : 0;
            int to_left = tint_far(above, corner), to_above = tint_far(left, corner);
            int to_corner = tint_far(left + above, 2 * corner);
            int nearest = to_left <= to_above && to_left <= to_corner ? left : to_above <= to_corner ? above : corner;
            int add[5] = {0, left, above, (left + above) / 2, nearest};
            row[x] = (unsigned char)(row[x] + add[filter]);
        }
    }
    return 1;
}

static uint32_t tint_word(const unsigned char *at) {
    return (uint32_t)at[0] << 24 | (uint32_t)at[1] << 16 | (uint32_t)at[2] << 8 | at[3];
}

static unsigned char *tint_put_word(unsigned char *at, uint32_t value) {
    for (int i = 0; i < 4; i++) at[i] = (unsigned char)(value >> (24 - 8 * i));
    return at + 4;
}

/* The unfiltered rows of a PNG (a filter byte before each), its size and bytes per pixel; NULL when unusable. */
static unsigned char *tint_rows(const unsigned char *png, long size, int *width, int *height, int *step) {
    static const unsigned char channels[7] = {1, 0, 3, 0, 2, 0, 4};
    if (size < 45 || memcmp(png, "\x89PNG\r\n\x1a\n", 8) || memcmp(png + 12, "IHDR", 4)) return 0;
    uint32_t wide = tint_word(png + 16), high = tint_word(png + 20);
    if (!wide || !high || wide > TINT_SIDE || high > TINT_SIDE || png[24] != 8 || png[25] > 6 || png[28]) return 0;
    *width = (int)wide;
    *height = (int)high;
    *step = channels[png[25]];
    if (!*step) return 0;
    unsigned char *packed = malloc((size_t)size);
    long got = 0, want = (long)*height * (*width * *step + 1);
    unsigned char *rows = malloc((size_t)want);
    for (long at = 8; packed && at + 12 <= size;) {
        uint32_t length = tint_word(png + at);
        if (length > (uint32_t)(size - at - 12)) break;
        if (!memcmp(png + at + 4, "IDAT", 4)) { memcpy(packed + got, png + at + 8, length); got += (long)length; }
        at += 12 + (long)length;
    }
    int good = packed && rows && got > 6 && tint_inflate(packed, got, rows, want)
               && tint_unfilter(rows, (long)*width * *step, *height, *step);
    free(packed);
    if (!good) { free(rows); rows = 0; }
    return rows;
}

/* Closes a chunk whose name starts at NAME and whose data ends at END: length in front, checksum behind. */
static unsigned char *tint_close(unsigned char *name, unsigned char *end) {
    tint_put_word(name - 4, (uint32_t)(end - name - 4));
    return tint_put_word(end, crc32(name, (long)(end - name)));
}

/* RAW as an RGBA PNG with stored blocks. */
static unsigned char *tint_write(const unsigned char *raw, long size, int width, int height, long *out_size) {
    unsigned char *png = malloc((size_t)(size + 80 + 5 * (size / TINT_BLOCK + 1)));
    if (!png) return 0;
    memcpy(png, "\x89PNG\r\n\x1a\n\0\0\0\0IHDR", 16);
    tint_put_word(tint_put_word(png + 16, (uint32_t)width), (uint32_t)height);
    memcpy(png + 24, "\x08\x06\0\0\0", 5);
    unsigned char *name = tint_close(png + 12, png + 29) + 4, *at = name + 6;
    memcpy(name, "IDAT\x78\x01", 6);
    uint32_t low = 1, high = 0;
    for (long done = 0; done < size;) {
        long part = size - done < TINT_BLOCK ? size - done : TINT_BLOCK;
        *at++ = done + part == size;
        for (int i = 0; i < 4; i++) at[i] = (unsigned char)((i < 2 ? part : ~part) >> (i % 2 * 8));
        memcpy(at + 4, raw + done, (size_t)part);
        at += 4 + part;
        done += part;
    }
    for (long i = 0; i < size; i++) { low = (low + raw[i]) % 65521; high = (high + low) % 65521; }
    at = tint_close(name, tint_put_word(at, high << 16 | low));
    memcpy(at + 4, "IEND", 4);
    at = tint_close(at + 4, at + 8);
    *out_size = (long)(at - png);
    return png;
}

static unsigned char *tint_png(const unsigned char *png, long size, const unsigned char colour[3], long *out_size) {
    int width, height, step;
    unsigned char *rows = tint_rows(png, size, &width, &height, &step), *result = 0;
    if (!rows) return 0;
    long total = (long)height * (width * 4 + 1);
    unsigned char *raw = malloc((size_t)total), *to = raw;
    for (int y = 0; raw && y < height; y++) {
        const unsigned char *from = rows + (long)y * (width * step + 1) + 1;
        *to++ = 0;
        for (int x = 0; x < width; x++, from += step) {
            int light = step < 3 ? from[0] : (from[0] * 77 + from[1] * 150 + from[2] * 29) >> 8;
            for (int i = 0; i < 3; i++) *to++ = (unsigned char)(colour[i] * light / 255);
            *to++ = step % 2 ? 255 : from[step - 1];
        }
    }
    if (raw) result = tint_write(raw, total, width, height, out_size);
    free(raw);
    free(rows);
    return result;
}
