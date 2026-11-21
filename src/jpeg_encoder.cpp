#include "cs15/jpeg_encoder.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cs15 {

namespace {

static const uint8_t kZigZag[64] = {
     0,  1,  5,  6, 14, 15, 27, 28,
     2,  4,  7, 13, 16, 26, 29, 42,
     3,  8, 12, 17, 25, 30, 41, 43,
     9, 11, 18, 24, 31, 40, 44, 53,
    10, 19, 23, 32, 39, 45, 52, 54,
    20, 22, 33, 38, 46, 51, 55, 60,
    21, 34, 37, 47, 50, 56, 59, 61,
    35, 36, 48, 49, 57, 58, 62, 63
};

// Standard Annex K Luminance & Chrominance Quantization Tables
static const uint8_t kStdQuantY[64] = {
    16, 11, 10, 16,  24,  40,  51,  61,
    12, 12, 14, 19,  26,  58,  60,  55,
    14, 13, 16, 24,  40,  57,  69,  56,
    14, 17, 22, 29,  51,  87,  80,  62,
    18, 22, 37, 56,  68, 109, 103,  77,
    24, 35, 55, 64,  81, 104, 113,  92,
    49, 64, 78, 87, 103, 121, 120, 101,
    72, 92, 95, 98, 112, 100, 103,  99
};

static const uint8_t kStdQuantUV[64] = {
    17, 18, 24, 47, 99, 99, 99, 99,
    18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99,
    47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99
};

static const uint8_t kDcYBits[16]  = {0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0};
static const uint8_t kDcYVals[12]  = {0,1,2,3,4,5,6,7,8,9,10,11};
static const uint8_t kDcUVBits[16] = {0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0};
static const uint8_t kDcUVVals[12] = {0,1,2,3,4,5,6,7,8,9,10,11};

static const uint8_t kAcYBits[16] = {0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7d};
static const uint8_t kAcYVals[162] = {
    0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,
    0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,
    0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,
    0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,
    0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,
    0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
    0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,
    0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,
    0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,
    0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
    0xf9,0xfa
};

static const uint8_t kAcUVBits[16] = {0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,0x77};
static const uint8_t kAcUVVals[162] = {
    0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,
    0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,
    0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,
    0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,
    0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,
    0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,
    0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,
    0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,
    0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,
    0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,
    0xf9,0xfa
};

struct HuffCode {
    uint16_t code = 0;
    uint8_t bits = 0;
};

struct JpegTables {
    HuffCode dcY[16]{}, dcUV[16]{};
    HuffCode acY[256]{}, acUV[256]{};
    bool initialized = false;

    static void buildHuff(const uint8_t bits[16], const uint8_t* vals, HuffCode* out) {
        uint16_t code = 0;
        int idx = 0;
        for (int len = 1; len <= 16; ++len) {
            for (int i = 0; i < bits[len - 1]; ++i) {
                uint8_t sym = vals[idx++];
                out[sym].code = code++;
                out[sym].bits = uint8_t(len);
            }
            code <<= 1;
        }
    }

    void init() {
        if (initialized) return;
        buildHuff(kDcYBits, kDcYVals, dcY);
        buildHuff(kDcUVBits, kDcUVVals, dcUV);
        buildHuff(kAcYBits, kAcYVals, acY);
        buildHuff(kAcUVBits, kAcUVVals, acUV);
        initialized = true;
    }
};

static JpegTables gTables;

struct BitWriter {
    std::vector<uint8_t>& buf;
    uint32_t bitBuf = 0;
    int bitCount = 0;

    void putByte(uint8_t b) { buf.push_back(b); }
    void putU16(uint16_t v) { buf.push_back(uint8_t(v >> 8)); buf.push_back(uint8_t(v & 0xFF)); }

