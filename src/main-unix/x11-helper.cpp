/*!
 * @file x11-helper.cpp
 * @brief X11 の画素の読み書きと、画像の拡大・縮小
 * @details 画素値の確保と、BMP・PNG の読み込み、タイルの拡大・縮小を同じ翻訳単位に置いている
 * @todo ヘルパー関数と呼ぶにはごちゃごちゃしすぎているが、整理は将来の課題とする.
 */

#include "system/angband.h"

#ifdef USE_X11

#include "main-unix/x11-gamma-builder.h"
#include "main-unix/x11-helper.h"
#include <X11/Xutil.h>
#include <algorithm>
#include <fmt/format.h>
#include <fstream>
#include <istream>
#include <iterator>
#include <math.h>
#ifdef HAVE_LIBPNG
#include <png.h>
#endif

#ifndef IsModifierKey

/*
 * Keysym macros, used on Keysyms to test for classes of symbols
 * These were stolen from one of the X11 header files
 *
 * Also appears in "main-x11.c".
 */

#define IsKeypadKey(keysym) (((unsigned)(keysym) >= XK_KP_Space) && ((unsigned)(keysym) <= XK_KP_Equal))

#define IsCursorKey(keysym) (((unsigned)(keysym) >= XK_Home) && ((unsigned)(keysym) < XK_Select))

#define IsPFKey(keysym) (((unsigned)(keysym) >= XK_KP_F1) && ((unsigned)(keysym) <= XK_KP_F4))

#define IsFunctionKey(keysym) (((unsigned)(keysym) >= XK_F1) && ((unsigned)(keysym) <= XK_F35))

#define IsMiscFunctionKey(keysym) (((unsigned)(keysym) >= XK_Select) && ((unsigned)(keysym) < XK_KP_Space))

#define IsModifierKey(keysym) (((unsigned)(keysym) >= XK_Shift_L) && ((unsigned)(keysym) <= XK_Hyper_R))

#endif /* IsModifierKey */

static bool gamma_table_ready = false;
static int gamma_val = 0;

/*
 * Hack -- Convert an RGB value to an X11 Pixel, or die.
 */
#ifdef USE_XFT
XftColor create_pixel(Display *dpy, uint8_t red, uint8_t green, uint8_t blue)
#else
uint32_t create_pixel(Display *dpy, uint8_t red, uint8_t green, uint8_t blue)
#endif
{
    Screen *screen = DefaultScreenOfDisplay(dpy);
    Colormap cmap = DefaultColormapOfScreen(screen);
    XColor xcolour;
    if (!gamma_table_ready) {
        concptr str = getenv("ANGBAND_X11_GAMMA");
        if (str != nullptr) {
            gamma_val = atoi(str);
        }

        gamma_table_ready = true;

        /* Only need to build the table if gamma exists */
        if (gamma_val) {
            build_gamma_table(gamma_val);
        }
    }

    /* Hack -- Gamma Correction */
    if (gamma_val > 0) {
        red = gamma_table[red];
        green = gamma_table[green];
        blue = gamma_table[blue];
    }

    /* Build the color */

    xcolour.red = red * 255;
    xcolour.green = green * 255;
    xcolour.blue = blue * 255;
    xcolour.flags = DoRed | DoGreen | DoBlue;

#ifdef USE_XFT
    XftColor color;
    XRenderColor xcol;
    xcol.red = xcolour.red;
    xcol.green = xcolour.green;
    xcol.blue = xcolour.blue;
    xcol.alpha = 0xFFFF;
    if (!XftColorAllocValue(dpy, DefaultVisualOfScreen(screen), cmap, &xcol, &color)) {
        quit(fmt::format("Couldn't allocate bitmap color '#{:02x}{:02x}{:02x}'\n", red, green, blue));
    }

    return color;
#else
    /* Attempt to Allocate the Parsed color */
    if (!(XAllocColor(dpy, cmap, &xcolour))) {
        quit(fmt::format("Couldn't allocate bitmap color '#{:02x}{:02x}{:02x}'\n", red, green, blue));
    }

    return static_cast<uint32_t>(xcolour.pixel);
#endif
}

/*!
 * @brief create_pixel() で確保した色を解放する
 * @param dpy ディスプレイ
 * @param color 解放する色
 * @details TrueColor の画面ではサーバに何も確保していないので、XftColorFree() は何もしない。
 * PseudoColor などの画面では、XAllocColor() で確保したカラーマップのセルを返す。
 */
