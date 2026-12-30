#include "r_local.h"
#include "r_blp.h"

// A description of the BLP2 format can be found on Wikipedia: http://en.wikipedia.org/wiki/.BLP
struct tBLP2Header {
    uint32_t    magic;
    uint32_t    type;           // 0: JPEG, 1: see encoding
    uint8_t     encoding;       // 1: Uncompressed, 2: DXT compression, 3: Uncompressed BGRA
    uint8_t     alphaDepth;     // 0, 1, 4 or 8 bits
    uint8_t     alphaEncoding;  // 0: DXT1, 1: DXT3, 7: DXT5

    union {
        uint8_t     hasMipLevels;   // In BLP file: 0 or 1
        uint8_t     nbMipLevels;    // For convenience, replaced with the number of mip levels
    };

    uint32_t    width;          // In pixels, power-of-two
    uint32_t    height;
    uint32_t    offsets[16];
    uint32_t    lengths[16];
    color32_t palette[256];   // 256 BGRA colors
};

color32_t *blp2_convert_paletted_no_alpha(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height);
color32_t *blp2_convert_paletted_alpha1(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height);
color32_t *blp2_convert_paletted_alpha4(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height);
color32_t *blp2_convert_paletted_alpha8(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height);
color32_t *blp2_convert_raw_bgra(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height);
color32_t *blp2_convert_dxt(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height, int flags);

uint32_t blp2_width(struct tBLP2Header* pBLPInfos, uint32_t mipLevel) {
    // Check the mip level
    if (mipLevel >= pBLPInfos->nbMipLevels)
        mipLevel = pBLPInfos->nbMipLevels - 1;
    return MAX(1u, pBLPInfos->width >> mipLevel);
}


uint32_t blp2_height(struct tBLP2Header* pBLPInfos, uint32_t mipLevel) {
    // Check the mip level
    if (mipLevel >= pBLPInfos->nbMipLevels)
        mipLevel = pBLPInfos->nbMipLevels - 1;
    return MAX(1u, pBLPInfos->height >> mipLevel);
}

uint32_t blp2_nbMipLevels(struct tBLP2Header* pBLPInfos) {
    return pBLPInfos->nbMipLevels;
}

enum tBLPFormat blp2_format(struct tBLP2Header* pBLPInfos) {
    if (pBLPInfos->type == 0)
        return BLP_FORMAT_JPEG;

    if (pBLPInfos->encoding == BLP_ENCODING_UNCOMPRESSED)
        return (pBLPInfos->encoding << 16) | (pBLPInfos->alphaDepth << 8);

    if (pBLPInfos->encoding == BLP_ENCODING_UNCOMPRESSED_RAW_BGRA)
        return (pBLPInfos->encoding << 16);

    return (pBLPInfos->encoding << 16) | (pBLPInfos->alphaDepth << 8) | pBLPInfos->alphaEncoding;
}