    void writeBits(uint16_t code, int nbits) {
        bitBuf = (bitBuf << nbits) | uint32_t(code);
        bitCount += nbits;
        while (bitCount >= 8) {
            bitCount -= 8;
            uint8_t b = uint8_t((bitBuf >> bitCount) & 0xFF);
            buf.push_back(b);
            if (b == 0xFF) buf.push_back(0x00); // JPEG byte stuffing
        }
    }

    void flushBits() {
        if (bitCount > 0) {
            writeBits(uint16_t((1u << (8 - bitCount)) - 1u), 8 - bitCount);
        }
    }
};

// AAN Fast 8x8 Forward DCT (in-place on float[64], with AAN scale baked into fdtbl)
static const float kAanScale[8] = {
    1.0f, 1.387039845f, 1.306562965f, 1.175875602f,
    1.0f, 0.785694958f, 0.541196100f, 0.275899379f
};

static void fdct8x8(float data[64]) {
    // Rows
    for (int row = 0; row < 8; ++row) {
        float* d = data + row * 8;
        float t0 = d[0] + d[7], t7 = d[0] - d[7];
        float t1 = d[1] + d[6], t6 = d[1] - d[6];
        float t2 = d[2] + d[5], t5 = d[2] - d[5];
        float t3 = d[3] + d[4], t4 = d[3] - d[4];

        float t10 = t0 + t3, t13 = t0 - t3;
        float t11 = t1 + t2, t12 = t1 - t2;

        d[0] = t10 + t11;
        d[4] = t10 - t11;
        float z1 = (t12 + t13) * 0.707106781f;
        d[2] = t13 + z1;
        d[6] = t13 - z1;

        t10 = t4 + t5;
        t11 = t5 + t6;
        t12 = t6 + t7;
        float z5 = (t10 - t12) * 0.382683433f;
        float z2 = 0.541196100f * t10 + z5;
        float z4 = 1.306562965f * t12 + z5;
        float z3 = t11 * 0.707106781f;

        float z11 = t7 + z3;
        float z13 = t7 - z3;
        d[5] = z13 + z2;
        d[3] = z13 - z2;
        d[1] = z11 + z4;
        d[7] = z11 - z4;
    }

    // Columns
    for (int col = 0; col < 8; ++col) {
        float* d = data + col;
        float t0 = d[0] + d[56], t7 = d[0] - d[56];
        float t1 = d[8] + d[48], t6 = d[8] - d[48];
        float t2 = d[16] + d[40], t5 = d[16] - d[40];
        float t3 = d[24] + d[32], t4 = d[24] - d[32];

        float t10 = t0 + t3, t13 = t0 - t3;
        float t11 = t1 + t2, t12 = t1 - t2;

        d[0] = t10 + t11;
        d[32] = t10 - t11;
        float z1 = (t12 + t13) * 0.707106781f;
        d[16] = t13 + z1;
        d[48] = t13 - z1;

        t10 = t4 + t5;
        t11 = t5 + t6;
        t12 = t6 + t7;
        float z5 = (t10 - t12) * 0.382683433f;
        float z2 = 0.541196100f * t10 + z5;
        float z4 = 1.306562965f * t12 + z5;
        float z3 = t11 * 0.707106781f;

        float z11 = t7 + z3;
        float z13 = t7 - z3;
        d[40] = z13 + z2;
        d[24] = z13 - z2;
        d[8]  = z11 + z4;
        d[56] = z11 - z4;
    }
}

static inline void encodeNumber(int val, uint16_t& bitsOut, int& lenOut) {
    int absV = val < 0 ? -val : val;
    int len = 0;
    while (absV > 0) { absV >>= 1; ++len; }
    lenOut = len;
    bitsOut = uint16_t(val < 0 ? (val + (1 << len) - 1) : val);
}

static int encodeBlock(BitWriter& bw, float block[64], const float fdtbl[64],
                       int prevDC, const HuffCode* dcHuff, const HuffCode* acHuff) {
    fdct8x8(block);

    int zz[64];
    for (int i = 0; i < 64; ++i) {
        float v = block[i] * fdtbl[i];
        zz[kZigZag[i]] = int(v >= 0.0f ? (v + 0.5f) : (v - 0.5f));
    }

    // DC coefficient
    int dc = zz[0];
    int diff = dc - prevDC;
    if (diff == 0) {
        bw.writeBits(dcHuff[0].code, dcHuff[0].bits);
    } else {
        uint16_t bits = 0;
        int len = 0;
        encodeNumber(diff, bits, len);
        bw.writeBits(dcHuff[len].code, dcHuff[len].bits);
        bw.writeBits(bits, len);
    }

    // AC coefficients
    int lastNZ = 63;
    while (lastNZ > 0 && zz[lastNZ] == 0) --lastNZ;

    if (lastNZ == 0) {
        bw.writeBits(acHuff[0x00].code, acHuff[0x00].bits); // EOB
        return dc;
    }

    int zeroRun = 0;
    for (int i = 1; i <= lastNZ; ++i) {
        int v = zz[i];
        if (v == 0) {
            zeroRun++;
        } else {
            while (zeroRun >= 16) {
                bw.writeBits(acHuff[0xF0].code, acHuff[0xF0].bits); // ZRL
                zeroRun -= 16;
            }
            uint16_t bits = 0;
            int len = 0;
            encodeNumber(v, bits, len);
            uint8_t sym = uint8_t((zeroRun << 4) | len);
            bw.writeBits(acHuff[sym].code, acHuff[sym].bits);
            bw.writeBits(bits, len);
            zeroRun = 0;
        }
    }
    if (lastNZ < 63) {
        bw.writeBits(acHuff[0x00].code, acHuff[0x00].bits); // EOB
    }
    return dc;
}

} // namespace