#ifdef USE_XFT
void free_pixel(Display *dpy, XftColor color)
{
    const auto screen = DefaultScreenOfDisplay(dpy);
    XftColorFree(dpy, DefaultVisualOfScreen(screen), DefaultColormapOfScreen(screen), &color);
}
#else
void free_pixel(Display *dpy, uint32_t color)
{
    // XFreeColors は画素値の並びを unsigned long で受け取る
    unsigned long pixel = color;
    XFreeColors(dpy, DefaultColormapOfScreen(DefaultScreenOfDisplay(dpy)), &pixel, 1, 0);
}
#endif

/*!
 * @brief RGB の値を X の画素値に変える
 * @param dpy ディスプレイ
 * @param red 赤 (0〜255)
 * @param green 緑 (0〜255)
 * @param blue 青 (0〜255)
 * @return X の画素値
 * @details XFT の版の create_pixel() は XftColor を返すので、画素値だけを取り出す。
 */
static uint32_t create_pixel_value(Display *dpy, uint8_t red, uint8_t green, uint8_t blue)
{
#ifdef USE_XFT
    return static_cast<uint32_t>(create_pixel(dpy, red, green, blue).pixel);
#else
    return create_pixel(dpy, red, green, blue);
#endif
}

/*
 * The Win32 "BITMAPFILEHEADER" type.
 */
struct BITMAPFILEHEADER {
    uint16_t bfType;
    uint32_t bfSize;
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    uint32_t bfOffBits;
};

/*
 * The Win32 "BITMAPINFOHEADER" type.
 */
struct BITMAPINFOHEADER {
    uint32_t biSize;
    uint32_t biWidth;
    uint32_t biHeight;
    uint16_t biPlanes;
    uint16_t biBitCount;
    uint32_t biCompresion;
    uint32_t biSizeImage;
    uint32_t biXPelsPerMeter;
    uint32_t biYPelsPerMeter;
    uint32_t biClrUsed;
    uint32_t biClrImportand;
};

/*
 * The Win32 "RGBQUAD" type.
 */
struct RGBQUAD {
    unsigned char b, g, r;
    unsigned char filler;
};

//! 読み込む BMP の幅と高さの上限。幅 × 高さ × 4 バイト (1 画素の最大) が int に収まるようにする
//! (Xlib の XPutPixel() は画素の位置を int で求め、32 ビットの環境では size_t も 32 ビットになる)
constexpr uint32_t MAX_BMP_SIDE = 16384;

/*** Helper functions for system independent file loading. ***/

static byte get_byte(std::istream &is)
{
    /* Get a character, and return it */
    return is.get() & 0xFF;
}

static void rd_byte(std::istream &is, byte *ip)
{
    *ip = get_byte(is);
}

static void rd_u16b(std::istream &is, uint16_t *ip)
{
    (*ip) = get_byte(is);
    (*ip) |= ((uint16_t)(get_byte(is)) << 8);
}

static void rd_u32b(std::istream &is, uint32_t *ip)
{
    (*ip) = get_byte(is);
    (*ip) |= ((uint32_t)(get_byte(is)) << 8);
    (*ip) |= ((uint32_t)(get_byte(is)) << 16);
    (*ip) |= ((uint32_t)(get_byte(is)) << 24);
}

/*
 * Read a Win32 BMP file.
 *
 * This function replaces the old ReadRaw and RemapColors functions.
 *
 * 無圧縮の 4・8・24 ビットの BMP を読む (パレットは 256 色まで)。各行の後ろの詰め物は読み飛ばす。
 */