color32_t *blp2_convert(handle_t buffer, uint32_t filesize, struct tBLP2Header* pBLPInfos, uint32_t mipLevel) {
    // Check the mip level
    if (mipLevel >= pBLPInfos->nbMipLevels)
        mipLevel = pBLPInfos->nbMipLevels - 1;

    // Declarations
    uint32_t width  = blp2_width(pBLPInfos, mipLevel);
    uint32_t height = blp2_height(pBLPInfos, mipLevel);
    color32_t *pDst = 0;
    uint32_t offset = pBLPInfos->offsets[mipLevel];
    uint32_t size   = pBLPInfos->lengths[mipLevel];
    uint8_t *pSrc = ri.MemAlloc(size);

    memcpy(pSrc, buffer + offset, size);

    switch (blp2_format(pBLPInfos)) {
        case BLP_FORMAT_JPEG:
            pDst = blp2_convert_paletted_no_alpha(pSrc, pBLPInfos, width, height);
            break;
        case BLP_FORMAT_PALETTED_NO_ALPHA:
            pDst = blp2_convert_paletted_no_alpha(pSrc, pBLPInfos, width, height);
            break;
        case BLP_FORMAT_PALETTED_ALPHA_1:
            pDst = blp2_convert_paletted_alpha1(pSrc, pBLPInfos, width, height);
            break;
        case BLP_FORMAT_PALETTED_ALPHA_4:
            pDst = blp2_convert_paletted_alpha4(pSrc, pBLPInfos, width, height);
            break;
        case BLP_FORMAT_PALETTED_ALPHA_8:
            pDst = blp2_convert_paletted_alpha8(pSrc, pBLPInfos, width, height);
            break;
        case BLP_FORMAT_RAW_BGRA:
            pDst = blp2_convert_raw_bgra(pSrc, pBLPInfos, width, height);
            break;
        case BLP_FORMAT_DXT1_NO_ALPHA:
            pDst = blp2_convert_dxt(pSrc, pBLPInfos, width, height, 0);
            break;
        case BLP_FORMAT_DXT1_ALPHA_1:
        case BLP_FORMAT_DXT3_NO_ALPHA:
            pDst = blp2_convert_dxt(pSrc, pBLPInfos, width, height, 1);
            break;
        case BLP_FORMAT_DXT3_ALPHA_4:
        case BLP_FORMAT_DXT3_ALPHA_8:
            pDst = blp2_convert_dxt(pSrc, pBLPInfos, width, height, 3);
            break;
        case BLP_FORMAT_DXT5_ALPHA_8:
            pDst = blp2_convert_dxt(pSrc, pBLPInfos, width, height, 5);
            break;
        default:
            break;
    }

    ri.MemFree(pSrc);

    return pDst;
}


/* File-native S3TC payloads with a complete mip chain can go straight to
 * the GPU. Keep the same first-texel contract as the software decoder. */
typedef struct {
    uint32_t format, block_bytes;
    GLenum internal;
    int decoder;
} blp2BlockFormat_t;

static blp2BlockFormat_t const *blp2_blocks(struct tBLP2Header *header) {
    static blp2BlockFormat_t const formats[] = {
        { BLP_FORMAT_DXT1_NO_ALPHA, 8, 0x83F0, 0 }, /* GL_COMPRESSED_RGB_S3TC_DXT1_EXT */
        { BLP_FORMAT_DXT1_ALPHA_1,  8, 0x83F1, 1 }, /* GL_COMPRESSED_RGBA_S3TC_DXT1_EXT */
        { BLP_FORMAT_DXT3_ALPHA_4, 16, 0x83F2, 3 }, /* GL_COMPRESSED_RGBA_S3TC_DXT3_EXT */
        { BLP_FORMAT_DXT3_ALPHA_8, 16, 0x83F2, 3 },
        { BLP_FORMAT_DXT5_ALPHA_8, 16, 0x83F3, 5 }, /* GL_COMPRESSED_RGBA_S3TC_DXT5_EXT */
    };
    uint32_t format=blp2_format(header);
    FOR_LOOP(i,sizeof(formats)/sizeof(*formats))
        if (formats[i].format==format) return &formats[i];
    return NULL;
}

static bool blp2_check_levels(struct tBLP2Header *h, uint32_t size, blp2BlockFormat_t const *blocks) {
    if (!h->nbMipLevels || !h->width || !h->height) return false;
    FOR_LOOP(i,h->nbMipLevels) {
        uint32_t w=blp2_width(h,i), height=blp2_height(h,i);
        if (h->offsets[i]>size || h->lengths[i]>size-h->offsets[i]) return false;
        if (i && blp2_width(h,i-1)==1 && blp2_height(h,i-1)==1) return false;
        if (blocks) {
            uint64_t bytes=(((uint64_t)w+3)/4)*(((uint64_t)height+3)/4)*blocks->block_bytes;
            if (bytes!=h->lengths[i] || bytes>INT32_MAX) return false;
        }
    }
    return true;
}