bool encodeJPEG(const uint8_t* rgb, int width, int height, int quality,
                std::vector<uint8_t>& outJpeg) {
    if (!rgb || width <= 0 || height <= 0) return false;
    gTables.init();

    quality = std::max(1, std::min(100, quality));
    int scale = (quality < 50) ? (5000 / quality) : (200 - quality * 2);

    uint8_t quantY[64], quantUV[64];
    float fdtblY[64], fdtblUV[64];
    for (int i = 0; i < 64; ++i) {
        int qy = (kStdQuantY[i] * scale + 50) / 100;
        int qu = (kStdQuantUV[i] * scale + 50) / 100;
        quantY[kZigZag[i]]  = uint8_t(std::max(1, std::min(255, qy)));
        quantUV[kZigZag[i]] = uint8_t(std::max(1, std::min(255, qu)));
    }
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            int i = row * 8 + col;
            float div = 8.0f * kAanScale[row] * kAanScale[col];
            fdtblY[i]  = 1.0f / (div * float(quantY[kZigZag[i]]));
            fdtblUV[i] = 1.0f / (div * float(quantUV[kZigZag[i]]));
        }
    }

    outJpeg.clear();
    outJpeg.reserve(size_t(width * height) / 4);
    BitWriter bw{outJpeg};

    // SOI
    bw.putByte(0xFF); bw.putByte(0xD8);

    // APP0 (JFIF)
    bw.putByte(0xFF); bw.putByte(0xE0);
    bw.putU16(16);
    bw.putByte('J'); bw.putByte('F'); bw.putByte('I'); bw.putByte('F'); bw.putByte(0);
    bw.putByte(1); bw.putByte(1); bw.putByte(0);
    bw.putU16(1); bw.putU16(1);
    bw.putByte(0); bw.putByte(0);

    // DQT (Y + UV)
    bw.putByte(0xFF); bw.putByte(0xDB);
    bw.putU16(2 + 65 + 65);
    bw.putByte(0);
    for (int i = 0; i < 64; ++i) bw.putByte(quantY[i]);
    bw.putByte(1);
    for (int i = 0; i < 64; ++i) bw.putByte(quantUV[i]);

    // SOF0 (Baseline DCT, 4:2:0 subsampling: Y=2x2, Cb=1x1, Cr=1x1)
    bw.putByte(0xFF); bw.putByte(0xC0);
    bw.putU16(8 + 3 * 3);
    bw.putByte(8);
    bw.putU16(uint16_t(height));
    bw.putU16(uint16_t(width));
    bw.putByte(3);
    bw.putByte(1); bw.putByte(0x22); bw.putByte(0); // Y
    bw.putByte(2); bw.putByte(0x11); bw.putByte(1); // Cb
    bw.putByte(3); bw.putByte(0x11); bw.putByte(1); // Cr

    // DHT helper
    auto writeDHT = [&](uint8_t tcTh, const uint8_t bits[16], const uint8_t* vals, int nVals) {
        bw.putByte(0xFF); bw.putByte(0xC4);
        bw.putU16(uint16_t(2 + 1 + 16 + nVals));
        bw.putByte(tcTh);
        for (int i = 0; i < 16; ++i) bw.putByte(bits[i]);
        for (int i = 0; i < nVals; ++i) bw.putByte(vals[i]);
    };
    writeDHT(0x00, kDcYBits,  kDcYVals,  12);
    writeDHT(0x10, kAcYBits,  kAcYVals,  162);
    writeDHT(0x01, kDcUVBits, kDcUVVals, 12);
    writeDHT(0x11, kAcUVBits, kAcUVVals, 162);

    // SOS
    bw.putByte(0xFF); bw.putByte(0xDA);
    bw.putU16(6 + 3 * 2);
    bw.putByte(3);
    bw.putByte(1); bw.putByte(0x00);
    bw.putByte(2); bw.putByte(0x11);
    bw.putByte(3); bw.putByte(0x11);
    bw.putByte(0); bw.putByte(63); bw.putByte(0);

    // Encode 16x16 MCUs (4:2:0)
    int dcY = 0, dcCb = 0, dcCr = 0;
    float yBlk[4][64];
    float cbBlk[64], crBlk[64];

    for (int my = 0; my < height; my += 16) {
        for (int mx = 0; mx < width; mx += 16) {
            std::memset(cbBlk, 0, sizeof(cbBlk));
            std::memset(crBlk, 0, sizeof(crBlk));

            for (int dy = 0; dy < 16; ++dy) {
                int py = std::min(my + dy, height - 1);
                const uint8_t* rowPtr = rgb + size_t(py) * size_t(width) * 3;
                int subY = dy >> 3;
                int ly = dy & 7;

                for (int dx = 0; dx < 16; ++dx) {
                    int px = std::min(mx + dx, width - 1);
                    const uint8_t* p = rowPtr + size_t(px) * 3;
                    float r = float(p[0]);
                    float g = float(p[1]);
                    float b = float(p[2]);

                    float yv  =  0.29900f * r + 0.58700f * g + 0.11400f * b - 128.0f;
                    float cbv = -0.16874f * r - 0.33126f * g + 0.50000f * b;
                    float crv =  0.50000f * r - 0.41869f * g - 0.08131f * b;

                    int subX = dx >> 3;
                    int lx = dx & 7;
                    yBlk[(subY << 1) | subX][(ly << 3) | lx] = yv;

                    int ci = ((dy >> 1) << 3) | (dx >> 1);
                    cbBlk[ci] += cbv * 0.25f;
                    crBlk[ci] += crv * 0.25f;
                }
            }

            for (int b = 0; b < 4; ++b) {
                dcY = encodeBlock(bw, yBlk[b], fdtblY, dcY, gTables.dcY, gTables.acY);
            }
            dcCb = encodeBlock(bw, cbBlk, fdtblUV, dcCb, gTables.dcUV, gTables.acUV);
            dcCr = encodeBlock(bw, crBlk, fdtblUV, dcCr, gTables.dcUV, gTables.acUV);
        }
    }

    bw.flushBits();
    // EOI
    bw.putByte(0xFF); bw.putByte(0xD9);
    return true;
}

} // namespace cs15