XImage *ReadBMP(Display *dpy, char *Name)
{
    Visual *visual = DefaultVisual(dpy, DefaultScreen(dpy));

    int depth = DefaultDepth(dpy, DefaultScreen(dpy));

    BITMAPFILEHEADER fileheader;
    BITMAPINFOHEADER infoheader;

    XImage *Res = nullptr;

    char *Data;

    int ncol;

    size_t total;

    int i, j;

    int x, y;

    // パレットに無い番号の画素は、画素値 0 (黒) にする
    uint32_t clr_pixels[256]{};

    /* Open the BMP file */
    std::ifstream f(Name, std::ios::binary);

    /* No such file */
    if (!f) {
        return nullptr;
    }

    /* Read the "BITMAPFILEHEADER" */
    rd_u16b(f, &(fileheader.bfType));
    rd_u32b(f, &(fileheader.bfSize));
    rd_u16b(f, &(fileheader.bfReserved1));
    rd_u16b(f, &(fileheader.bfReserved2));
    rd_u32b(f, &(fileheader.bfOffBits));

    /* Read the "BITMAPINFOHEADER" */
    rd_u32b(f, &(infoheader.biSize));
    rd_u32b(f, &(infoheader.biWidth));
    rd_u32b(f, &(infoheader.biHeight));
    rd_u16b(f, &(infoheader.biPlanes));
    rd_u16b(f, &(infoheader.biBitCount));
    rd_u32b(f, &(infoheader.biCompresion));
    rd_u32b(f, &(infoheader.biSizeImage));
    rd_u32b(f, &(infoheader.biXPelsPerMeter));
    rd_u32b(f, &(infoheader.biYPelsPerMeter));
    rd_u32b(f, &(infoheader.biClrUsed));
    rd_u32b(f, &(infoheader.biClrImportand));

    /* Verify the header */
    // 圧縮した BMP (RLE など) の画素は読めない
    if (f.eof() || (fileheader.bfType != 19778) || (infoheader.biSize != 40) || (infoheader.biCompresion != 0)) {
        quit(fmt::format("Incorrect BMP file format {}", Name));
    }

    // 読めないビット数の BMP は、画像の領域を確保する前に弾く (ヘッダの値だけで決まる確かめは、ここにまとめる)
    if ((infoheader.biBitCount != 4) && (infoheader.biBitCount != 8) && (infoheader.biBitCount != 24)) {
        quit(fmt::format("Illegal biBitCount {} in {}", infoheader.biBitCount, Name));
    }

    // 大きさが 0 の BMP や、大きすぎて画像の大きさの計算があふれる BMP は読まない
    // (上から下に並べた BMP は高さが負になり、符号なしで読むと大きすぎる値になる)
    if ((infoheader.biWidth == 0) || (infoheader.biHeight == 0) || (infoheader.biWidth > MAX_BMP_SIDE) || (infoheader.biHeight > MAX_BMP_SIDE)) {
        quit(fmt::format("Incorrect BMP file format {}", Name));
    }

    /* The two headers above occupy 54 bytes total */
    /* The "bfOffBits" field says where the data starts */
    /* The "biClrUsed" field does not seem to be reliable */
    /* Compute number of colors recorded */
    // ヘッダより前を指す BMP は読まない
    if (fileheader.bfOffBits < 54) {
        quit(fmt::format("Incorrect BMP file format {}", Name));
    }

    // パレットは clr_pixels に入る 256 色までを読む。bfOffBits がもっと後ろを指していれば、
    // そこまでは画素のデータの前の隙間として読み飛ばす
    ncol = static_cast<int>(std::min<size_t>((fileheader.bfOffBits - 54) / 4, std::size(clr_pixels)));

    for (i = 0; i < ncol; i++) {
        RGBQUAD clrg;

        /* Read an "RGBQUAD" */
        rd_byte(f, &(clrg.b));
        rd_byte(f, &(clrg.g));
        rd_byte(f, &(clrg.r));
        rd_byte(f, &(clrg.filler));

        /* Analyze the color */
        clr_pixels[i] = create_pixel_value(dpy, clrg.r, clrg.g, clrg.b);
    }

    /* Determine total bytes needed for image */
    i = 1;
    j = (depth - 1) >> 2;
    while (j >>= 1) {
        i <<= 1;
    }
    const size_t width = infoheader.biWidth;
    total = width * infoheader.biHeight * i;

    /* Allocate image memory */
    Data = (char *)malloc(total);
    if (Data == nullptr) {
        return nullptr;
    }

    Res = XCreateImage(dpy, visual, depth, ZPixmap, 0 /*offset*/, Data, infoheader.biWidth, infoheader.biHeight, 8 /*bitmap_pad*/, 0 /*bytes_per_line*/);

    /* Failure */
    if (Res == nullptr) {
        free(Data);
        return nullptr;
    }

    // 画素のデータは、パレットの直後ではなく bfOffBits の位置から始まる (間に隙間があることがある)
    // パレットの途中で終わっていると、ストリームは失敗の状態のまま seekg() も失敗する
    // (seekg() は eofbit だけを消すので、この後の f.eof() では途中で終わったことを見分けられない)
    f.seekg(fileheader.bfOffBits);
    if (!f) {
        quit(fmt::format("Unexpected end of file in {}", Name));
    }

    // 各行は 4 バイトの倍数になるよう、後ろに詰め物が付いている
    const auto row_bytes = (width * infoheader.biBitCount + 7) / 8;
    const auto row_padding = static_cast<std::streamsize>((4 - row_bytes % 4) % 4);

    for (y = 0; y < static_cast<int>(infoheader.biHeight); y++) {
        int y2 = infoheader.biHeight - y - 1;

        for (x = 0; x < static_cast<int>(infoheader.biWidth); x++) {
            int ch = f.get();

            /* Verify not at end of file XXX XXX */
            if (f.eof()) {
                quit(fmt::format("Unexpected end of file in {}", Name));
            }

            if (infoheader.biBitCount == 24) {
                // 24 ビットの BMP の画素は、青・緑・赤の順に並ぶ
                const auto blue = ch;
                const auto green = f.get();
                const auto red = f.get();

                /* Verify not at end of file XXX XXX */
                if (f.eof()) {
                    quit(fmt::format("Unexpected end of file in {}", Name));
                }

                XPutPixel(Res, x, y2, create_pixel_value(dpy, static_cast<uint8_t>(red), static_cast<uint8_t>(green), static_cast<uint8_t>(blue)));
            } else if (infoheader.biBitCount == 8) {
                XPutPixel(Res, x, y2, clr_pixels[ch]);
            } else if (infoheader.biBitCount == 4) {
                XPutPixel(Res, x, y2, clr_pixels[ch / 16]);
                x++;

                // 幅が奇数のときは、行の最後のバイトの下位 4 ビットは画像の外なので描かない
                if (x < static_cast<int>(infoheader.biWidth)) {
                    XPutPixel(Res, x, y2, clr_pixels[ch % 16]);
                }
            } else {
                /* Technically 1 bit is legal too */
                quit(fmt::format("Illegal biBitCount {} in {}", infoheader.biBitCount, Name));
            }
        }

        f.ignore(row_padding);
    }

    return Res;
}