static bool blp2_upload_blocks(texture_t *tex, struct tBLP2Header *h, uint8_t *data,
                               blp2BlockFormat_t const *blocks) {
    if (!blocks || MAX(h->width,h->height)<256 ||
        blp2_width(h,h->nbMipLevels-1)!=1 || blp2_height(h,h->nbMipLevels-1)!=1 ||
        !R_CvarEnabled("r_blp_compressed","1") ||
        !SDL_GL_ExtensionSupported("GL_EXT_texture_compression_s3tc")) return false;
    color32_t *pixel=blp2_convert_dxt(data+h->offsets[0],h,4,4,blocks->decoder);
    tex->first_pixel=(color32_t){pixel->b,pixel->g,pixel->r,pixel->a};
    tex->has_first_pixel=true;
    ri.MemFree(pixel);
    R_BindGLTexture(GL_TEXTURE_2D,tex->texid);
    uint32_t bytes=0;
    FOR_LOOP(i,h->nbMipLevels) {
        R_Call(glCompressedTexImage2D,GL_TEXTURE_2D,i,blocks->internal,
               blp2_width(h,i),blp2_height(h,i),0,h->lengths[i],data+h->offsets[i]);
        bytes+=h->lengths[i];
    }
    R_Call(glTexParameteri,GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    R_Call(glTexParameteri,GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    R_Call(glTexParameteri,GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    R_Call(glTexParameteri,GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,h->nbMipLevels-1);
    R_Call(glTexParameteri,GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    if (ri.CvarString && atoi(ri.CvarString("r_stats","0")))
        fprintf(stderr,"[BLP_GPU] %ux%u levels=%u bytes=%u\n",h->width,h->height,h->nbMipLevels,bytes);
    return true;
}

texture_t *R_LoadTextureBLP2(handle_t data, uint32_t filesize) {
    struct tBLP2Header header={0};
    if (!data || filesize<offsetof(struct tBLP2Header,palette)) return NULL;
    memcpy(&header,data,MIN(filesize,sizeof(header)));
    struct tBLP2Header *pBLPInfos=&header;
    int limit=header.hasMipLevels ? 16:1;
    header.nbMipLevels=0;
    while (header.nbMipLevels<limit && header.offsets[header.nbMipLevels]) header.nbMipLevels++;
    blp2BlockFormat_t const *blocks=blp2_blocks(&header);
    if (!blp2_check_levels(&header,filesize,blocks)) {
        fprintf(stderr,"BLP2: invalid texture size or mip layout\n");
        return NULL;
    }
    uint32_t base=R_MaterialBaseMip(header.width,header.height,header.nbMipLevels);
    if (base) {
        header.width=blp2_width(&header,base);
        header.height=blp2_height(&header,base);
        header.nbMipLevels-=base;
        memmove(header.offsets,header.offsets+base,sizeof(uint32_t)*header.nbMipLevels);
        memmove(header.lengths,header.lengths+base,sizeof(uint32_t)*header.nbMipLevels);
    }
    texture_t *pTexture=R_AllocateTexture(header.width,header.height);
    if (blp2_upload_blocks(pTexture,&header,data,blocks)) return pTexture;
    FOR_LOOP(level, blp2_nbMipLevels(pBLPInfos)) {
        uint32_t const width = blp2_width(pBLPInfos, level);
        uint32_t const height = blp2_height(pBLPInfos, level);
        color32_t *pPixels = blp2_convert(data, filesize, pBLPInfos, level);
        if (pPixels) {
            R_LoadTextureMipLevel(pTexture, &(texMip_t){ pPixels, width, height, level, PIXEL_BGRA });
            ri.MemFree(pPixels);
        }
    }
    return pTexture;
}

color32_t *blp2_convert_paletted_alpha8(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height) {
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    color32_t *pDst = pBuffer;
    uint8_t* pIndices = pSrc;
    uint8_t* pAlpha = pSrc + width * height;
    FOR_LOOP(y, height) {
        FOR_LOOP(x, width) {
            *pDst = pHeader->palette[*pIndices];
            pDst->a = *pAlpha;
            ++pIndices;
            ++pAlpha;
            ++pDst;
        }
    }
    return pBuffer;
}

color32_t *blp2_convert_paletted_no_alpha(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height) {
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    color32_t *pDst = pBuffer;
    FOR_LOOP(y, height) {
        FOR_LOOP(x, width) {
            *pDst = pHeader->palette[*pSrc];
            pDst->a = 0xFF;
            ++pSrc;
            ++pDst;
        }
    }
    return pBuffer;
}

color32_t *blp2_convert_paletted_alpha1(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height) {
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    color32_t *pDst = pBuffer;
    uint8_t* pIndices = pSrc;
    uint8_t* pAlpha = pSrc + width * height;
    uint8_t counter = 0;
    FOR_LOOP(y, height) {
        FOR_LOOP(x, width) {
            *pDst = pHeader->palette[*pIndices];
            pDst->a = (*pAlpha & (1 << counter) ? 0xFF : 0x00);
            ++pIndices;
            ++pDst;
            ++counter;
            if (counter == 8) {
                ++pAlpha;
                counter = 0;
            }
        }
    }

    return pBuffer;
}

color32_t *blp2_convert_paletted_alpha4(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height) {
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    color32_t *pDst = pBuffer;
    uint8_t* pIndices = pSrc;
    uint8_t* pAlpha = pSrc + width * height;
    uint8_t counter = 0;
    FOR_LOOP(y, height) {
        FOR_LOOP(x, width) {
            *pDst = pHeader->palette[*pIndices];
            pDst->a = (*pAlpha >> counter) & 0xF;
            // convert 4-bit range to 8-bit range
            pDst->a = (pDst->a << 4) | pDst->a;
            ++pIndices;
            ++pDst;
            counter += 4;
            if (counter == 8) {
                ++pAlpha;
                counter = 0;
            }
        }
    }

    return pBuffer;
}

static color32_t blp2_dxt_color(uint16_t color, uint8_t alpha) {
    uint8_t r = (uint8_t)(((color >> 11) & 0x1f) * 255 / 31);
    uint8_t g = (uint8_t)(((color >> 5) & 0x3f) * 255 / 63);
    uint8_t b = (uint8_t)((color & 0x1f) * 255 / 31);
    return (color32_t){ b, g, r, alpha };
}

static void blp2_dxt_write_pixel(color32_t *pixels, uint32_t width, uint32_t height, uint32_t x, uint32_t y, color32_t color) {
    if (x >= width || y >= height) {
        return;
    }
    pixels[y * width + x] = color;
}

static void blp2_dxt_decode_color_block(uint8_t const *block, color32_t colors[4], bool four_color) {
    uint16_t c0 = (uint16_t)(block[0] | (block[1] << 8));
    uint16_t c1 = (uint16_t)(block[2] | (block[3] << 8));
    colors[0] = blp2_dxt_color(c0, 255);
    colors[1] = blp2_dxt_color(c1, 255);

    if (four_color || c0 > c1) {
        colors[2] = (color32_t){
            (uint8_t)((2 * colors[0].r + colors[1].r) / 3),
            (uint8_t)((2 * colors[0].g + colors[1].g) / 3),
            (uint8_t)((2 * colors[0].b + colors[1].b) / 3),
            255
        };
        colors[3] = (color32_t){
            (uint8_t)((colors[0].r + 2 * colors[1].r) / 3),
            (uint8_t)((colors[0].g + 2 * colors[1].g) / 3),
            (uint8_t)((colors[0].b + 2 * colors[1].b) / 3),
            255
        };
    } else {
        colors[2] = (color32_t){
            (uint8_t)((colors[0].r + colors[1].r) / 2),
            (uint8_t)((colors[0].g + colors[1].g) / 2),
            (uint8_t)((colors[0].b + colors[1].b) / 2),
            255
        };
        colors[3] = (color32_t){ 0, 0, 0, 0 };
    }
}

static void blp2_dxt_decode_alpha_dxt3(uint8_t const *block, uint8_t alpha[16]) {
    FOR_LOOP(i, 16) {
        uint8_t value = (uint8_t)((block[i / 2] >> ((i & 1) * 4)) & 0x0f);
        alpha[i] = (uint8_t)((value << 4) | value);
    }
}

static void blp2_dxt_decode_alpha_dxt5(uint8_t const *block, uint8_t alpha[16]) {
    uint8_t table[8];
    uint64_t bits = 0;
    table[0] = block[0];
    table[1] = block[1];
    if (table[0] > table[1]) {
        table[2] = (uint8_t)((6 * table[0] + 1 * table[1]) / 7);
        table[3] = (uint8_t)((5 * table[0] + 2 * table[1]) / 7);
        table[4] = (uint8_t)((4 * table[0] + 3 * table[1]) / 7);
        table[5] = (uint8_t)((3 * table[0] + 4 * table[1]) / 7);
        table[6] = (uint8_t)((2 * table[0] + 5 * table[1]) / 7);
        table[7] = (uint8_t)((1 * table[0] + 6 * table[1]) / 7);
    } else {
        table[2] = (uint8_t)((4 * table[0] + 1 * table[1]) / 5);
        table[3] = (uint8_t)((3 * table[0] + 2 * table[1]) / 5);
        table[4] = (uint8_t)((2 * table[0] + 3 * table[1]) / 5);
        table[5] = (uint8_t)((1 * table[0] + 4 * table[1]) / 5);
        table[6] = 0;
        table[7] = 255;
    }
    FOR_LOOP(i, 6) {
        bits |= ((uint64_t)block[2 + i]) << (8 * i);
    }
    FOR_LOOP(i, 16) {
        alpha[i] = table[(bits >> (3 * i)) & 7];
    }
}

color32_t *blp2_convert_raw_bgra(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height) {
    (void)pHeader;
    color32_t *pBuffer = ri.MemAlloc(sizeof(color32_t) * width * height);
    memcpy(pBuffer, pSrc, sizeof(color32_t) * width * height);
    return pBuffer;
}

color32_t *blp2_convert_dxt(uint8_t* pSrc, struct tBLP2Header* pHeader, uint32_t width, uint32_t height, int format) {
    color32_t *pixels = ri.MemAlloc(sizeof(color32_t) * width * height);
    uint32_t blocks_x = (width + 3) / 4;
    uint32_t blocks_y = (height + 3) / 4;
    uint8_t const *src = pSrc;
    (void)pHeader;

    FOR_LOOP(by, blocks_y) {
        FOR_LOOP(bx, blocks_x) {
            uint8_t alpha[16];
            color32_t colors[4];
            uint8_t const *color_block;
            uint32_t indices;

            memset(alpha, 255, sizeof(alpha));
            if (format == 3) {
                blp2_dxt_decode_alpha_dxt3(src, alpha);
                color_block = src + 8;
                src += 16;
            } else if (format == 5) {
                blp2_dxt_decode_alpha_dxt5(src, alpha);
                color_block = src + 8;
                src += 16;
            } else {
                color_block = src;
                src += 8;
            }

            blp2_dxt_decode_color_block(color_block, colors, format != 1);
            indices = (uint32_t)(color_block[4] |
                                 (color_block[5] << 8) |
                                 (color_block[6] << 16) |
                                 (color_block[7] << 24));

            FOR_LOOP(py, 4) {
                FOR_LOOP(px, 4) {
                    uint32_t i = py * 4 + px;
                    color32_t color = colors[(indices >> (2 * i)) & 3];
                    if (format != 1) {
                        color.a = alpha[i];
                    }
                    blp2_dxt_write_pixel(pixels, width, height, bx * 4 + px, by * 4 + py, color);
                }
            }
        }
    }

    return pixels;
}