/* ========================================================*/
/* Code for smooth icon rescaling from Uwe Siems, Jan 2000 */
/* ========================================================*/

/* some static variables for composing and decomposing pixel values into
 * red, green and blue values
 */
static uint32_t redMask, greenMask, blueMask;
static int redShift, greenShift, blueShift;

/*
 * Use smooth rescaling?
 */
bool smoothRescaling = true;

/*
 * GetScaledRow reads a scan from the given XImage, scales it smoothly
 * and returns the red, green and blue values in arrays.
 * The values in this arrays must be divided by a certain value that is
 * calculated in ScaleIcon.
 * x, y is the position, iw is the input width and ow the output width
 * redScan, greenScan and blueScan must be sufficiently sized
 */
static void GetScaledRow(XImage *Im, int x, int y, int iw, int ow, uint64_t *redScan, uint64_t *greenScan, uint64_t *blueScan)
{
    int xi, si, sifrac, ci, cifrac, addWhole, addFrac;
    uint32_t pix;
    int prevRed, prevGreen, prevBlue, nextRed, nextGreen, nextBlue;
    bool getNextPix;

    if (iw == ow) {
        /* unscaled */
        for (xi = 0; xi < ow; xi++) {
            pix = static_cast<uint32_t>(XGetPixel(Im, x + xi, y));
            redScan[xi] = (pix >> redShift) & redMask;
            greenScan[xi] = (pix >> greenShift) & greenMask;
            blueScan[xi] = (pix >> blueShift) & blueMask;
        }
    } else if (iw < ow) {
        /* scaling by subsampling (grow) */
        iw--;
        ow--;
        /* read first pixel: */
        pix = static_cast<uint32_t>(XGetPixel(Im, x, y));
        nextRed = static_cast<int>((pix >> redShift) & redMask);
        nextGreen = static_cast<int>((pix >> greenShift) & greenMask);
        nextBlue = static_cast<int>((pix >> blueShift) & blueMask);
        prevRed = nextRed;
        prevGreen = nextGreen;
        prevBlue = nextBlue;
        /* si and sifrac give the subsampling position: */
        si = x;
        sifrac = 0;
        /* getNextPix tells us, that we need the next pixel */
        getNextPix = true;

        for (xi = 0; xi <= ow; xi++) {
            if (getNextPix) {
                prevRed = nextRed;
                prevGreen = nextGreen;
                prevBlue = nextBlue;
                if (xi < ow) {
                    /* only get next pixel if in same icon */
                    pix = static_cast<uint32_t>(XGetPixel(Im, si + 1, y));
                    nextRed = static_cast<int>((pix >> redShift) & redMask);
                    nextGreen = static_cast<int>((pix >> greenShift) & greenMask);
                    nextBlue = static_cast<int>((pix >> blueShift) & blueMask);
                }
            }

            /* calculate subsampled color values: */
            /* division by ow occurs in ScaleIcon */
            // 成分と出力幅の積が 32bit を超えても桁が落ちないよう、幅の側を 64bit にする
            const uint64_t span = ow - sifrac;
            const uint64_t frac = sifrac;
            redScan[xi] = span * prevRed + frac * nextRed;
            greenScan[xi] = span * prevGreen + frac * nextGreen;
            blueScan[xi] = span * prevBlue + frac * nextBlue;

            /* advance sampling position: */
            sifrac += iw;
            if (sifrac >= ow) {
                si++;
                sifrac -= ow;
                getNextPix = true;
            } else {
                getNextPix = false;
            }
        }
    } else {
        /* scaling by averaging (shrink) */
        /* width of an output pixel in input pixels: */
        addWhole = iw / ow;
        addFrac = iw % ow;
        /* start position of the first output pixel: */
        si = x;
        sifrac = 0;
        /* get first input pixel: */
        const uint64_t output_width = ow;
        pix = static_cast<uint32_t>(XGetPixel(Im, x, y));
        nextRed = static_cast<int>((pix >> redShift) & redMask);
        nextGreen = static_cast<int>((pix >> greenShift) & greenMask);
        nextBlue = static_cast<int>((pix >> blueShift) & blueMask);
        for (xi = 0; xi < ow; xi++) {
            /* find endpoint of the current output pixel: */
            ci = si + addWhole;
            cifrac = sifrac + addFrac;
            if (cifrac >= ow) {
                ci++;
                cifrac -= ow;
            }
            /* take fraction of current input pixel (starting segment): */
            const uint64_t span = ow - sifrac;
            redScan[xi] = span * nextRed;
            greenScan[xi] = span * nextGreen;
            blueScan[xi] = span * nextBlue;
            si++;
            /* add values for whole pixels: */
            while (si < ci) {
                pix = static_cast<uint32_t>(XGetPixel(Im, si, y));
                // 成分と出力幅の積が 32bit を超えても桁が落ちないよう、64bit で足す
                redScan[xi] += ((pix >> redShift) & redMask) * output_width;
                greenScan[xi] += ((pix >> greenShift) & greenMask) * output_width;
                blueScan[xi] += ((pix >> blueShift) & blueMask) * output_width;
                si++;
            }
            /* add fraction of current input pixel (ending segment): */
            if (xi < ow - 1) {
                /* only get next pixel if still in icon: */
                pix = static_cast<uint32_t>(XGetPixel(Im, si, y));
                nextRed = static_cast<int>((pix >> redShift) & redMask);
                nextGreen = static_cast<int>((pix >> greenShift) & greenMask);
                nextBlue = static_cast<int>((pix >> blueShift) & blueMask);
            }
            sifrac = cifrac;
            if (sifrac > 0) {
                const uint64_t frac = sifrac;
                redScan[xi] += frac * nextRed;
                greenScan[xi] += frac * nextGreen;
                blueScan[xi] += frac * nextBlue;
            }
        }
    }
}

/*
 * PutRGBScan takes arrays for red, green and blue and writes pixel values
 * according to this values in the XImage-structure. w is the number of
 * pixels to write and div is the value by which all red/green/blue values
 * are divided first.
 */
static void PutRGBScan(XImage *Im, int x, int y, int w, int div, uint64_t *redScan, uint64_t *greenScan, uint64_t *blueScan)
{
    const uint64_t divisor = div;
    const auto adj = divisor / 2;
    for (auto xi = 0; xi < w; xi++) {
        const auto pix = static_cast<uint32_t>(((((redScan[xi] + adj) / divisor) & redMask) << redShift) + ((((greenScan[xi] + adj) / divisor) & greenMask) << greenShift) + ((((blueScan[xi] + adj) / divisor) & blueMask) << blueShift));
        XPutPixel(Im, x + xi, y, pix);
    }
}

/*
 * ScaleIcon transfers an area from XImage ImIn, locate (x1,y1) to ImOut,
 * locate (x2, y2).
 * Source size is (ix, iy) and destination size is (ox, oy).
 * It does this by getting icon scan line from GetScaledScan and handling
 * them the same way as pixels are handled in GetScaledScan.
 * This even allows icons to be scaled differently in horizontal and
 * vertical directions (eg. shrink horizontal, grow vertical).
 */
static void ScaleIcon(XImage *ImIn, XImage *ImOut, int x1, int y1, int x2, int y2, int ix, int iy, int ox, int oy)
{
    int div;
    int xi, yi, si, sifrac, ci, cifrac, addWhole, addFrac;

    /* buffers for pixel rows: */
    // 出力の幅 (拡大したタイルの幅) の分だけ確保する。2 倍幅のタイルや大きなフォントでは 32 画素を超える。
    // 色の成分と画素数の積は 32bit を超えることがあるので、合計は 64bit で持つ
    std::vector<uint64_t> prevRed(ox);
    std::vector<uint64_t> prevGreen(ox);
    std::vector<uint64_t> prevBlue(ox);
    std::vector<uint64_t> nextRed(ox);
    std::vector<uint64_t> nextGreen(ox);
    std::vector<uint64_t> nextBlue(ox);
    std::vector<uint64_t> tempRed(ox);
    std::vector<uint64_t> tempGreen(ox);
    std::vector<uint64_t> tempBlue(ox);

    bool getNextRow;

    /* get divider value for the horizontal scaling: */
    if (ix == ox) {
        div = 1;
    } else if (ix < ox) {
        div = ox - 1;
    } else {
        div = ix;
    }

    if (iy == oy) {
        /* no scaling needed vertically: */
        for (yi = 0; yi < oy; yi++) {
            GetScaledRow(ImIn, x1, y1 + yi, ix, ox, tempRed.data(), tempGreen.data(), tempBlue.data());
            PutRGBScan(ImOut, x2, y2 + yi, ox, div, tempRed.data(), tempGreen.data(), tempBlue.data());
        }
    } else if (iy < oy) {
        /* scaling by subsampling (grow): */
        iy--;
        oy--;
        div *= oy;
        /* get first row: */
        GetScaledRow(ImIn, x1, y1, ix, ox, nextRed.data(), nextGreen.data(), nextBlue.data());
        /* si and sifrac give the subsampling position: */
        si = y1;
        sifrac = 0;
        /* getNextRow tells us, that we need the next row */
        getNextRow = true;
        for (yi = 0; yi <= oy; yi++) {
            if (getNextRow) {
                for (xi = 0; xi < ox; xi++) {
                    prevRed[xi] = nextRed[xi];
                    prevGreen[xi] = nextGreen[xi];
                    prevBlue[xi] = nextBlue[xi];
                }
                if (yi < oy) {
                    /* only get next row if in same icon */
                    GetScaledRow(ImIn, x1, si + 1, ix, ox, nextRed.data(), nextGreen.data(), nextBlue.data());
                }
            }

            /* calculate subsampled color values: */
            /* division by oy occurs in PutRGBScan */
            for (xi = 0; xi < ox; xi++) {
                tempRed[xi] = prevRed[xi] * (oy - sifrac) + nextRed[xi] * sifrac;
                tempGreen[xi] = prevGreen[xi] * (oy - sifrac) + nextGreen[xi] * sifrac;
                tempBlue[xi] = prevBlue[xi] * (oy - sifrac) + nextBlue[xi] * sifrac;
            }

            /* write row to output image: */
            PutRGBScan(ImOut, x2, y2 + yi, ox, div, tempRed.data(), tempGreen.data(), tempBlue.data());

            /* advance sampling position: */
            sifrac += iy;
            if (sifrac >= oy) {
                si++;
                sifrac -= oy;
                getNextRow = true;
            } else {
                getNextRow = false;
            }
        }
    } else {
        /* scaling by averaging (shrink) */
        div *= iy;
        /* height of a output row in input rows: */
        addWhole = iy / oy;
        addFrac = iy % oy;
        /* start position of the first output row: */
        si = y1;
        sifrac = 0;
        /* get first input row: */
        GetScaledRow(ImIn, x1, y1, ix, ox, nextRed.data(), nextGreen.data(), nextBlue.data());
        for (yi = 0; yi < oy; yi++) {
            /* find endpoint of the current output row: */
            ci = si + addWhole;
            cifrac = sifrac + addFrac;
            if (cifrac >= oy) {
                ci++;
                cifrac -= oy;
            }
            /* take fraction of current input row (starting segment): */
            for (xi = 0; xi < ox; xi++) {
                tempRed[xi] = nextRed[xi] * (oy - sifrac);
                tempGreen[xi] = nextGreen[xi] * (oy - sifrac);
                tempBlue[xi] = nextBlue[xi] * (oy - sifrac);
            }
            si++;
            /* add values for whole pixels: */
            while (si < ci) {
                GetScaledRow(ImIn, x1, si, ix, ox, nextRed.data(), nextGreen.data(), nextBlue.data());
                for (xi = 0; xi < ox; xi++) {
                    tempRed[xi] += nextRed[xi] * oy;
                    tempGreen[xi] += nextGreen[xi] * oy;
                    tempBlue[xi] += nextBlue[xi] * oy;
                }
                si++;
            }
            /* add fraction of current input row (ending segment): */
            if (yi < oy - 1) {
                /* only get next row if still in icon: */
                GetScaledRow(ImIn, x1, si, ix, ox, nextRed.data(), nextGreen.data(), nextBlue.data());
            }
            sifrac = cifrac;
            for (xi = 0; xi < ox; xi++) {
                tempRed[xi] += nextRed[xi] * sifrac;
                tempGreen[xi] += nextGreen[xi] * sifrac;
                tempBlue[xi] += nextBlue[xi] * sifrac;
            }
            /* write row to output image: */
            PutRGBScan(ImOut, x2, y2 + yi, ox, div, tempRed.data(), tempGreen.data(), tempBlue.data());
        }
    }
}

/*!
 * @brief 拡大・縮小した画像を書き込む空の画像を作る
 * @param dpy ディスプレイ
 * @param Im 元の画像 (深さと画素のビット数を揃える)
 * @param width 幅 (画素)
 * @param height 高さ (画素)
 * @return 作った画像。画素の領域や画像を作れなければ nullptr
 */
static XImage *create_resized_image(Display *dpy, const XImage *Im, int width, int height)
{
    auto *data = static_cast<char *>(malloc(static_cast<size_t>(width) * height * Im->bits_per_pixel / 8));
    if (data == nullptr) {
        return nullptr;
    }
    auto *image = XCreateImage(dpy, DefaultVisual(dpy, DefaultScreen(dpy)), Im->depth, ZPixmap, 0, data, width, height, 32, 0);
    if (image == nullptr) {
        free(data);
    }
    return image;
}

static XImage *ResizeImageSmooth(Display *dpy, XImage *Im, int ix, int iy, int ox, int oy)
{
    int width1, height1, width2, height2;
    int x1, x2, y1, y2;

    XImage *Tmp;

    width1 = Im->width;
    height1 = Im->height;

    width2 = ox * width1 / ix;
    height2 = oy * height1 / iy;

    Tmp = create_resized_image(dpy, Im, width2, height2);
    if (Tmp == nullptr) {
        return nullptr;
    }

    /* compute values for decomposing pixel into color values: */
    redMask = static_cast<uint32_t>(Im->red_mask);
    redShift = 0;
    while ((redMask & 1) == 0) {
        redShift++;
        redMask >>= 1;
    }
    greenMask = static_cast<uint32_t>(Im->green_mask);
    greenShift = 0;
    while ((greenMask & 1) == 0) {
        greenShift++;
        greenMask >>= 1;
    }
    blueMask = static_cast<uint32_t>(Im->blue_mask);
    blueShift = 0;
    while ((blueMask & 1) == 0) {
        blueShift++;
        blueMask >>= 1;
    }

    /* scale each icon: */
    for (y1 = 0, y2 = 0; (y1 < height1) && (y2 < height2); y1 += iy, y2 += oy) {
        for (x1 = 0, x2 = 0; (x1 < width1) && (x2 < width2); x1 += ix, x2 += ox) {
            ScaleIcon(Im, Tmp, x1, y1, x2, y2, ix, iy, ox, oy);
        }
    }

    return Tmp;
}

/*!
 * @brief 画像をタイルごとに拡大・縮小する
 * @param dpy ディスプレイ
 * @param Im 元の画像
 * @param ix 元のタイルの幅 (画素)
 * @param iy 元のタイルの高さ (画素)
 * @param ox 拡大・縮小したタイルの幅 (画素)
 * @param oy 拡大・縮小したタイルの高さ (画素)
 * @return 拡大・縮小した画像。画素の領域や画像を作れなければ nullptr
 */
XImage *ResizeImage(Display *dpy, XImage *Im, int ix, int iy, int ox, int oy)
{
    Visual *visual = DefaultVisual(dpy, DefaultScreen(dpy));

    int width1, height1, width2, height2;
    int x1, x2, y1, y2, Tx, Ty;
    int dx1, dx2, dy1, dy2;

    XImage *Tmp;

    if (smoothRescaling && (ix != ox || iy != oy) && visual->c_class == TrueColor) {
        return ResizeImageSmooth(dpy, Im, ix, iy, ox, oy);
    }

    width1 = Im->width;
    height1 = Im->height;

    width2 = ox * width1 / ix;
    height2 = oy * height1 / iy;

    Tmp = create_resized_image(dpy, Im, width2, height2);
    if (Tmp == nullptr) {
        return nullptr;
    }

    if (ix > ox) {
        dx1 = ix;
        dx2 = ox;
    } else {
        dx1 = ox;
        dx2 = ix;
    }

    if (iy > oy) {
        dy1 = iy;
        dy2 = oy;
    } else {
        dy1 = oy;
        dy2 = iy;
    }

    Ty = dy1 / 2;

    for (y1 = 0, y2 = 0; (y1 < height1) && (y2 < height2);) {
        Tx = dx1 / 2;

        for (x1 = 0, x2 = 0; (x1 < width1) && (x2 < width2);) {
            XPutPixel(Tmp, x2, y2, XGetPixel(Im, x1, y1));

            if (ix > ox) {
                ++x1;
            } else {
                ++x2;
            }

            Tx -= dx2;
            if (Tx < 0) {
                Tx += dx1;
                if (ix > ox) {
                    ++x2;
                } else {
                    ++x1;
                }
            }
        }

        if (iy > oy) {
            ++y1;
        } else {
            ++y2;
        }

        Ty -= dy2;
        if (Ty < 0) {
            Ty += dy1;
            if (iy > oy) {
                ++y2;
            } else {
                ++y1;
            }
        }
    }

    return Tmp;
}

#ifdef HAVE_LIBPNG
/*!
 * @brief PNG を読み込む
 * @param path 画像のパス
 * @return 読み込んだ画像。読み込めなければ tl::nullopt
 * @details 半透明の画素は黒に重ねた色にする (Windows 版の GDI+ での読み込みと揃える)。
 */
tl::optional<RgbImage> read_png(const std::filesystem::path &path)
{
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, path.string().data())) {
        return tl::nullopt;
    }

    image.format = PNG_FORMAT_RGB;
    std::vector<png_byte> buffer(PNG_IMAGE_SIZE(image));
    const png_color background{ 0, 0, 0 };
    if (!png_image_finish_read(&image, &background, buffer.data(), 0, nullptr)) {
        png_image_free(&image);
        return tl::nullopt;
    }

    RgbImage result{ static_cast<int>(image.width), static_cast<int>(image.height), {} };
    result.pixels.resize(static_cast<size_t>(image.width) * image.height);
    for (size_t i = 0; i < result.pixels.size(); ++i) {
        result.pixels[i] = (uint32_t{ buffer[i * 3] } << 16) | (uint32_t{ buffer[i * 3 + 1] } << 8) | buffer[i * 3 + 2];
    }
    return result;
}
#endif

#endif /* USE_X11 */
