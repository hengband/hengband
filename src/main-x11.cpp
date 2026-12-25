/*!
 * @file main-x11.cpp
 * @brief X11 版のフロントエンド
 *
 * @details
 *
 * Copyright (c) Hengband Dev Team, 2000 - 2026
 *
 * 【全体の概要】
 * このファイルは、変愚蛮怒およびそのフォークを Unix/Linux 環境で動作させるための X11 固有部分を実装する。
 *
 * 【ライセンス条項】
 * Moria/Angband使用許諾
 * Copyright (c) 1997 Ben Harrison, Skirmantas Kligys, and others
 *
 * This software may be copied and distributed for educational, research,
 * and not for profit purposes provided that this copyright and statement
 * are included in all such copies.  Other copyrights may also apply.
 *
 * このソフトウェアは教育や研究のためならば、そして利益を目的としないのならば複写および配布してよい。
 * ただし、配布する全てのコピーにこの著作権表記と使用許諾文章が記載されていなければならない。
 * この表記に加えて別の著作権も適用する事ができる。
 *
 * 【X11 固有実装】
 * サブウィンドウは 7 つとも作り、閉じるボタンで隠し、Ctrl+Alt+1〜7 で表示と非表示を切り替える。コマンドラインの -n は先頭から表示する数。
 * Ctrl+Alt+`+`・Ctrl+Alt+`-` と Ctrl+ホイールで、そのウィンドウのフォントを一段大きく・小さくする。
 * 表示の有無・フォント・大きさ・位置は、終了時にユーザーディレクトリの x11.json に保存し、次の起動で使う。
 * フォントの種類 (TrueType かビットマップか) も保存し、次の起動で使う。下の環境変数とコマンドラインの -n・-ft・-fb は x11.json より優先する。
 * ただしフォントの環境変数があり、-ft・-fb が無いときは、保存した種類を使わずビルドの既定の種類にする。
 *
 *
 * 【フォーク元の開発者】
 * 原著作者 (Moria; written in VMS Pascal)：(The late) Robert Alan Koeneke, 1983
 * Unix版への移植 (UMoria; written in C)：James E. Wilson, 1987
 * Angband：Alex Cutler, Andy Astrand, 1990
 * PC Angband：Charles Teague, 1993
 * Zangband：Topi Ylinen, Robert Ruehlmann, Paul Sexton, Heino Vander Sanden, and others, 1994
 * Angband Windows版：
 * Ben Harrison (benh@phial.com),
 * Skirmantas Kligys (kligys@scf.usc.edu),
 * Ross E. Becker (beckerr@cis.ohio-state.edu),
 * Chris R. Martin (crm7479@tam2000.tamu.edu), and others, 1997
 */

/*
 * The following shell script can be used to launch Angband, assuming that
 * it was extracted into "~/Angband", and compiled using "USE_X11", on a
 * Linux machine, with a 1280x1024 screen, using 6 windows (with the given
 * characteristics), with gamma correction of 1.8 -> (1 / 1.8) * 256 = 142,
 * and without graphics (add "-g" for graphics).  Just copy this comment
 * into a file, remove the leading " * " characters (and the head/tail of
 * this comment), and make the file executable.
 *
 *
 * #!/bin/csh
 *
 * # Describe attempt
 * echo "Launching angband..."
 * sleep 2
 *
 * # Main window
 * setenv ANGBAND_X11_FONT_0 10x20
 * setenv ANGBAND_X11_AT_X_0 5
 * setenv ANGBAND_X11_AT_Y_0 510
 *
 * # Message window
 * setenv ANGBAND_X11_FONT_1 8x13
 * setenv ANGBAND_X11_AT_X_1 5
 * setenv ANGBAND_X11_AT_Y_1 22
 * setenv ANGBAND_X11_ROWS_1 35
 *
 * # Inventory window
 * setenv ANGBAND_X11_FONT_2 8x13
 * setenv ANGBAND_X11_AT_X_2 635
 * setenv ANGBAND_X11_AT_Y_2 182
 * setenv ANGBAND_X11_ROWS_3 23
 *
 * # Equipment window
 * setenv ANGBAND_X11_FONT_3 8x13
 * setenv ANGBAND_X11_AT_X_3 635
 * setenv ANGBAND_X11_AT_Y_3 22
 * setenv ANGBAND_X11_ROWS_3 12
 *
 * # Monster recall window
 * setenv ANGBAND_X11_FONT_4 6x13
 * setenv ANGBAND_X11_AT_X_4 817
 * setenv ANGBAND_X11_AT_Y_4 847
 * setenv ANGBAND_X11_COLS_4 76
 * setenv ANGBAND_X11_ROWS_4 11
 *
 * # Object recall window
 * setenv ANGBAND_X11_FONT_5 6x13
 * setenv ANGBAND_X11_AT_X_5 817
 * setenv ANGBAND_X11_AT_Y_5 520
 * setenv ANGBAND_X11_COLS_5 76
 * setenv ANGBAND_X11_ROWS_5 24
 *
 * # The build directory
 * cd ~/Angband
 *
 * # Gamma correction
 * setenv ANGBAND_X11_GAMMA 142
 *
 * # Launch Angband
 * # 上のフォント名はビットマップフォントのものなので、Xft 版でも -fb でビットマップフォントを使う
 * ./src/hengband -mx11 -- -fb -n6 &
 *
 */

#include "cmd-io/macro-util.h"
#include "cmd-visual/cmd-draw.h"
#include "core/special-internal-keys.h"
#include "core/visuals-reseter.h"
#include "game-option/runtime-arguments.h"
#include "game-option/special-options.h"
#include "io/files-util.h"
#include "io/screen-util.h"
#include "locale/character-encoding.h"
#include "locale/japanese.h"
#include "locale/multibyte-char.h"
#include "main-unix/unix-music.h"
#include "main-unix/unix-sound.h"
#include "main-unix/x11-font-choice.h"
#include "main-unix/x11-font-size.h"
#include "main-unix/x11-settings-menu.h"
#include "main-unix/x11-settings.h"
#include "main-unix/x11-type-string.h"
#include "main-unix/x11/x11-terminal-operations.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "system/angband-system.h"
#include "system/angband.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "system/system-variables.h"
#include "term/gameterm.h"
#include "term/term-color-types.h"
#include "term/tile-layout.h"
#include "term/z-term.h"
#include "util/angband-files.h"
#include "util/bit-flags-calculator.h"
#include "util/enum-converter.h"
#include "util/enum-range.h"
#include "util/finalizer.h"
#include "util/int-char-converter.h"
#include "util/string-processor.h"
#include "view/actor-readability.h"
#include "view/display-messages.h"
#include "view/display-symbol.h"
#include "view/map-tile-layout.h"
#include "view/original-monster-catalog.h"
#include "view/original-symbol-tiles.h"
#include "view/original-tiles.h"
#include "world/world.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fmt/format.h>
#include <limits>
#include <map>
#include <memory>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <tl/expected.hpp>
#include <tl/optional.hpp>
#include <tuple>
#include <utility>
#include <vector>
/*
 * Available graphic modes
 */
enum : byte {
    GRAPHICS_NONE = 0,
    GRAPHICS_ORIGINAL = 1,
    GRAPHICS_ADAM_BOLT = 2,
    GRAPHICS_HENGBAND = 3,
    GRAPHICS_ORIGINAL_TERRAIN = 4,
};

#ifdef USE_X11
#ifndef __MAKEDEPEND__
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/keysymdef.h>
#ifdef USE_LOCALE
#include <X11/Xlocale.h>
#endif
#include <X11/Xatom.h>
#endif /* __MAKEDEPEND__ */

#ifdef USE_XFT
#include <X11/Xft/Xft.h>
#endif

/*
 * Include some helpful X11 code.
 */
#include "main-unix/x11-helper.h"

/*
 * Notes on Colors:
 *
 *   1) On a monochrome (or "fake-monochrome") display, all colors
 *   will be "cast" to "fg," except for the bg color, which is,
 *   obviously, cast to "bg".  Thus, one can ignore this setting.
 *
 *   2) Because of the inner functioning of the color allocation
 *   routines, colors may be specified as (a) a typical color name,
 *   (b) a hexidecimal color specification (preceded by a pound sign),
 *   or (c) by strings such as "fg", "bg", "zg".
 *
 *   3) Due to the workings of the init routines, many colors
 *   may also be dealt with by their actual pixel values.  Note that
 *   the pixel with all bits set is "zg = (1<<metadpy->depth)-1", which
 *   is not necessarily either black or white.
 */

/**** Generic Types ****/

/*
 * An X11 pixell specifier
 * When compiled with XFT support, keep both XftColor and raw pixel value
 * so both XFT and bitmap code can be compiled and selected at runtime.
 */
typedef struct {
#ifdef USE_XFT
    XftColor xft;
#endif
    uint32_t pixel;
} Pixell;

/*
 * A structure summarizing a given Display.
 *
 *	- The Display itself
 *	- The default Screen for the display
 *	- The virtual root (usually just the root)
 *	- The default colormap (from a macro)
 *
 *	- The "name" of the display
 *
 *	- The socket to listen to for events
 *
 *	- The width of the display screen (from a macro)
 *	- The height of the display screen (from a macro)
 *	- The bit depth of the display screen (from a macro)
 *
 *	- The black Pixell (from a macro)
 *	- The white Pixell (from a macro)
 *
 *	- The background Pixell (default: black)
 *	- The foreground Pixell (default: white)
 *	- The maximal Pixell (Equals: ((2 ^ depth)-1), is usually ugly)
 *
 *	- Bit Flag: Force all colors to black and white (default: !color)
 *	- Bit Flag: Allow the use of color (default: depth > 1)
 *	- Bit Flag: We created 'dpy', and so should nuke it when done.
 */
struct metadpy {
    Display *dpy;
    Screen *screen;
    Window root;
    Colormap cmap;
#ifdef USE_XIM
    XIM xim;
#endif

    char *name;

    int fd;

    uint width;
    uint height;
    uint depth;

    Pixell black;
    Pixell white;

    Pixell bg;
    Pixell fg;
    uint32_t zg;

    uint mono : 1;
    uint color : 1;
    uint nuke : 1;
};

/*
 * A Structure summarizing Window Information.
 *
 * I assume that a window is at most 30000 pixels on a side.
 * I assume that the root windw is also at most 30000 square.
 *
 *	- The Window
 *	- The current Input Event Mask
 *
 *	- The location of the window
 *	- The width, height of the window
 *	- The border width of this window
 *
 *	- Byte: 1st Extra byte
 *
 *	- Bit Flag: This window is currently Mapped
 *	- Bit Flag: This window needs to be redrawn
 *	- Bit Flag: This window has been resized
 *
 *	- Bit Flag: We should nuke 'win' when done with it
 *
 *	- Bit Flag: 1st extra flag
 *	- Bit Flag: 2nd extra flag
 *	- Bit Flag: 3rd extra flag
 *	- Bit Flag: 4th extra flag
 */
struct infowin {
    Window win;
#ifdef USE_XIM
    XIC xic;
    uint32_t xic_mask;
#endif
#ifdef USE_XFT
    XftDraw *draw;
#endif
    Drawable drawable; //!< 文字やタイルを描く先。ウィンドウ以上の大きさのオフスクリーン
    int16_t buffer_w, buffer_h; //!< オフスクリーンの大きさ (ウィンドウを縮めても小さくしない)

    //! オフスクリーンでまだウィンドウへ写していない範囲 (画素。right・bottom は含まない)。空なら left >= right
    int16_t dirty_left, dirty_top, dirty_right, dirty_bottom;

    uint32_t mask;

    int16_t ox, oy;
    int16_t x, y;
    int16_t w, h;
    uint16_t b;

    byte byte1;

    uint mapped : 1;
    uint redraw : 1;
    uint resize : 1;

    uint nuke : 1;

    uint flag1 : 1;
    uint flag2 : 1;
    uint flag3 : 1;
    uint flag4 : 1;
};

/*
 * A Structure summarizing Operation+Color Information
 *
 *	- The actual GC corresponding to this info
 *
 *	- The Foreground Pixell Value
 *	- The Background Pixell Value
 *
 *	- Num (0-15): The operation code (As in Clear, Xor, etc)
 *	- Bit Flag: The GC is in stipple mode
 *	- Bit Flag: Destroy 'gc' at Nuke time.
 */
struct infoclr {
    GC gc;

    Pixell fg;
    Pixell bg;

    uint code : 4;
    uint stip : 1;
    uint nuke : 1;
};

/*
 * A Structure to Hold Font Information
 *
 *	- The 'XFontStruct*' (yields the 'Font')
 *
 *	- The font name
 *
 *	- The default character width
 *	- The default character height
 *	- The default character ascent
 *
 *	- Flag: Nuke info when done
 */
struct infofnt {
#ifdef USE_XFT
    XftFont *xft_info;
#endif
    XFontSet fontset_info;
    std::string name;

    int16_t wid;
    int16_t twid;
    int16_t hgt;
    int16_t asc;
    //! 文字がセルの外へはみ出しうる幅 (画素)。斜体のフォントなどで、文字の一部が左右のセルにかかる
    int16_t ink_left;
    int16_t ink_right;

    uint nuke : 1;
};

/* Set current metadpy (Metadpy) to 'M' */
#define Metadpy_set(M) Metadpy = M

/* Initialize 'M' using Display 'D' */
#define Metadpy_init_dpy(D) Metadpy_init_2(D, cnullptr)

/* Initialize 'M' using a Display named 'N' */
#define Metadpy_init_name(N) Metadpy_init_2((Display *)(nullptr), N)

/* Initialize 'M' using the standard Display */
#define Metadpy_init() Metadpy_init_name("")

/* Init an infowin by giving father as an (info_win*) (or nullptr), and data */
#define Infowin_init_dad(D, X, Y, W, H, B, FG, BG) Infowin_init_data(((D) ? ((D)->win) : (Window)(None)), X, Y, W, H, B, FG, BG)

/* Init a top level infowin by pos,size,bord,Colors */
#define Infowin_init_top(X, Y, W, H, B, FG, BG) Infowin_init_data(None, X, Y, W, H, B, FG, BG)

/* Request a new standard window by giving Dad infowin and X,Y,W,H */
#define Infowin_init_std(D, X, Y, W, H, B) Infowin_init_dad(D, X, Y, W, H, B, Metadpy->fg, Metadpy->bg)

/* Set the current Infowin */
#define Infowin_set(I) (Infowin = (I))

/* Set the current Infoclr */
#define Infoclr_set(C) (Infoclr = (C))

#define Infoclr_init_ppo(F, B, O, M) Infoclr_init_data(F, B, O, M)

#define Infoclr_init_cco(F, B, O, M) Infoclr_init_ppo(Infoclr_Pixell(F), Infoclr_Pixell(B), O, M)

#define Infoclr_init_ppn(F, B, O, M) Infoclr_init_ppo(F, B, Infoclr_Opcode(O), M)

#define Infoclr_init_ccn(F, B, O, M) Infoclr_init_cco(F, B, Infoclr_Opcode(O), M)

/* Set the current infofnt */
#define Infofnt_set(I) (Infofnt = (I))

/* Errr: Expose Infowin */
#define Infowin_expose() (!(Infowin->redraw = 1))

/* Errr: Unxpose Infowin */
#define Infowin_unexpose() (Infowin->redraw = 0)

/*
 * The "default" values
 */
static metadpy metadpy_default;

/*
 * The "current" variables
 */
static metadpy *Metadpy = &metadpy_default;
static infowin *Infowin = (infowin *)(nullptr);
#ifdef USE_XIM
static infowin *Focuswin = (infowin *)(nullptr);
#endif
static infoclr *Infoclr = (infoclr *)(nullptr);
static infofnt *Infofnt = (infofnt *)(nullptr);
#ifdef USE_XFT
static bool use_xft_runtime = true;
#else
static bool use_xft_runtime = false;
#endif

static XErrorHandler default_x_error_handler = nullptr; //!< Xlib の既定のエラーハンドラ (プロセスを終了させる)
static bool is_replying_selection = false; //!< ほかのアプリへ選択範囲の返事を送っている間か
static bool is_moving_focus = false; //!< 入力を移している間か (隠したサブウィンドウからメインのウィンドウへ、メニューで出したサブウィンドウからメニューへ)
static std::pair<unsigned int, Time> last_key_release{}; //!< 最後に離したキーのキーコードと時刻。サブウィンドウの切り替えで自動リピートを見分けるのに使う
static std::string selection_reply_error; //!< 選択範囲の返事を送る間に最初に起きたエラーの説明。起きていなければ空

/*!
 * @brief キーを押したイベントが、押したままにしたときの自動リピートかを調べる
 * @param ev キーを押したイベント
 * @return 自動リピートなら true
 * @details 自動リピートは、同じキーの KeyRelease と KeyPress を同じ時刻で繰り返す
 */
bool is_auto_repeat(const XKeyEvent &ev)
{
    return last_key_release == std::make_pair(ev.keycode, ev.time);
}

/*!
 * @brief X のエラーを受け取る
 * @param dpy エラーが起きたディスプレイ
 * @param error エラーの内容
 * @return 続ける場合は 0
 * @details 選択範囲を求めた相手のウィンドウへの書き込みや通知は、相手が返事を待たずに
 * ウィンドウを閉じたり、相手の要求が不正だったりすると失敗する。ゲームの続行には差し支えないので、
 * 返事を送る間 (paste_x11_send()) のエラーは記録だけして続ける。
 * 入力を移す間 (hide_subwindow()・return_focus_to_settings_menu()) のエラーも、移せないだけなので無視する。
 * それ以外のエラーは、これまでどおり Xlib の既定のハンドラに任せる (終了する)。
 */
static int handle_x_error(Display *dpy, XErrorEvent *error)
{
    // 入力を移す先のウィンドウは、最小化された直後などで表示されていないことがある (BadMatch)。移せなくてもゲームは続けられる
    if (is_moving_focus) {
        return 0;
    }

    if (!is_replying_selection) {
        return default_x_error_handler(dpy, error);
    }

    if (selection_reply_error.empty()) {
        char text[256]{};
        XGetErrorText(dpy, error->error_code, text, sizeof(text));
        selection_reply_error = text;
    }

    return 0;
}

/*
 * Init the current metadpy, with various initialization stuff.
 *
 * Inputs:
 *	dpy:  The Display* to use (if nullptr, create it)
 *	name: The name of the Display (if nullptr, the current)
 *
 * Notes:
 *	If 'name' is nullptr, but 'dpy' is set, extract name from dpy
 *	If 'dpy' is nullptr, then Create the named Display
 *	If 'name' is nullptr, and so is 'dpy', use current Display
 *
 * Return -1 if no Display given, and none can be opened.
 */
static errr Metadpy_init_2(Display *dpy, concptr name)
{
    metadpy *m = Metadpy;
    if (!dpy) {
        dpy = XOpenDisplay(name);
        if (!dpy) {
            return -1;
        }

        m->nuke = 1;
    } else {
        m->nuke = 0;
    }

    m->dpy = dpy;
    if (default_x_error_handler == nullptr) {
        default_x_error_handler = XSetErrorHandler(handle_x_error);
    }
    m->screen = DefaultScreenOfDisplay(dpy);
    m->root = RootWindowOfScreen(m->screen);
    m->cmap = DefaultColormapOfScreen(m->screen);
    m->name = DisplayString(dpy);
    m->fd = ConnectionNumber(Metadpy->dpy);
    m->width = WidthOfScreen(m->screen);
    m->height = HeightOfScreen(m->screen);
    m->depth = DefaultDepthOfScreen(m->screen);

#ifdef USE_XFT
    Visual *vis = DefaultVisualOfScreen(m->screen);
    if (!XftColorAllocName(dpy, vis, m->cmap, "black", &m->black.xft)) {
        m->black.pixel = static_cast<uint32_t>(BlackPixelOfScreen(m->screen));
        m->black.xft.pixel = m->black.pixel;
    } else {
        m->black.pixel = static_cast<uint32_t>(m->black.xft.pixel);
    }
    if (!XftColorAllocName(dpy, vis, m->cmap, "white", &m->white.xft)) {
        m->white.pixel = static_cast<uint32_t>(WhitePixelOfScreen(m->screen));
        m->white.xft.pixel = m->white.pixel;
    } else {
        m->white.pixel = static_cast<uint32_t>(m->white.xft.pixel);
    }
#else
    m->black.pixel = static_cast<uint32_t>(BlackPixelOfScreen(m->screen));
    m->white.pixel = static_cast<uint32_t>(WhitePixelOfScreen(m->screen));
#endif

    m->bg = m->black;
    m->fg = m->white;

    // 深さが 31 以上でもシフトが未定義にならないよう、32bit でマスクを作る
    m->zg = (m->depth >= 32) ? ~uint32_t{ 0 } : (uint32_t{ 1 } << m->depth) - 1;

    m->color = ((m->depth > 1) ? 1 : 0);
    m->mono = ((m->color) ? 0 : 1);
    return 0;
}

/*
 * General Flush/ Sync/ Discard routine
 */
static errr Metadpy_update(int flush, int sync, int discard)
{
    if (flush) {
        XFlush(Metadpy->dpy);
    }
    if (sync) {
        XSync(Metadpy->dpy, discard);
    }

    return 0;
}

/*
 * Make a simple beep
 */
static errr Metadpy_do_beep(void)
{
    XBell(Metadpy->dpy, 100);
    return 0;
}

/*!
 * @brief 前景色だけを変えて使う、GraphicsExpose を起こさない GC を返す
 * @return GC
 * @details オフスクリーンからウィンドウへ写すときに GraphicsExpose や NoExpose のイベントが届かないよう、
 * graphics_exposures を切ってある。
 */
static GC plain_gc()
{
    static GC gc = nullptr;
    if (gc == nullptr) {
        XGCValues gcv{};
        gcv.graphics_exposures = False;
        gc = XCreateGC(Metadpy->dpy, Metadpy->root, GCGraphicsExposures, &gcv);
    }
    return gc;
}

/*!
 * @brief 矩形を 1 色で塗る
 * @param drawable 塗る先
 * @param pixel 色の画素値
 * @param x 左端 (画素)
 * @param y 上端 (画素)
 * @param w 幅 (画素)
 * @param h 高さ (画素)
 */
static void fill_rectangle(Drawable drawable, uint32_t pixel, int x, int y, int w, int h)
{
    auto *gc = plain_gc();
    XSetForeground(Metadpy->dpy, gc, pixel);
    XFillRectangle(Metadpy->dpy, drawable, gc, x, y, w, h);
}

/*!
 * @brief Infowin のオフスクリーンの、まだウィンドウへ写していない範囲を広げる
 * @param x 左端 (画素)
 * @param y 上端 (画素)
 * @param w 幅 (画素)
 * @param h 高さ (画素)
 */
static void Infowin_mark_dirty(int x, int y, int w, int h)
{
    auto *iwin = Infowin;
    const auto left = static_cast<int16_t>(std::max(x, 0));
    const auto top = static_cast<int16_t>(std::max(y, 0));
    const auto right = static_cast<int16_t>(std::min(x + w, static_cast<int>(iwin->buffer_w)));
    const auto bottom = static_cast<int16_t>(std::min(y + h, static_cast<int>(iwin->buffer_h)));
    if ((left >= right) || (top >= bottom)) {
        return;
    }
    if (iwin->dirty_left >= iwin->dirty_right) {
        iwin->dirty_left = left;
        iwin->dirty_top = top;
        iwin->dirty_right = right;
        iwin->dirty_bottom = bottom;
        return;
    }
    iwin->dirty_left = std::min(iwin->dirty_left, left);
    iwin->dirty_top = std::min(iwin->dirty_top, top);
    iwin->dirty_right = std::max(iwin->dirty_right, right);
    iwin->dirty_bottom = std::max(iwin->dirty_bottom, bottom);
}

/*!
 * @brief Infowin のオフスクリーンの指定した範囲をウィンドウへ写す
 * @param x 左端 (画素)
 * @param y 上端 (画素)
 * @param w 幅 (画素)
 * @param h 高さ (画素)
 */
static void Infowin_present_area(int x, int y, int w, int h)
{
    XCopyArea(Metadpy->dpy, Infowin->drawable, Infowin->win, plain_gc(), x, y, w, h, x, y);
}

/*!
 * @brief Infowin のオフスクリーンのうち、書き換えてまだ写していない範囲をウィンドウへ写す
 */
static void Infowin_present()
{
    auto *iwin = Infowin;
    if (iwin->dirty_left >= iwin->dirty_right) {
        return;
    }
    Infowin_present_area(iwin->dirty_left, iwin->dirty_top, iwin->dirty_right - iwin->dirty_left, iwin->dirty_bottom - iwin->dirty_top);
    iwin->dirty_left = iwin->dirty_right = 0;
}

/*!
 * @brief Infowin のオフスクリーンを、指定した大きさで作る (作り直す)
 * @param w 幅 (画素)
 * @param h 高さ (画素)
 * @details 新しいオフスクリーンは背景色で塗り、作り直すときは古いオフスクリーンの重なる部分を引き継ぐ。
 * ウィンドウへはまだ写さず、まだ写していない範囲も引き継ぐ。
 */
static void Infowin_create_buffer(int w, int h)
{
    auto *iwin = Infowin;
    w = std::max(w, 1);
    h = std::max(h, 1);
    const auto pixmap = XCreatePixmap(Metadpy->dpy, iwin->win, w, h, Metadpy->depth);
    fill_rectangle(pixmap, Metadpy->bg.pixel, 0, 0, w, h);
    if (iwin->drawable != None) {
        XCopyArea(Metadpy->dpy, iwin->drawable, pixmap, plain_gc(), 0, 0, std::min(w, static_cast<int>(iwin->buffer_w)), std::min(h, static_cast<int>(iwin->buffer_h)), 0, 0);
        XFreePixmap(Metadpy->dpy, iwin->drawable);
    }
    iwin->drawable = pixmap;
    iwin->buffer_w = static_cast<int16_t>(w);
    iwin->buffer_h = static_cast<int16_t>(h);
#ifdef USE_XFT
    if (iwin->draw) {
        XftDrawChange(iwin->draw, pixmap);
    }
#endif
}

/*
 * Set the name (in the title bar) of Infowin
 */
static errr Infowin_set_name(concptr name)
{
    Status st;
    XTextProperty tp;
    char buf[128];
    char *bp = buf;
    strcpy(buf, name);
    st = XStringListToTextProperty(&bp, 1, &tp);
    if (st) {
        XSetWMName(Metadpy->dpy, Infowin->win, &tp);
        XFree(tp.value);
    }
    return 0;
}

/*
 * Prepare a new 'infowin'.
 */
static errr Infowin_prepare(Window xid)
{
    infowin *iwin = Infowin;
    Window tmp_win;
    XWindowAttributes xwa;
    int x, y;
    unsigned int w, h, b, d;
    iwin->win = xid;
    XGetGeometry(Metadpy->dpy, xid, &tmp_win, &x, &y, &w, &h, &b, &d);

    // 書き換えの途中が見えないよう、オフスクリーンに描いてから TerminalRequest::FRESH などでウィンドウへ写す
    iwin->drawable = None;
    Infowin_create_buffer(w, h);

#ifdef USE_XFT
    // TrueColor の画面が要るのは TrueType フォントで描くときだけで、ビットマップフォントなら要らない
    if (use_xft_runtime) {
        Visual *vis = DefaultVisualOfScreen(Metadpy->screen);
        if (vis->c_class != TrueColor) {
            quit("Display does not support truecolor. Use \"-- -fb\" to use bitmap fonts.\n");
        }
        iwin->draw = XftDrawCreate(Metadpy->dpy, iwin->drawable, vis, Metadpy->cmap);
    }
#endif

    iwin->x = x;
    iwin->y = y;
    iwin->w = w;
    iwin->h = h;
    iwin->b = b;

    XGetWindowAttributes(Metadpy->dpy, xid, &xwa);
    // your_event_mask は long だが、イベントマスクは 32bit に収まる
    iwin->mask = static_cast<uint32_t>(xwa.your_event_mask);
    iwin->mapped = ((xwa.map_state == IsUnmapped) ? 0 : 1);
    iwin->redraw = 1;

    return 0;
}

/*
 * Init an infowin by giving some data.
 *
 * Inputs:
 *	dad: The Window that should own this Window (if any)
 *	x,y: The position of this Window
 *	w,h: The size of this Window
 *	b,d: The border width and pixel depth
 *
 * Notes:
 *	If 'dad == None' assume 'dad == root'
 */
static errr Infowin_init_data(Window dad, int x, int y, int w, int h, int b, Pixell fg, Pixell bg)
{
    *Infowin = {};
    if (dad == None) {
        dad = Metadpy->root;
    }

    Window xid = XCreateSimpleWindow(Metadpy->dpy, dad, x, y, w, h, b, fg.pixel, bg.pixel);

    XSelectInput(Metadpy->dpy, xid, 0L);
    Infowin->nuke = 1;
    return Infowin_prepare(xid);
}

/*
 * Modify the event mask of an Infowin
 */
static errr Infowin_set_mask(uint32_t mask)
{
    Infowin->mask = mask;
    // XSelectInput はイベントマスクを long で受け取る
    XSelectInput(Metadpy->dpy, Infowin->win, static_cast<long>(Infowin->mask));
    return 0;
}

/*
 * Request that Infowin be mapped
 */
static errr Infowin_map(void)
{
    XMapWindow(Metadpy->dpy, Infowin->win);
    return 0;
}

/*
 * Request that Infowin be raised
 */
static errr Infowin_raise(void)
{
    XRaiseWindow(Metadpy->dpy, Infowin->win);
    return 0;
}

/*
 * Resize an infowin
 */
static errr Infowin_resize(int w, int h)
{
    XResizeWindow(Metadpy->dpy, Infowin->win, w, h);
    return 0;
}

/*
 * Visually clear Infowin
 */
static errr Infowin_wipe(void)
{
    fill_rectangle(Infowin->drawable, Metadpy->bg.pixel, 0, 0, Infowin->buffer_w, Infowin->buffer_h);
    Infowin_mark_dirty(0, 0, Infowin->buffer_w, Infowin->buffer_h);
    return 0;
}

/*
 * A nullptr terminated pair list of legal "operation names"
 *
 * Pairs of values, first is texttual name, second is the string
 * holding the decimal value that the operation corresponds to.
 */
// clang-format off
static concptr opcode_pairs[] =
{
    "cpy", "3",
    "xor", "6",
    "and", "1",
    "ior", "7",
    "nor", "8",
    "inv", "10",
    "clr", "0",
    "set", "15",

    "src", "3",
    "dst", "5",

    "+andReverse", "2",
    "+andInverted", "4",
    "+noop", "5",
    "+equiv", "9",
    "+orReverse", "11",
    "+copyInverted", "12",
    "+orInverted", "13",
    "+nand", "14",
    nullptr
};
// clang-format on

/*
 * Parse a word into an operation "code"
 *
 * Inputs:
 *	str: A string, hopefully representing an Operation
 *
 * Output:
 *	0-15: if 'str' is a valid Operation
 *	-1:   if 'str' could not be parsed
 */
static int Infoclr_Opcode(concptr str)
{
    int i;
    for (i = 0; opcode_pairs[i * 2]; ++i) {
        if (streq(opcode_pairs[i * 2], str)) {
            return atoi(opcode_pairs[i * 2 + 1]);
        }
    }

    return -1;
}

/*
 * Initialize an infoclr with some data
 *
 * Inputs:
 *	fg:   The Pixell for the requested Foreground (see above)
 *	bg:   The Pixell for the requested Background (see above)
 *	op:   The Opcode for the requested Operation (see above)
 *	stip: The stipple mode
 */
static errr Infoclr_init_data(Pixell fg, Pixell bg, int op, int stip)
{
    infoclr *iclr = Infoclr;

    // TrueType フォントのときの画素値は XftColor から取ったもので、従来から zg とは比べていない
    if (!use_xft_runtime) {
        if (bg.pixel > Metadpy->zg) {
            return -1;
        }
        if (fg.pixel > Metadpy->zg) {
            return -1;
        }
    }
    if ((op < 0) || (op > 15)) {
        return -1;
    }

    // TrueType フォントの文字は XftColor で描くが、タイルやカーソルの枠は GC で描くので、フォントの種類によらず作る
    XGCValues gcv;
    gcv.function = op;
    gcv.background = bg.pixel;
    gcv.foreground = fg.pixel;
    if (op == 6) {
        gcv.background = 0;
        gcv.foreground = (bg.pixel ^ fg.pixel);
    }

    gcv.fill_style = (stip ? FillStippled : FillSolid);
    gcv.graphics_exposures = False;
    const auto gc_mask = (GCFunction | GCBackground | GCForeground | GCFillStyle | GCGraphicsExposures);
    const auto gc = XCreateGC(Metadpy->dpy, Metadpy->root, gc_mask, &gcv);

    *iclr = {};

    iclr->gc = gc;

    iclr->nuke = 1;
    iclr->fg = fg;
    iclr->bg = bg;
    iclr->code = op;
    iclr->stip = stip ? 1 : 0;
    return 0;
}

/*
 * Change the 'fg' for an infoclr
 *
 * Inputs:
 *	fg:   The Pixell for the requested Foreground (see above)
 */
static errr Infoclr_change_fg(Pixell fg)
{
    infoclr *iclr = Infoclr;

    if (!use_xft_runtime && (fg.pixel > Metadpy->zg)) {
        return -1;
    }
    XSetForeground(Metadpy->dpy, iclr->gc, fg.pixel);
    iclr->fg = fg;

    return 0;
}

/*
 * Prepare a new 'infofnt'
 */
#ifdef USE_XFT
static void Infofnt_prepare_xft(XftFont *info)
{
    infofnt *ifnt = Infofnt;
    ifnt->xft_info = info;

    ifnt->asc = info->ascent;
    ifnt->hgt = info->height;
    const char *text = "A";
    XGlyphInfo extent;
    XftTextExtentsUtf8(Metadpy->dpy, info, (FcChar8 *)text, strlen(text), &extent);
    ifnt->wid = extent.xOff;
}
#endif

/*!
 * @brief フォントセットで、ゲームが描く文字に使われるフォントの ascent と descent を求める
 * @param info フォントセット
 * @return ascent と descent の組。求められなければ tl::nullopt
 * @details フォントセットには、ロケールが扱う文字集合ごとのフォントがすべて入る。UTF-8 のロケールでは
 * iso10646-1 のフォント (アラビア文字のフォントなど) も入り、ゲームでは使わないそのフォントの descent で
 * 行が高くなってしまう。そこで ASCII と日本語の文字を実際に測り、使われるフォントだけから求める。
 * XmbTextExtents() の論理的な大きさは、文字列に使われたフォントの ascent と descent の最大になる。
 * 測っていない文字 (JIS X 0212 の文字など) が別の背の高いフォントで描かれると行からはみ出すが、まれなので許容する。
 */
static tl::optional<std::pair<int, int>> measure_fontset_vertical_extents(XFontSet info)
{
    // 描くときは UTF-8 で渡すので、測る文字も UTF-8 で書く (英語版は C のロケールなので ASCII だけ)。
    // 日本語版は ASCII・漢字・半角カナに加え、ロケールによって別のフォントで描かれうる文字も測る。
    // 日本でだけ使う漢字 (込) は KSC5601・GB2312 のフォントに無く、ギリシャ文字・キリル文字は
    // en_US.UTF-8 などでは ISO8859-7・KOI8-R などのフォントで描かれる。
    // 測る文字は "A漢込αЖｱ" (ユニバーサル文字名で書く)
    constexpr std::u8string_view sample = _(u8"A\u6F22\u8FBC\u03B1\u0416\uFF71", u8"A");

    XRectangle ink{};
    XRectangle logical{};
    XmbTextExtents(info, reinterpret_cast<const char *>(sample.data()), static_cast<int>(sample.length()), &ink, &logical);
    const auto ascent = -logical.y;
    const auto descent = logical.height + logical.y;
    if ((ascent <= 0) || (descent < 0)) {
        return tl::nullopt;
    }

    return std::make_pair(ascent, descent);
}

static errr Infofnt_prepare_fontset(XFontSet info)
{
    infofnt *ifnt = Infofnt;
    XCharStruct *cs;
    XFontStruct **fontinfo;
    char **fontname;
    int n_fonts;
    int max_ascent, max_descent, width;

    ifnt->fontset_info = info;

    n_fonts = XFontsOfFontSet(info, &fontinfo, &fontname);
    if (n_fonts <= 0) {
        return -1;
    }

    max_ascent = max_descent = width = 0;
    while (n_fonts-- > 0) {
        cs = &((*fontinfo)->max_bounds);
        if (max_ascent < (*fontinfo)->ascent) {
            max_ascent = (*fontinfo)->ascent;
        }
        if (max_descent < (*fontinfo)->descent) {
            max_descent = (*fontinfo)->descent;
        }
        if (((*fontinfo)->max_byte1) > 0) {
            /* 多バイト文字の場合は幅半分(端数切り上げ)で評価する */
            if (width < (cs->width + 1) / 2) {
                width = (cs->width + 1) / 2;
            }
        } else {
            if (width < cs->width) {
                width = cs->width;
            }
        }
        fontinfo++;
        fontname++;
    }
    // 幅は従来どおりすべてのフォントから決め、高さは使われるフォントだけから決める。
    // 測れなかったときは、高さもすべてのフォントの最大にする
    const auto [ascent, descent] = measure_fontset_vertical_extents(info).value_or(std::make_pair(max_ascent, max_descent));
    ifnt->asc = ascent;
    ifnt->hgt = ascent + descent;
    ifnt->wid = width;

    // 文字がセルの外へはみ出しうる幅を、各フォントで最も左右に出る文字から求める。
    // 多バイト文字は 2 セルの幅に対して測る
    auto ink_left = 0;
    auto ink_right = 0;
    n_fonts = XFontsOfFontSet(info, &fontinfo, &fontname);
    for (auto i = 0; i < n_fonts; ++i) {
        const auto cell_width = (fontinfo[i]->max_byte1 > 0) ? width * 2 : width;
        ink_left = std::max<int>(ink_left, -fontinfo[i]->min_bounds.lbearing);
        ink_right = std::max<int>(ink_right, fontinfo[i]->max_bounds.rbearing - cell_width);
    }
    ifnt->ink_left = static_cast<int16_t>(ink_left);
    ifnt->ink_right = static_cast<int16_t>(ink_right);

    return 0;
}

/*!
 * @brief フォントの、タイル 1 つの幅を決める
 * @param fnt フォント
 * @param bigtile 2 倍幅のタイルにするか
 */
static void set_tile_width(infofnt &fnt, bool bigtile)
{
    fnt.twid = static_cast<int16_t>(bigtile ? (fnt.wid * 2) : fnt.wid);
}

static void Infofnt_prepare_tile_width()
{
    set_tile_width(*Infofnt, use_bigtile);
}

/*!
 * @brief フォントを名前で開いて Infofnt に用意する
 * @param name フォントの名前
 * @return 開けなかったときは、そのわけ
 */
static tl::expected<void, std::string> Infofnt_init_data(std::string_view name)
{
    if (name.empty()) {
        return tl::make_unexpected("Missing font!");
    }

    *Infofnt = {};
    Infofnt->name = name;
    Infofnt->nuke = 1;

#ifdef USE_XFT
    if (use_xft_runtime) {
        XftFont *info = XftFontOpenName(Metadpy->dpy, XScreenNumberOfScreen(Metadpy->screen), Infofnt->name.data());
        if (!info) {
            return tl::make_unexpected(fmt::format("Failed to find font:\"{}\"", name));
        }
        Infofnt_prepare_xft(info);
        Infofnt_prepare_tile_width();

        return {};
    }
#endif

    char **missing_list;
    int missing_count;
    char *default_font;

    XFontSet info = XCreateFontSet(Metadpy->dpy, Infofnt->name.data(), &missing_list, &missing_count, &default_font);
    if (missing_count > 0) {
        fmt::println("missing font(s): ");
        while (missing_count-- > 0) {
            fmt::println("\t{}", missing_list[missing_count]);
        }
        XFreeStringList(missing_list);
    }
    if (!info) {
        return tl::make_unexpected(fmt::format("Failed to find font:\"{}\"", name));
    }
    if (Infofnt_prepare_fontset(info) < 0) {
        XFreeFontSet(Metadpy->dpy, info);
        Infofnt->fontset_info = nullptr;
        return tl::make_unexpected(fmt::format("Failed to prepare font:\"{}\"", name));
    }
    Infofnt_prepare_tile_width();
    return {};
}

/*!
 * @brief 開いたフォントを閉じる
 * @param ifnt フォント
 */
static void Infofnt_close(infofnt &ifnt)
{
#ifdef USE_XFT
    if (ifnt.xft_info) {
        XftFontClose(Metadpy->dpy, ifnt.xft_info);
        ifnt.xft_info = nullptr;
    }
#endif
    if (ifnt.fontset_info) {
        XFreeFontSet(Metadpy->dpy, ifnt.fontset_info);
        ifnt.fontset_info = nullptr;
    }
}

#ifdef USE_XFT
static void Infofnt_text_std_xft_draw_str(int px, int py, const XftColor &fg, concptr str, concptr str_end)
{
    int offset = 0;
    while (str < str_end) {
        const int byte_len = utf8_next_char_byte_length(std::string_view(str, str_end - str));

        if (byte_len == 0) {
            return;
        }

        XftDrawStringUtf8(Infowin->draw, &fg, Infofnt->xft_info, px + Infofnt->wid * offset, py, (const FcChar8 *)str, byte_len);
        offset += (byte_len > 1 ? 2 : 1);
        str += byte_len;
    }
}

static void Infofnt_text_std_xft(int x, int y, int len, const XftColor &fg, const XftColor &bg, const char *str, int utf8_len)
{
    auto *draw = Infowin->draw;

    const auto py = (y * Infofnt->hgt) + Infofnt->asc + Infowin->oy;
    const auto px = (x * Infofnt->wid) + Infowin->ox;

    XRectangle r{ 0, 0, static_cast<uint16_t>(Infofnt->wid * len), static_cast<uint16_t>(Infofnt->hgt) };
    XftDrawSetClipRectangles(draw, px, py - Infofnt->asc, &r, 1);
    XftDrawRect(draw, &bg, px, py - Infofnt->asc, r.width, r.height);
    Infowin_mark_dirty(px, py - Infofnt->asc, r.width, r.height);
    Infofnt_text_std_xft_draw_str(px, py, fg, str, str + utf8_len);
    XftDrawSetClip(draw, 0);
}
#endif

/*!
 * @brief ビットマップフォントで描く文字の背景を、セルの高さいっぱいに塗る
 * @param x 左端 (画素)
 * @param y 上端 (画素)
 * @param width 幅 (画素)
 * @details XmbDrawImageString() は、文字ごとに使うフォント自身の大きさの分しか背景を塗らない。
 * セルの高さはフォントセットの中で最も高いフォントに、幅は最も広いフォントに合わせてあるので、
 * 低いフォントや狭いフォントの文字ではセルの下や右が塗られず、タイルなど前に描いたものが残る。
 * そこで背景はこの関数で塗り、文字は XmbDrawString() で描く。
 */
static void fill_text_background(int x, int y, int width)
{
    fill_rectangle(Infowin->drawable, Infoclr->bg.pixel, x, y, width, Infofnt->hgt);
}

/*
 * Standard Text
 */
static errr Infofnt_text_std(int x, int y, std::string_view str, int len)
{
    if (str.empty()) {
        return -1;
    }

    if (len < 0) {
        len = static_cast<int>(str.size());
    }

    /* If using bitmap/fontset at runtime, convert cell coords to pixels */
    if (!use_xft_runtime) {
        y = (y * Infofnt->hgt) + Infofnt->asc + Infowin->oy;
        x = (x * Infofnt->wid) + Infowin->ox;
        Infowin_mark_dirty(x - Infofnt->ink_left, y - Infofnt->asc, len * Infofnt->wid + Infofnt->ink_left + Infofnt->ink_right, Infofnt->hgt);
    }

#ifdef JP
    // len はマス数なので、変換する長さは文字列から求める
    const auto utf8 = sys_to_utf8(str);
    if (!utf8) {
        return -1;
    }

    const auto *utf8_buf = utf8->data();
    const auto utf8_len = static_cast<int>(utf8->length());
#endif

    if (use_xft_runtime) {
#ifdef USE_XFT
        Infofnt_text_std_xft(x, y, len, Infoclr->fg.xft, Infoclr->bg.xft, _(utf8_buf, str.data()), _(utf8_len, static_cast<int>(str.size())));
#else
        /* unreachable when XFT not compiled */
#endif
    } else {
        fill_text_background(x, y - Infofnt->asc, len * Infofnt->wid);
        XmbDrawString(Metadpy->dpy, Infowin->drawable, Infofnt->fontset_info, Infoclr->gc, x, y, _(utf8_buf, str.data()), _(utf8_len, static_cast<int>(str.size())));
    }

    return 0;
}

/*
 * Painting where text would be
 */
static errr Infofnt_text_non(int x, int y, concptr str, int len)
{
    int w, h;
    if (len < 0) {
        len = strlen(str);
    }

    w = len * Infofnt->wid;
    x = x * Infofnt->wid + Infowin->ox;
    h = Infofnt->hgt;
    y = y * h + Infowin->oy;

    // TrueType フォントのときも GC の前景は XftColor と同じ画素値なので、同じく GC で塗る
    XFillRectangle(Metadpy->dpy, Infowin->drawable, Infoclr->gc, x, y, w, h);
    Infowin_mark_dirty(x, y, w, h);

    return 0;
}

/*
 * Angband specific code follows... (ANGBAND)
 */

/*
 * Hack -- cursor color
 */
static std::unique_ptr<infoclr> xor_;

/*
 * Actual color table
 */
static std::unique_ptr<infoclr> clr[256];

/*
 * Color info (unused, red, green, blue).
 */
static byte color_table[256][4];

namespace {
/*!
 * @brief 描く大きさに拡大して X サーバに置いた、Original32 のタイル 1 枚
 */
struct Original32Tile {
    Pixmap pixmap; //!< タイルの画像
    GC mask_gc; //!< 透過するタイルなら、透過色でない画素を 1 にしたマスクをクリップマスクにした GC。透過しなければ nullptr
};

/*!
 * @brief Original32 のタイルを探すための、描く幅・高さと、画像上の列・行・透過するか
 */
using Original32TileKey = std::tuple<int, int, int, int, bool>;

/*
 * A structure for each "term"
 */
struct term_data {
    term_type t;
    std::unique_ptr<infofnt> fnt;
    std::unique_ptr<infowin> win;
    Pixmap tiles; //!< セルの大きさに拡大したタイルの画像。描くたびに画素を送らずに済むよう X サーバに置く
    GC tiles_mask_gc; //!< 重ねるタイルの透過しない画素を 1 にしたマスクを、クリップマスクにした GC
    int tiles_width; //!< タイルの画像の幅 (画素)
    int tiles_height; //!< タイルの画像の高さ (画素)
    XImage *original32_canvas; //!< Original32 のタイルを拡大して X の画素値に変える作業用の画像
    std::map<Original32TileKey, Original32Tile> original32_tiles; //!< これまでに使った Original32 のタイル
    bool keeps_saved_font; //!< 設定ファイルのフォントや隠すウィンドウのフォントを開けずに、別のフォントにしたか。終了時に設定ファイルのフォントを書き換えない
    bool visible; //!< ウィンドウを表示しているか。隠したウィンドウもターミナルは残し、描画だけを止める
    bool uses_common_font; //!< 共通のフォントを使うか。使うときはフォントの大きさや書体を変えると、共通のフォントを使うすべてのターミナルが変わる
    bool awaits_common_font; //!< 共通のフォントを使う設定だが、隠すウィンドウで開けずに代わりのフォントにしたか。フォントの種類を替えたら共通のフォントを使う
    tl::optional<std::pair<int, int>> restore_position; //!< 出し直すときに置く枠の左上の位置。起動時の設定の位置から始め、一時的でない間の画面の中の位置を覚え直す
    std::pair<int, int> normal_size; //!< 一時的でない最後の列数と行数。起動時の大きさから始め、ウィンドウの大きさが変わるたびに覚え直す。出し直すときにこの大きさにする
};
}

/*
 * The array of term data structures
 */
static term_data data[MAX_TERM_DATA];

namespace {
void toggle_subwindow(int i);
void hide_subwindow(int i);
void remember_normal_geometry(term_data &td);
void change_font_size(term_data &td, int step);
bool is_settings_menu_window(Window win);
bool can_open_font(std::string_view name);
void handle_settings_menu_event(const XEvent &ev);
void toggle_settings_menu();
void refresh_settings_menu();
void return_focus_to_settings_menu(Window focused);
bool route_shown_subwindow_event(const XEvent &ev);
void forget_shown_subwindow(Window win);

/*!
 * @brief 設定のメニューを開く・閉じるショートカット (Ctrl+Alt+0) かを調べる
 * @param ev キーを押したイベント
 * @return ショートカットなら true
 * @details サブウィンドウの切り替え (Ctrl+Alt+1〜7) と同じく、数字の記号を持つキーで見る。テンキーの数字は含めない
 */
bool is_settings_menu_shortcut(const XKeyEvent &ev)
{
    constexpr auto modifiers = ControlMask | Mod1Mask | ShiftMask;
    return ((ev.state & modifiers) == (ControlMask | Mod1Mask)) && (ev.keycode == XKeysymToKeycode(ev.display, XK_0));
}

/*!
 * @brief サブウィンドウの表示を切り替えるショートカット (Ctrl+Alt+1〜7) かを調べる
 * @param ev キーを押したイベント
 * @return ショートカットなら切り替えるサブウィンドウの番号 (1〜7)。違うときは tl::nullopt
 * @details 修飾キー付きのキーはマクロのトリガーとしてゲームに渡すが、同梱の設定で使っていないこの組み合わせはゲームに渡さずに扱う。
 * キーは数字の記号を持つキーで見るので、数字が Shift の側にある配列 (AZERTY など) でも効く。テンキーの数字は含めない
 */
tl::optional<int> find_subwindow_shortcut(XKeyEvent &ev)
{
    constexpr auto modifiers = ControlMask | Mod1Mask | ShiftMask;
    if ((ev.state & modifiers) != (ControlMask | Mod1Mask)) {
        return tl::nullopt;
    }

    for (int i = 1; i < MAX_TERM_DATA; i++) {
        if (ev.keycode == XKeysymToKeycode(ev.display, static_cast<KeySym>(XK_0 + i))) {
            return i;
        }
    }

    return tl::nullopt;
}

/*!
 * @brief フォントの大きさを変えるショートカット (Ctrl+Alt+`+`・Ctrl+Alt+`-`) かを調べる
 * @param ev キーを押したイベント
 * @return 大きくするなら 1、小さくするなら -1。違うときは tl::nullopt
 * @details 修飾キー付きのキーはマクロのトリガーとしてゲームに渡すが、同梱の設定で使っていないこの組み合わせはゲームに渡さずに扱う。
 * `+` は Shift の側にある配列 (US の = のキー、JIS の ; のキー) が多いので、Shift の有無を問わず、キーの記号のどちらかが `+` なら大きくする。
 * テンキーの `+`・`-` は、X サーバが Ctrl+Alt との組み合わせを画面の解像度の切り替え (XF86Next_VMode など) に使うことがあるので扱わない。
 * 数字と `-` が同じキーにある配列 (AZERTY) では、サブウィンドウの切り替えが先に効く
 */
tl::optional<int> find_font_size_shortcut(XKeyEvent &ev)
{
    if ((ev.state & (ControlMask | Mod1Mask)) != (ControlMask | Mod1Mask)) {
        return tl::nullopt;
    }

    const auto unshifted = XLookupKeysym(&ev, 0);
    const auto shifted = XLookupKeysym(&ev, 1);
    if (unshifted == XK_minus) {
        return -1;
    }

    if ((unshifted == XK_plus) || (shifted == XK_plus)) {
        return 1;
    }

    return tl::nullopt;
}

/*!
 * @brief フォントの大きさを変えるホイールの操作 (Ctrl+ホイール) かを調べる
 * @param ev ボタンのイベント
 * @return 上へ回したなら 1、下へ回したなら -1。違うときは tl::nullopt
 */
tl::optional<int> find_font_size_wheel(const XButtonEvent &ev)
{
    if ((ev.state & (ControlMask | Mod1Mask | ShiftMask)) != ControlMask) {
        return tl::nullopt;
    }

    if (ev.button == Button4) {
        return 1;
    }

    if (ev.button == Button5) {
        return -1;
    }

    return tl::nullopt;
}
}

/* Use short names for the most commonly used elements of various structures. */
#define DPY (Metadpy->dpy)
#define WIN (Infowin->win)

/* Describe a set of co-ordinates. */
struct co_ord {
    int x;
    int y;
};

/*
 * A special structure to store information about the text currently
 * selected.
 */
struct x11_selection_type {
    bool select; /* The selection is currently in use. */
    bool drawn; /* The selection is currently displayed. */
    term_type *t; /* The window where the selection is found. */
    co_ord init; /* The starting co-ordinates. */
    co_ord cur; /* The end co-ordinates (the current ones if still copying). */
    co_ord old; /* The previous end co-ordinates. */
    Time time; /* The time at which the selection was finalised. */
    std::string text; //!< 選び終えたときに画面から読んだ文字列 (UTF-8)。PRIMARY と CLIPBOARD で渡す
};

static x11_selection_type s_ptr[1];

static Atom xa_targets, xa_timestamp, xa_text, xa_compound_text, xa_utf8, xa_incr, xa_clipboard,
    xa_wm_protocols, xa_delete_window;

// ゲーム側へキーを送る
static void send_key(const char key)
{
    // 打った順に読まれるよう、キューの末尾へ積む。キーバッファが一杯なら入力を捨てる
    if (term_keys_append(std::string_view(&key, 1)) != 0) {
        plog(fmt::format("key buffer overflow, ignoring key 0x{:02X}", static_cast<uint8_t>(key)));
    }
}

// ゲーム側へキー列を送る
static void send_keys(const char *const keys)
{
    for (const char *p = keys; *p != '\0'; ++p) {
        send_key(*p);
    }
}

/*
 * Process a keypress event
 */
static void react_keypress(XKeyEvent *xev)
{
    int n, mc, ms, mo, mx;
    uint ks1;
    XKeyEvent *ev = (XKeyEvent *)(xev);
    KeySym ks;
    char buf[128];

#ifdef USE_XIM
    int valid_keysym = true;
#endif

#ifdef USE_XIM
    if (Focuswin && Focuswin->xic) {
        Status status;
        n = XmbLookupString(Focuswin->xic, ev, buf, 125, &ks, &status);
        if (status == XBufferOverflow) {
            fmt::println("Input is too long, and dropped");
            return;
        }
        if (status != XLookupKeySym && status != XLookupBoth) {
            valid_keysym = false;
        }
    } else {
        n = XLookupString(ev, buf, 125, &ks, nullptr);
    }
#else
    n = XLookupString(ev, buf, 125, &ks, nullptr);
#endif

    buf[n] = '\0';

#ifdef USE_XIM
    if (!valid_keysym) { /* XIMからの入力時のみ false になる */
#ifdef JP
        const auto sys_str = utf8_to_sys(buf);
        if (!sys_str) {
            return;
        }
        send_keys(sys_str->data());
#else
        send_keys(buf);
#endif
        return;
    }
#endif

    if (IsModifierKey(ks)) {
        return;
    }

    ks1 = (uint)(ks);
    mc = any_bits(ev->state, ControlMask);
    ms = any_bits(ev->state, ShiftMask);
    mo = any_bits(ev->state, Mod1Mask);
    mx = any_bits(ev->state, Mod2Mask);
    if (n && !mo && !mx && !IsSpecialKey(ks)) {
        send_keys(buf);
        return;
    }

    switch (ks1) {
    case XK_Escape: {
        send_key(ESCAPE);
        return;
    }

    case XK_Return: {
        send_key('\r');
        return;
    }

    case XK_Tab: {
        send_key('\t');
        return;
    }

    case XK_Delete: {
        send_key(0x7f);
        return;
    }
    case XK_BackSpace: {
        send_key('\010');
        return;
    }
    }

    std::string msg;
    if (ks) {
        msg = fmt::format("{:c}{}{}{}{}_{:X}{:c}", 31, mc ? "N" : "", ms ? "S" : "", mo ? "O" : "", mx ? "M" : "", ks, 13);
    } else {
        msg = fmt::format("{:c}{}{}{}{}K_{:X}{:c}", 31, mc ? "N" : "", ms ? "S" : "", mo ? "O" : "", mx ? "M" : "", ev->keycode, 13);
    }

    send_keys(msg.data());

    if (n && !macro_patterns.empty() && (macro_find_exact(msg.data()) < 0)) {
        macro_add(msg.data(), buf);
    }
}

/*
 * Find the square a particular pixel is part of.
 */
static void pixel_to_square(int *const x, int *const y, const int ox, const int oy)
{
    // ウィンドウはセルの境目に揃わないので、右端と下端の余白やウィンドウの外はセルの範囲に収める。
    // Infowin と game_term は、イベントが届いたウィンドウのものにしてから呼ぶこと
    (*x) = std::clamp((ox - Infowin->ox) / Infofnt->wid, 0, game_term->wid - 1);
    (*y) = std::clamp((oy - Infowin->oy) / Infofnt->hgt, 0, game_term->hgt - 1);
}

/*
 * Find the pixel at the top-left corner of a square.
 */
static void square_to_pixel(int *const x, int *const y, const int ox, const int oy)
{
    (*x) = ox * Infofnt->wid + Infowin->ox;
    (*y) = oy * Infofnt->hgt + Infowin->oy;
}

/*
 * Convert co-ordinates from starting corner/opposite corner to minimum/maximum.
 */
static void sort_co_ord(co_ord *min, co_ord *max, const co_ord *b, const co_ord *a)
{
    min->x = std::min(a->x, b->x);
    min->y = std::min(a->y, b->y);
    max->x = std::max(a->x, b->x);
    max->y = std::max(a->y, b->y);
}

#ifdef USE_XFT
static void draw_cursor_xft(int x, int y, int len)
{
    // term_what_cell() では中央寄せ時に座標がずれるので直接取得する。全角文字の片側のマスだけにかかるなら空白を描く
    std::string cursor_chars;
    game_term->scr->append_text(x, y, std::min(len, game_term->wid - x), cursor_chars);

#ifdef JP
    const auto utf8 = sys_to_utf8(cursor_chars);
    if (!utf8) {
        return;
    }

    const auto &text = *utf8;
#else
    const auto &text = cursor_chars;
#endif
    Infofnt_text_std_xft(x, y, len, Infoclr->bg.xft, Infoclr->fg.xft, text.data(), static_cast<int>(text.size()));
}
#endif

static void draw_cursor(int x, int y, int len)
{
#ifdef USE_XFT
    if (use_xft_runtime) {
        draw_cursor_xft(x, y, len);
        return;
    }
#endif

    square_to_pixel(&x, &y, x, y);
    const auto width = Infofnt->wid * len;
    const auto height = Infofnt->hgt;
    XFillRectangle(Metadpy->dpy, Infowin->drawable, Infoclr->gc, x, y, width, height);
    Infowin_mark_dirty(x, y, width, height);
}

/*
 * Remove the selection by redrawing it.
 */
static void mark_selection_clear(int x1, int y1, int x2, int y2)
{
    term_redraw_section(x1, y1, x2, y2);
}

/*
 * Select an area by drawing a grey box around it.
 * NB. These two functions can cause flicker as the selection is modified,
 * as the game redraws the entire marked section.
 */
static void mark_selection_mark(int x1, int y1, int x2, int y2)
{
    square_to_pixel(&x1, &y1, x1, y1);
    square_to_pixel(&x2, &y2, x2, y2);
    XDrawRectangle(Metadpy->dpy, Infowin->drawable, clr[TERM_SLATE]->gc, x1, y1, x2 - x1 + Infofnt->wid - 1, y2 - y1 + Infofnt->hgt - 1);
    Infowin_mark_dirty(x1, y1, x2 - x1 + Infofnt->wid, y2 - y1 + Infofnt->hgt);
}

/*
 * Mark a selection by drawing boxes around it (for now).
 */
static void mark_selection(void)
{
    co_ord min, max;
    term_type *old = game_term;
    bool draw = s_ptr->select;
    bool clear = s_ptr->drawn;
    if (s_ptr->t != old) {
        term_activate(s_ptr->t);
    }

    if (clear) {
        sort_co_ord(&min, &max, &s_ptr->init, &s_ptr->old);
        mark_selection_clear(min.x, min.y, max.x, max.y);
    }
    if (draw) {
        sort_co_ord(&min, &max, &s_ptr->init, &s_ptr->cur);
        mark_selection_mark(min.x, min.y, max.x, max.y);
    }

    // 枠を描いた分は TerminalRequest::FRESH を経ないので、ここでウィンドウへ写す
    Infowin_present();

    if (s_ptr->t != old) {
        term_activate(old);
    }

    s_ptr->old.x = s_ptr->cur.x;
    s_ptr->old.y = s_ptr->cur.y;
    s_ptr->drawn = s_ptr->select;
}

/*
 * Forget a selection for one reason or another.
 */
static void copy_x11_release(void)
{
    s_ptr->select = false;
    mark_selection();
}

/*
 * Start to select some text on the screen.
 */
static void copy_x11_start(int x, int y)
{
    if (s_ptr->select) {
        copy_x11_release();
    }

    s_ptr->t = game_term;
    s_ptr->init.x = s_ptr->cur.x = s_ptr->old.x = x;
    s_ptr->init.y = s_ptr->cur.y = s_ptr->old.y = y;
}

/*
 * Respond to movement of the mouse when selecting text.
 */
static void copy_x11_cont(int x, int y, unsigned int buttons)
{
    if (~buttons & Button1Mask) {
        return;
    }
    if (s_ptr->t != game_term) {
        return;
    }
    if (x == s_ptr->old.x && y == s_ptr->old.y && s_ptr->select) {
        return;
    }

    // クリックの間にマウスが少し動いただけで選んだことにならないよう、押したマスから出るまでは選び始めない。
    // 選び始めた後は、押したマスに戻れば 1 マスを選べる
    if (!s_ptr->select && (x == s_ptr->init.x) && (y == s_ptr->init.y)) {
        return;
    }

    s_ptr->select = true;
    s_ptr->cur.x = x;
    s_ptr->cur.y = y;
    mark_selection();
}

/*!
 * @brief 選択範囲の文字列を、今の画面から読む
 * @return 選択範囲の文字列 (UTF-8)
 * @details 行ごとに末尾の空白を削り、複数行なら各行の末尾に改行を付ける。
 */
static std::string read_selection_text()
{
    co_ord max, min;
    sort_co_ord(&min, &max, &s_ptr->init, &s_ptr->cur);

    std::string selection;
    for (TERM_LEN y = 0; y < game_term->hgt; y++) {
        if (y < min.y) {
            continue;
        }
        if (y > max.y) {
            break;
        }

        // 選択範囲の端で分断された全角文字は空白にする。座標は term_what_cell() と同じく端末のオフセットを加えて読む
        std::string line;
        const auto term_y = y + game_term->offset_y;
        const auto term_x_begin = std::max(min.x + game_term->offset_x, 0);
        const auto term_x_end = std::min(std::min(max.x, game_term->wid - 1) + game_term->offset_x, game_term->wid - 1);
        if ((term_y >= 0) && (term_y < game_term->hgt) && (term_x_begin <= term_x_end)) {
            game_term->scr->append_text(term_x_begin, term_y, term_x_end - term_x_begin + 1, line);
        }

        // 末尾の空白を削る。
        while (line.ends_with(' ')) {
            line.pop_back();
        }

        // 複数行の場合、各行末に改行を付加。
        if (min.y != max.y) {
            line.push_back('\n');
        }

#ifdef JP
        const auto utf8 = sys_to_utf8(line);
        if (!utf8) {
            continue;
        }

        const auto &text = *utf8;
#else
        const auto &text = line;
#endif
        selection.append(text);
    }

    return selection;
}

/*!
 * @brief 左ボタンを離したら、選んだ文字列を読んで PRIMARY と CLIPBOARD の両方の持ち主になる
 * @param time 左ボタンを離した時刻
 * @details 文字列はこのときに読んでおき、後で画面が変わったり別の場所をクリックしたりしても、同じ文字列を渡す。
 */
static void copy_x11_end(const Time time)
{
    if (!s_ptr->select) {
        return;
    }
    if (s_ptr->t != game_term) {
        return;
    }

    s_ptr->time = time;
    s_ptr->text = read_selection_text();
    XSetSelectionOwner(DPY, XA_PRIMARY, WIN, time);
    XSetSelectionOwner(DPY, xa_clipboard, WIN, time);
    if (XGetSelectionOwner(DPY, XA_PRIMARY) != WIN) {
        s_ptr->select = false;
        mark_selection();
    }
}

/*
 * Set the required variable atoms at start-up to avoid errors later.
 */
static void set_atoms(void)
{
    xa_targets = XInternAtom(DPY, "TARGETS", False);
    xa_timestamp = XInternAtom(DPY, "TIMESTAMP", False);
    xa_text = XInternAtom(DPY, "TEXT", False);
    xa_compound_text = XInternAtom(DPY, "COMPOUND_TEXT", False);
    xa_utf8 = XInternAtom(DPY, "UTF8_STRING", False);
    xa_incr = XInternAtom(DPY, "INCR", False);
    xa_clipboard = XInternAtom(DPY, "CLIPBOARD", False);
    xa_wm_protocols = XInternAtom(DPY, "WM_PROTOCOLS", False);
    xa_delete_window = XInternAtom(DPY, "WM_DELETE_WINDOW", False);
}
/*!
 * @brief Register window manager protocols
 */
static void set_wm_protocols(Window xid)
{
    Atom protocols[] = { xa_delete_window };
    XSetWMProtocols(DPY, xid, protocols, 1);
}

// 返事を待っている要求の選択範囲と形式。待っていなければ形式は None
static Atom request_selection = None;
static Atom request_target = None;

/*!
 * @brief 選択範囲を求める形式のうち、相手に断られたときに次に求める形式を返す
 * @param target 断られた形式
 * @return 次に求める形式。もう無ければ None
 * @details UTF8_STRING を持たない古いクライアントのために、COMPOUND_TEXT、STRING の順に求め直す。
 */
static Atom next_paste_target(Atom target)
{
    if (target == xa_utf8) {
        return xa_compound_text;
    }

    if (target == xa_compound_text) {
        return XA_STRING;
    }

    return None;
}

/*!
 * @brief 選択範囲を、指定した形式で送るよう持ち主に求める
 * @param selection 求める選択範囲 (PRIMARY か CLIPBOARD)
 * @param target 求める形式
 * @param time 求めるきっかけになった操作の時刻
 * @return 求めたら true、選択範囲の持ち主がいなければ false
 */
static bool paste_x11_request(Atom selection, Atom target, const Time time)
{
    // 遅れて届いた別の選択範囲への返事を消すときに、今の要求の返事まで消さないよう、書き込み先は選択範囲ごとに分ける
    const auto property = XInternAtom(DPY, (selection == XA_PRIMARY) ? "__COPY_TEXT_PRIMARY" : "__COPY_TEXT_CLIPBOARD", False);
    if (XGetSelectionOwner(DPY, selection) == None) {
        return false;
    }

    request_selection = selection;
    request_target = target;
    XConvertSelection(DPY, selection, target, property, WIN, time);
    return true;
}

/*!
 * @brief 求めた選択範囲 (PRIMARY か CLIPBOARD) の返事を受け、文字列を入力に積む
 * @param ptr 持ち主からの返事
 * @details 返事の時刻は見ないので、持ち主が送ってきたものは何でも受け取る。
 */
static void paste_x11_accept(const XSelectionEvent *ptr)
{
    unsigned long left;
    constexpr auto offset = 0;
    constexpr auto length = 32000;
    XTextProperty xtextproperty;
    errr err = 0;

    // 続けて中ボタンを押したときなどに遅れて届いた、前の選択範囲や形式への返事は、今の要求への返事ではないので無視する。
    // 書き込まれていれば、受け取った側が消すという ICCCM の決まりのとおり消しておく
    if ((ptr->selection != request_selection) || (ptr->target != request_target)) {
        if (ptr->property != None) {
            XDeleteProperty(DPY, WIN, ptr->property);
        }

        return;
    }

    // この要求への返事を受けたので、後から届く同じ形式の返事は無視する。求め直すときは paste_x11_request() が入れ直す
    const auto target = std::exchange(request_target, None);

    if (ptr->property == None) {
        const auto next_target = next_paste_target(target);
        if ((next_target == None) || !paste_x11_request(ptr->selection, next_target, ptr->time)) {
            plog("Paste failure (remote client could not send).");
        }

        return;
    }

    // 求めた形式と違う型で書き込む持ち主もあるので型は問わずに読み、変換で実際の型 (encoding) を見る
    if (XGetWindowProperty(Metadpy->dpy, Infowin->win, ptr->property, static_cast<long>(offset), static_cast<long>(length), true, AnyPropertyType, &xtextproperty.encoding, &xtextproperty.format,
            &xtextproperty.nitems, &left, &xtextproperty.value) != Success) {
        plog("Paste failure (cannot read the selection).");
        return;
    }

    if (xtextproperty.encoding == None) {
        plog("Paste failure (remote client did not write the selection).");
        return;
    }

    // 大きな選択範囲を分けて送る INCR には対応しない
    if (xtextproperty.encoding == xa_incr) {
        XFree(xtextproperty.value);
        plog("Paste failure (too much text selected).");
        return;
    }

    // UTF8_STRING・COMPOUND_TEXT・STRING (Latin-1) のどれで受け取っても、日本語版は内部の文字コードの UTF-8 に、
    // 英語版はロケール (C) の ASCII に変換する。英語版で ASCII で表せない文字は、Xlib が既定の文字に置き換える
    char **list = nullptr;
    auto count = 0;
#ifdef JP
    const auto converted = Xutf8TextPropertyToTextList(DPY, &xtextproperty, &list, &count);
#else
    const auto converted = XmbTextPropertyToTextList(DPY, &xtextproperty, &list, &count);
#endif
    if (converted >= Success) {
        // 一部だけを入力しないよう、つなげて一度に積む。空の選択範囲なら list が無く、何も積まない
        std::string text;
        for (auto i = 0; i < count; i++) {
            text.append(list[i]);
        }

        if (list != nullptr) {
            XFreeStringList(list);
        }

        err = type_string(text);
    } else {
        plog("Paste failure (cannot convert the selection).");
    }

    XFree(xtextproperty.value);
    if (err) {
        plog("Paste failure (too much text selected).");
    }
}

/*!
 * @brief 選択範囲の文字列として渡せる形式なら、Xlib で変換するときの形式を返す
 * @param target 求められた形式
 * @return 変換の形式。文字列の形式でなければ tl::nullopt
 * @details TEXT は STRING で表せればそのまま、表せなければ COMPOUND_TEXT にする。
 * STRING (Latin-1) で表せない文字は、Xlib が既定の文字に置き換える。
 */
static tl::optional<XICCEncodingStyle> selection_text_style(Atom target)
{
    if (target == xa_utf8) {
        return XUTF8StringStyle;
    }

    if (target == xa_compound_text) {
        return XCompoundTextStyle;
    }

    if (target == xa_text) {
        return XStdICCTextStyle;
    }

    if (target == XA_STRING) {
        return XStringStyle;
    }

    return tl::nullopt;
}

/*!
 * @brief 選び終えたときに読んだ文字列を、求められた形式で相手の書き込み先へ書き込む
 * @param rq 相手の要求
 * @param property 書き込み先
 * @param style 変換の形式 (selection_text_style() で選んだもの)
 * @return 書き込んだら true、変換できないか、1 回の要求で送れない大きさなら false
 */
static bool paste_x11_send_text(XSelectionRequestEvent *rq, Atom property, XICCEncodingStyle style)
{
    char *list[] = { s_ptr->text.data() };
    XTextProperty text_property{};
    if (Xutf8TextListToTextProperty(DPY, list, 1, style, &text_property) < Success) {
        plog("Failed to send the selection: cannot convert the text.");
        return false;
    }

    const auto type = text_property.encoding;
    const std::string data(reinterpret_cast<const char *>(text_property.value), text_property.nitems);
    XFree(text_property.value);

    // 1 回の要求の上限 (4 バイト単位) を超えるなら断る。要求の頭 (BIG-REQUESTS で長さを広げると 28 バイト、
    // そうでなければ 24 バイト) を除いた分が中身に使える
    const auto extended_max_request = XExtendedMaxRequestSize(DPY);
    const auto max_data = (extended_max_request > 0) ? extended_max_request * 4 - 28 : XMaxRequestSize(DPY) * 4 - 24;
    if (std::cmp_greater(data.size(), max_data)) {
        plog("Failed to send the selection: too much text selected.");
        return false;
    }

    XChangeProperty(DPY, rq->requestor, property, type, 8, PropModeReplace, reinterpret_cast<const unsigned char *>(data.data()), static_cast<int>(data.size()));
    return true;
}

/*!
 * @brief ほかのアプリが求めた選択範囲を返す
 * @param rq 相手の要求
 * @details 文字列の形式 (UTF8_STRING・COMPOUND_TEXT・TEXT・STRING)、使える形式の一覧 (TARGETS)、
 * 選択範囲を持ち始めた時刻 (TIMESTAMP) に答え、ほかの形式 (MULTIPLE を含む) は断る。
 */
static void paste_x11_send(XSelectionRequestEvent *rq)
{
    XEvent event;
    XSelectionEvent *ptr = &(event.xselection);

    // 古いクライアントは書き込み先を指定しないので、ICCCM のとおり形式の名前を書き込み先にする
    const auto property = (rq->property == None) ? rq->target : rq->property;
    ptr->type = SelectionNotify;
    ptr->property = property;
    ptr->display = rq->display;
    ptr->requestor = rq->requestor;
    ptr->selection = rq->selection;
    ptr->target = rq->target;
    ptr->time = rq->time;

    // 返事の間に起きたエラーだけを無視するよう、前に送った要求のエラーを先に受け取っておく
    XSync(DPY, False);
    is_replying_selection = true;
    selection_reply_error.clear();
    const auto finish_reply = util::make_finalizer([] { is_replying_selection = false; });
    if (XGetSelectionOwner(DPY, rq->selection) != WIN) {
        // 選択範囲を手放した後に届いた要求には、形式の一覧も含めて答えない
        ptr->property = None;
    } else if (const auto style = selection_text_style(rq->target)) {
        if (!paste_x11_send_text(rq, property, *style)) {
            ptr->property = None;
        }
    } else if (rq->target == xa_targets) {
        Atom target_list[] = { xa_targets, xa_timestamp, xa_utf8, xa_compound_text, xa_text, XA_STRING };
        XChangeProperty(DPY, rq->requestor, property, XA_ATOM, 32, PropModeReplace, reinterpret_cast<unsigned char *>(target_list), std::size(target_list));
    } else if (rq->target == xa_timestamp) {
        // 32 ビットの形式の値は、Xlib では long で渡す
        const auto timestamp = static_cast<long>(s_ptr->time);
        XChangeProperty(DPY, rq->requestor, property, XA_INTEGER, 32, PropModeReplace, reinterpret_cast<const unsigned char *>(&timestamp), 1);
    } else {
        ptr->property = None;
    }

    // 書き込めなかったら、断ったことを知らせる
    XSync(DPY, False);
    if (!selection_reply_error.empty()) {
        ptr->property = None;
    }

    XSendEvent(DPY, rq->requestor, false, NoEventMask, &event);
    XSync(DPY, False);
    if (!selection_reply_error.empty()) {
        plog(fmt::format("Failed to send the selection: {}", selection_reply_error));
    }
}

/*
 * Handle various events conditional on presses of a mouse button.
 */
static void handle_button(Time time, int x, int y, int button, bool press)
{
    pixel_to_square(&x, &y, x, y);

    if (press && button == 1) {
        copy_x11_start(x, y);
    }
    if (!press && button == 1) {
        copy_x11_end(time);
    }
    // PRIMARY を貼り、PRIMARY の持ち主がいなければ CLIPBOARD を貼る
    if (!press && button == 2) {
        if (!paste_x11_request(XA_PRIMARY, xa_utf8, time)) {
            paste_x11_request(xa_clipboard, xa_utf8, time);
        }
    }
}

/*!
 * @brief ターミナルの列数と行数を、ウィンドウの今の大きさに合わせる
 * @param td ターミナルのデータ。そのターミナルと Infowin を有効にしておく
 * @details 列数か行数が変わったときは描き直す。最小の大きさより小さいときは、ウィンドウを最小の大きさに戻す
 */
static void fit_term_to_window(term_data &td)
{
    const int ox = Infowin->ox;
    const int oy = Infowin->oy;
    auto cols = std::max((Infowin->w - (ox + ox)) / td.fnt->wid, 1);
    auto rows = std::max((Infowin->h - (oy + oy)) / td.fnt->hgt, 1);
    if (&td == &data[0]) {
        cols = std::max(cols, MAIN_TERM_MIN_COLS);
        rows = std::max(rows, MAIN_TERM_MIN_ROWS);
    }

    const auto wid = cols * td.fnt->wid + (ox + ox);
    const auto hgt = rows * td.fnt->hgt + (oy + oy);
    const auto old_cols = game_term->wid;
    const auto old_rows = game_term->hgt;
    term_resize(cols, rows);

    // 以前は続く Expose での描き直しが、大きさを変えた端末の描き直しを兼ねていた。
    // Expose ではオフスクリーンを写すだけになったので、大きさが変わったときはここで描き直す
    if ((game_term->wid != old_cols) || (game_term->hgt != old_rows)) {
        term_fresh();
    }

    // 最小の大きさ (メインのウィンドウは MAIN_TERM_MIN_COLS×MAIN_TERM_MIN_ROWS、サブウィンドウは 1 セル) より
    // 縮められたときだけ戻す。セルの境目に揃えて戻すと、大きさの変更の単位
    // (WM_NORMAL_HINTS の PResizeInc) に従わないウィンドウマネージャ (WSLg など) では、
    // 引き伸ばしている間に戻した大きさが遅れて届き、ウィンドウが引き戻され続ける。
    // セルに満たない端は余白として残す
    if ((Infowin->w < wid) || (Infowin->h < hgt)) {
        Infowin_resize(std::max<int>(Infowin->w, wid), std::max<int>(Infowin->h, hgt));
    }
}

/*
 * Process events
 */
static errr CheckEvent(bool wait)
{
    term_data *old_td = (term_data *)(game_term->data);

    XEvent xev_body, *xev = &xev_body;

    term_data *td = nullptr;
    infowin *iwin = nullptr;

    int i;

#ifdef USE_XIM
    do {
#endif

        if (!wait && !XPending(Metadpy->dpy)) {
            return 1;
        }

        if (s_ptr->select && !s_ptr->drawn) {
            mark_selection();
        }

        XNextEvent(Metadpy->dpy, xev);

#ifdef USE_XIM
    } while (XFilterEvent(xev, xev->xany.window));
#endif

    if (xev->type == MappingNotify) {
        XRefreshKeyboardMapping(&xev->xmapping);
        return 0;
    }

    if (is_settings_menu_window(xev->xany.window)) {
        handle_settings_menu_event(*xev);
        term_activate(&old_td->t);
        Infowin_set(old_td->win.get());
        return 0;
    }

    for (i = 0; i < MAX_TERM_DATA; i++) {
        if (!data[i].win) {
            continue;
        }
        if (xev->xany.window == data[i].win->win) {
            td = &data[i];
            iwin = td->win.get();
            break;
        }
    }

    if (!td || !iwin) {
        return 0;
    }

    // メニューで出したサブウィンドウに入力が移ったら、メニューの操作を続けられるようメニューへ戻す
    if (xev->type == FocusIn) {
        return_focus_to_settings_menu(xev->xany.window);
    }

    if (route_shown_subwindow_event(*xev)) {
        term_activate(&old_td->t);
        Infowin_set(old_td->win.get());
        return 0;
    }

    term_activate(&td->t);
    Infowin_set(iwin);
    switch (xev->type) {
    case ButtonPress:
    case ButtonRelease: {
        bool press = (xev->type == ButtonPress);
        if (const auto step = find_font_size_wheel(xev->xbutton); step) {
            if (press) {
                change_font_size(*td, *step);
            }

            break;
        }

        int x = xev->xbutton.x;
        int y = xev->xbutton.y;
        int z;
        if (xev->xbutton.button == Button1) {
            z = 1;
        } else if (xev->xbutton.button == Button2) {
            z = 2;
        } else if (xev->xbutton.button == Button3) {
            z = 3;
        } else if (xev->xbutton.button == Button4) {
            z = 4;
        } else if (xev->xbutton.button == Button5) {
            z = 5;
        } else {
            z = 0;
        }

        handle_button(xev->xbutton.time, x, y, z, press);
        break;
    }
    case EnterNotify:
    case LeaveNotify: {
        break;
    }
    case MotionNotify: {
        int x = xev->xmotion.x;
        int y = xev->xmotion.y;
        unsigned int z = xev->xmotion.state;
        pixel_to_square(&x, &y, x, y);
        copy_x11_cont(x, y, z);
        break;
    }
    case SelectionNotify: {
        paste_x11_accept(&(xev->xselection));
        break;
    }
    case SelectionRequest: {
        paste_x11_send(&(xev->xselectionrequest));
        break;
    }
    case SelectionClear: {
        // CLIPBOARD を手放しても、PRIMARY を持っている間は選んだ範囲の枠を残す。
        // 別のウィンドウで選び直したときに前のウィンドウへ届く知らせでも、新しく選んだ範囲の枠は残す
        if ((xev->xselectionclear.selection == XA_PRIMARY) && (s_ptr->t == &td->t)) {
            s_ptr->select = false;
            mark_selection();
        }

        break;
    }
    case KeyRelease: {
        last_key_release = std::make_pair(xev->xkey.keycode, xev->xkey.time);
        break;
    }
    case KeyPress: {
        if (is_settings_menu_shortcut(xev->xkey)) {
            if (!is_auto_repeat(xev->xkey)) {
                toggle_settings_menu();
            }

            break;
        }

        if (const auto subwindow = find_subwindow_shortcut(xev->xkey); subwindow) {
            // 押したままにしたときの自動リピートのたびに切り替えると点滅するので、最初に押したときだけ切り替える
            if (!is_auto_repeat(xev->xkey)) {
                toggle_subwindow(*subwindow);
            }

            break;
        }

        // 押したままにしたときの自動リピートでは、続けて大きさを変える
        if (const auto step = find_font_size_shortcut(xev->xkey); step) {
            change_font_size(*td, *step);
            break;
        }

        term_activate(&old_td->t);
        react_keypress(&(xev->xkey));
        break;
    }
    case Expose: {
        // オフスクリーンは常に画面の内容を保っているので、描き直さずに写すだけでよい
        Infowin_present_area(xev->xexpose.x, xev->xexpose.y, xev->xexpose.width, xev->xexpose.height);
        break;
    }
    case MapNotify: {
        Infowin->mapped = 1;
        game_term->mapped_flag = true;

        // 閉じていた間は term_fresh() が何もしないので、オフスクリーンは閉じる前のままになっている。
        // 以前は続く Expose での描き直しがこれを兼ねていたが、Expose では写すだけになったので、ここで描く
        term_fresh();
        break;
    }
    case UnmapNotify: {
        Infowin->mapped = 0;
        game_term->mapped_flag = false;
        break;
    }
    case ClientMessage: {
        /*!
         * @brief Handle window close request
         * @note X11にはウインドウの強制終了時に発生するDestroyNotifyというイベントも存在するが､
         *  追加のキー入力が不可能になるため通常の終了シーケンスの実行が(おそらく)不可能｡
         */
        if (xev->xclient.message_type == xa_wm_protocols &&
            (Atom)xev->xclient.data.l[0] == xa_delete_window) {
            // メインのウィンドウは終了し、サブウィンドウは隠す (ショートカットで出し直せる)
            if (td == &data[0]) {
                term_activate(&old_td->t);
                term_key_push(SPECIAL_KEY_QUIT);
            } else {
                hide_subwindow(static_cast<int>(td - data));
            }
        }
        break;
    }
    case ConfigureNotify: {
        // 引き伸ばしている間は大きさの変更が続けて届く。途中の大きさごとに描き直すと、とくにメインの
        // ウィンドウでは画面全体を描き直すため追従が遅れるので、たまっている分は読み捨てて最後の大きさだけ扱う
        while (XCheckTypedWindowEvent(Metadpy->dpy, iwin->win, ConfigureNotify, xev)) {
            ;
        }

        Infowin->x = xev->xconfigure.x;
        Infowin->y = xev->xconfigure.y;
        Infowin->w = xev->xconfigure.width;
        Infowin->h = xev->xconfigure.height;
        // オフスクリーンは広げるだけにする。メインのウィンドウは最小の大きさより縮めても下で元に戻されるので、
        // 縮めて作り直すと、端末の大きさは変わらず描き直されないまま、はみ出した部分の内容を失ってしまう
        if ((Infowin->w > Infowin->buffer_w) || (Infowin->h > Infowin->buffer_h)) {
            Infowin_create_buffer(std::max(Infowin->w, Infowin->buffer_w), std::max(Infowin->h, Infowin->buffer_h));
        }
        fit_term_to_window(*td);

        // サブウィンドウを最大化などのまま隠したときに戻せるよう、一時的な状態でない間の位置と大きさを覚える
        if (td != &data[0]) {
            remember_normal_geometry(*td);
        }

        break;
    }
#ifdef USE_XIM
    case FocusIn: {
        if (iwin->xic) {
            XSetICFocus(iwin->xic);
        }
        Focuswin = iwin;
        break;
    }
    case FocusOut: {
        if (iwin->xic) {
            XUnsetICFocus(iwin->xic);
        }

        break;
    }
#endif
    }

    // ショートカットや閉じるボタンでフォントや表示が変わったら、開いているメニューの表示を合わせる
    refresh_settings_menu();
    term_activate(&old_td->t);
    Infowin_set(old_td->win.get());
    return 0;
}

/*
 * Initialize sound
 */
static void init_sound()
{
    const std::filesystem::path sound_player = "./playwave.sh";

    use_sound = unix_sound::init_sound(path_build(ANGBAND_DIR_XTRA, "sound"), sound_player);
    return;
}

/*
 * Hack -- make a sound
 */
static errr game_term_request_x11_sound(int v)
{
    if (!use_sound) {
        return 1;
    }
    auto ret = unix_sound::play_sound(v);
    if (ret) {
        return 0;
    }
    return 1;
}

/*!
 * @brief BGM の設定をまだ読み込んでいなければ読み込む
 * @details
 * 設定の読み込みはダンジョンやモンスターの一覧を使うので、init_angband() の後でなければならない。
 * そのため起動時ではなく、最初に BGM を求められたときに呼ぶ。
 */
static void init_music()
{
    static auto is_initialized = false;
    if (is_initialized) {
        return;
    }

    unix_music::init_music(path_build(ANGBAND_DIR_XTRA, "music"));
    is_initialized = true;
}

/*!
 * @brief BGM を再生する
 * @param n BGM の種類。TerminalRequest の音楽の番号
 * @param v 種類ごとの BGM の番号
 * @return BGM を使う設定で、unix_music::play_music() が成功を返したなら true
 */
static bool game_term_request_x11_music(int n, int v)
{
    if (!use_music) {
        return false;
    }

    init_music();
    return unix_music::play_music(n, v);
}

/*!
 * @brief 場面に合った BGM を再生する
 * @param v 曲を選ぶ場面の表の番号 (get_scene_type_list() に渡す)
 * @return BGM を使う設定なら true
 */
static bool game_term_request_x11_scene(int v)
{
    if (!use_music) {
        return false;
    }

    init_music();
    unix_music::play_music_scene(v);
    return true;
}

/*
 * Handle "activation" of a term
 */
static errr game_term_request_x11_level(int v)
{
    term_data *td = (term_data *)(game_term->data);
    if (v) {
        Infowin_set(td->win.get());
        Infofnt_set(td->fnt.get());
    }

    return 0;
}

/*
 * React to changes
 */
static errr game_term_request_x11_react(void)
{
    int i;

    if (Metadpy->color) {
        for (i = 0; i < 256; i++) {
            if ((color_table[i][0] != angband_color_table[i][0]) || (color_table[i][1] != angband_color_table[i][1]) || (color_table[i][2] != angband_color_table[i][2]) || (color_table[i][3] != angband_color_table[i][3])) {
                Pixell pixel;
                color_table[i][0] = angband_color_table[i][0];
                color_table[i][1] = angband_color_table[i][1];
                color_table[i][2] = angband_color_table[i][2];
                color_table[i][3] = angband_color_table[i][3];
#ifdef USE_XFT
                XftColor c = create_pixel(Metadpy->dpy, color_table[i][1], color_table[i][2], color_table[i][3]);
                pixel.xft = c;
                pixel.pixel = static_cast<uint32_t>(c.pixel);
#else
                pixel.pixel = create_pixel(Metadpy->dpy, color_table[i][1], color_table[i][2], color_table[i][3]);
#endif
                // カラーの画面では、前景色は初期化のときもここでも create_pixel() で確保したものなので、使わなくなった側を解放する
                const auto old_pixel = clr[i]->fg;
                Infoclr_set(clr[i].get());
                const auto &unused_pixel = (Infoclr_change_fg(pixel) == 0) ? old_pixel : pixel;
#ifdef USE_XFT
                free_pixel(Metadpy->dpy, unused_pixel.xft);
#else
                free_pixel(Metadpy->dpy, unused_pixel.pixel);
#endif
            }
        }
    }

    return 0;
}

/*
 * Handle a "special request"
 */
static errr game_term_request_x11(TerminalRequest tr, int value)
{
    switch (tr) {
    case TerminalRequest::NOISE:
        Metadpy_do_beep();
        return 0;
    case TerminalRequest::SOUND:
        return game_term_request_x11_sound(value);

        // music volume is not implemented for now
    case TerminalRequest::MUSIC_BASIC:
    case TerminalRequest::MUSIC_DUNGEON:
    case TerminalRequest::MUSIC_QUEST:
    case TerminalRequest::MUSIC_TOWN:
    case TerminalRequest::MUSIC_MONSTER: {
        return game_term_request_x11_music(enum2i(tr), value) ? 0 : 1;
    }
    case TerminalRequest::MUSIC_MUTE:
        unix_music::stop_music();
        return 0;
    case TerminalRequest::SCENE: {
        return game_term_request_x11_scene(value) ? 0 : 1;
    }
    case TerminalRequest::FRESH:
        Infowin_present();
        // TrueType フォントで描くときだけ X サーバとの同期を待ち、ビットマップフォントなら送るだけにする
        Metadpy_update(1, use_xft_runtime, 0);
        return 0;
    case TerminalRequest::BORED:
        return CheckEvent(0);
    case TerminalRequest::EVENT:
        return CheckEvent(value);
    case TerminalRequest::FLUSH:
        while (!CheckEvent(false)) {
            ;
        }
        return 0;
    case TerminalRequest::LEVEL:
        return game_term_request_x11_level(value);
    case TerminalRequest::CLEAR:
        Infowin_wipe();
        s_ptr->drawn = false;
        return 0;
    case TerminalRequest::DELAY:
        if (value > 0) {
            usleep(1000 * value);
        }
        return 0;
    case TerminalRequest::REACT:
        return game_term_request_x11_react();
    // このフロントエンドでは扱わない。未対応は 1 を返す。
    case TerminalRequest::SHAPE:
    case TerminalRequest::FROSH:
    case TerminalRequest::ALIVE:
        return 1;
    }

    return 1;
}

/*!
 * @brief タイルを使っているときのカーソルを、二重の枠で描く
 * @param x 左端の桁
 * @param y 上端の行
 * @param width 枠の幅 (画素)
 * @param height 枠の高さ (画素)
 */
static void draw_tile_cursor(int x, int y, int width, int height)
{
    int left;
    int top;
    square_to_pixel(&left, &top, x, y);
    XDrawRectangle(Metadpy->dpy, Infowin->drawable, xor_->gc, left, top, width - 1, height - 1);
    XDrawRectangle(Metadpy->dpy, Infowin->drawable, xor_->gc, left + 1, top + 1, width - 3, height - 3);
    Infowin_mark_dirty(left, top, width, height);
}

/*
 * Draw the cursor as an inverted rectangle.
 *
 * Consider a rectangular outline like "main-mac.c".  XXX XXX
 */
static errr game_term_curs_x11(int x, int y)
{
    if (use_graphics) {
        draw_tile_cursor(x, y, Infofnt->wid, Infofnt->hgt);
    } else {
        Infoclr_set(xor_.get());
        draw_cursor(x, y, 1);
    }

    return 0;
}

/*
 * Draw the double width cursor
 */
static errr game_term_bigcurs_x11(int x, int y)
{
    if (use_graphics) {
        // 地図を拡大したタイル (4 セル × 2 行) の中なら、そのブロック全体を囲む (Windows 版と同じ)
        const auto block = term_tile_block_at(*game_term->scr, x, y);
        int width = Infofnt->twid;
        int height = Infofnt->hgt;
        if (block.zoomed()) {
            x = block.x;
            y = block.y;
            width = Infofnt->wid * block.width;
            height = Infofnt->hgt * block.height;
        }

        draw_tile_cursor(x, y, width, height);
    } else {
        Infoclr_set(xor_.get());
        draw_cursor(x, y, 2);
    }

    return 0;
}

/*
 * Erase some characters.
 */
static errr game_term_wipe_x11(int x, int y, int n)
{
    Infoclr_set(clr[TERM_DARK].get());
    Infofnt_text_non(x, y, "", n);
    s_ptr->drawn = false;
    return 0;
}

/*
 * Draw some textual characters.
 */
static errr game_term_text_x11(TERM_LEN x, TERM_LEN y, int n, TERM_COLOR a, std::string_view text)
{
    Infoclr_set(clr[a].get());
    Infofnt_text_std(x, y, text, n);
    s_ptr->drawn = false;
    return 0;
}

/*
 * Draw some graphical characters.
 */
static errr game_term_pict_x11(TERM_LEN x, TERM_LEN y, const std::vector<uint8_t> &foreground_attributes, std::string_view cp, const std::vector<uint8_t> &background_attributes, std::string_view tcp)
{
    const auto n = static_cast<int>(foreground_attributes.size());
    int i, x1, y1;

    TERM_COLOR a;
    char c;

    TERM_COLOR ta;
    char tc;

    int x2, y2;

    term_data *td = (term_data *)(game_term->data);

    y *= Infofnt->hgt;
    x *= Infofnt->wid;

    y += Infowin->oy;
    x += Infowin->ox;
    // 最後のタイルは 2 倍幅で描くことがある
    Infowin_mark_dirty(x, y, (n - 1) * td->fnt->wid + td->fnt->twid, td->fnt->hgt);
    const auto copy_tile = [&](GC gc, int src_x, int src_y) {
        XCopyArea(Metadpy->dpy, td->tiles, td->win->drawable, gc, src_x, src_y, td->fnt->twid, td->fnt->hgt, x, y);
    };
    for (i = 0; i < n; ++i, x += td->fnt->wid) {
        a = foreground_attributes[i];
        c = cp[i];
        ta = background_attributes[i];
        tc = tcp[i];
        x1 = (c & 0x7F) * td->fnt->twid;
        y1 = (a & 0x7F) * td->fnt->hgt;
        if (td->tiles_width < x1 + td->fnt->wid || td->tiles_height < y1 + td->fnt->hgt) {
            XFillRectangle(Metadpy->dpy, td->win->drawable, clr[0]->gc, x, y, td->fnt->twid, td->fnt->hgt);
            continue;
        }

        x2 = (tc & 0x7F) * td->fnt->twid;
        y2 = (ta & 0x7F) * td->fnt->hgt;

        if (((x1 == x2) && (y1 == y2)) || !(((byte)ta & 0x80) && ((byte)tc & 0x80)) || td->tiles_width < x2 + td->fnt->wid || td->tiles_height < y2 + td->fnt->hgt) {
            copy_tile(plain_gc(), x1, y1);
        } else {
            // 地形を写した上に、重ねるタイルを透過しない画素だけ写す
            copy_tile(plain_gc(), x2, y2);
            XSetClipOrigin(Metadpy->dpy, td->tiles_mask_gc, x - x1, y - y1);
            copy_tile(td->tiles_mask_gc, x1, y1);
        }
    }

    s_ptr->drawn = false;
    return 0;
}

namespace {
/*!
 * @brief 写す画素を 1 にしたクリップマスクを組み立てる
 * @details XBM の形式 (1 行ごとにバイトの境目に揃え、下位のビットから左の画素) で持つ。
 */
class ClipMaskBits {
public:
    ClipMaskBits(int w, int h)
        : width(w)
        , height(h)
        , bytes_per_line((w + 7) / 8)
        , bits(static_cast<size_t>(this->bytes_per_line) * h)
    {
    }

    void set(int x, int y)
    {
        this->bits[static_cast<size_t>(y) * this->bytes_per_line + x / 8] |= static_cast<char>(1 << (x % 8));
    }

    /*!
     * @brief このマスクをクリップマスクにした GC を作る
     * @param drawable GC を使う描画先 (深さを揃える)
     * @return 作った GC
     */
    GC create_gc(Drawable drawable) const
    {
        auto *dpy = Metadpy->dpy;
        const auto mask = XCreateBitmapFromData(dpy, Metadpy->root, this->bits.data(), this->width, this->height);
        XGCValues gcv{};
        gcv.graphics_exposures = False;
        gcv.clip_mask = mask;
        auto *gc = XCreateGC(dpy, drawable, GCGraphicsExposures | GCClipMask, &gcv);

        // GC が参照している間は X サーバの中でマスクが保たれるので、ここで手放してよい
        XFreePixmap(dpy, mask);
        return gc;
    }

private:
    int width;
    int height;
    int bytes_per_line;
    std::vector<char> bits;
};
}

/*!
 * @brief タイルの画像を X サーバに置く
 * @param td 端末
 * @param image セルの大きさに拡大したタイルの画像
 * @details 重ねるタイルの透過する色は、画像の (0, セルの高さ × 6) の画素の色とする。
 * その色でない画素を 1 にしたマスクも作り、重ねるタイルはこのマスクで切り抜いて写す。
 */
static void upload_tiles(term_data &td, XImage *image)
{
    auto *dpy = Metadpy->dpy;
    const auto width = image->width;
    const auto height = image->height;
    td.tiles_width = width;
    td.tiles_height = height;
    td.tiles = XCreatePixmap(dpy, Metadpy->root, width, height, image->depth);
    XPutImage(dpy, td.tiles, plain_gc(), image, 0, 0, 0, 0, width, height);

    ClipMaskBits mask(width, height);
    const auto blank = XGetPixel(image, 0, td.fnt->hgt * 6);
    for (auto y = 0; y < height; ++y) {
        for (auto x = 0; x < width; ++x) {
            if (XGetPixel(image, x, y) != blank) {
                mask.set(x, y);
            }
        }
    }
    td.tiles_mask_gc = mask.create_gc(td.tiles);
}

#ifdef HAVE_LIBPNG
namespace {
/*!
 * @brief TrueColor の画面で、0x00RRGGBB の色を X の画素値に変える
 */
class TrueColorConverter {
public:
    explicit TrueColorConverter(const Visual &visual)
        : red(static_cast<uint32_t>(visual.red_mask))
        , green(static_cast<uint32_t>(visual.green_mask))
        , blue(static_cast<uint32_t>(visual.blue_mask))
    {
    }

    uint32_t to_pixel(uint32_t rgb) const
    {
        return this->red.place((rgb >> 16) & 0xff) | this->green.place((rgb >> 8) & 0xff) | this->blue.place(rgb & 0xff);
    }

private:
    class Channel {
    public:
        explicit Channel(uint32_t mask)
        {
            // マスクは 32bit に収まる。32 以上のシフトは未定義なので、そこで止める
            while ((mask != 0) && (this->shift < 32) && !((mask >> this->shift) & 1U)) {
                ++this->shift;
            }
            while ((this->shift + this->bits < 32) && ((mask >> (this->shift + this->bits)) & 1U)) {
                ++this->bits;
            }
        }

        uint32_t place(uint32_t value) const
        {
            const auto scaled = this->bits >= 8 ? value << (this->bits - 8) : value >> (8 - this->bits);
            return scaled << this->shift;
        }

    private:
        int shift = 0;
        int bits = 0;
    };

    Channel red;
    Channel green;
    Channel blue;
};

tl::optional<RgbImage> original32_image;
tl::optional<TrueColorConverter> original32_converter;

/*!
 * @brief Original32 の画像を読み込み、見やすく補正する
 * @param path 画像のパス
 * @return 読み込めたか
 */
bool load_original32(const std::filesystem::path &path)
{
    auto *visual = DefaultVisual(Metadpy->dpy, DefaultScreen(Metadpy->dpy));
    if (visual->c_class != TrueColor) {
        plog(_("Original32 のタイルは TrueColor の画面でしか使えません。", "Original32 tiles require a TrueColor display."));
        return false;
    }
    auto image = read_png(path);
    if (!image) {
        plog(fmt::format(_("画像 '{}' を読み込めません。", "Cannot read image file '{}'"), path.string()));
        return false;
    }
    original_tiles::detect_catalogs(image->width, image->height);
    // 補正できないのは、幅が違うかモンスターやプレイヤーの画像の範囲が無い画像なので、文字の表示に戻す
    if (!original_tiles::make_image_readable(image->pixels, image->width, image->height)) {
        original_tiles::detect_catalogs(0, 0);
        plog(fmt::format(_("画像 '{}' は Original32 のタイルの画像ではありません。", "Image file '{}' is not an Original32 tile image."), path.string()));
        return false;
    }
    original32_image = std::move(image);
    original32_converter.emplace(*visual);
    return true;
}

/*!
 * @brief 拡大タイルの大きさまで描ける作業用の画像を作る
 * @param dpy ディスプレイ
 * @param width 幅 (画素)
 * @param height 高さ (画素)
 * @return 作った画像。作れなければ nullptr
 */
XImage *create_original32_canvas(Display *dpy, int width, int height)
{
    auto *image = XCreateImage(dpy, DefaultVisual(dpy, DefaultScreen(dpy)), DefaultDepth(dpy, DefaultScreen(dpy)), ZPixmap, 0, nullptr, width, height, 32, 0);
    if (image == nullptr) {
        return nullptr;
    }
    image->data = static_cast<char *>(malloc(static_cast<size_t>(image->bytes_per_line) * height));
    if (image->data == nullptr) {
        XDestroyImage(image);
        return nullptr;
    }
    return image;
}

/*!
 * @brief 記号に対応するタイルを、描く大きさに拡大して X サーバに置いたものを得る
 * @param td 端末
 * @param width 描く幅 (画素)
 * @param height 描く高さ (画素)
 * @param symbol 端末のセルの属性と文字
 * @return タイル。記号に対応するタイルが無ければ nullptr
 * @details 大きさとタイルの組み合わせを初めて使うときだけ、Windows 版の StretchBlt (COLORONCOLOR) と同じく最近傍で拡大し、
 * X の画素値に変えて X サーバへ送る。透過するタイルは、透過色の画素を写さないようマスクも作る。
 */
const Original32Tile *find_original32_tile(term_data &td, int width, int height, DisplaySymbol symbol)
{
    const auto source = original_tiles::tile_source(symbol);
    if (!source) {
        return nullptr;
    }
    const auto &image = *original32_image;
    const auto source_x = source->column * 32;
    const auto source_y = source->row * 32;
    if ((source_x + 32 > image.width) || (source_y + 32 > image.height)) {
        return nullptr;
    }
    const Original32TileKey key{ width, height, source->column, source->row, source->transparent };
    if (const auto it = td.original32_tiles.find(key); it != td.original32_tiles.end()) {
        return &it->second;
    }

    auto *canvas = td.original32_canvas;
    tl::optional<ClipMaskBits> mask;
    if (source->transparent) {
        mask.emplace(width, height);
    }
    for (auto y = 0; y < height; ++y) {
        const auto *row = &image.pixels[static_cast<size_t>(source_y + y * 32 / height) * image.width + source_x];
        for (auto x = 0; x < width; ++x) {
            const auto pixel = row[x * 32 / width] & 0x00ffffffU;
            XPutPixel(canvas, x, y, original32_converter->to_pixel(pixel));
            if (mask && (pixel != original_tiles::ACTOR_TRANSPARENT)) {
                mask->set(x, y);
            }
        }
    }
    Original32Tile tile{};
    tile.pixmap = XCreatePixmap(Metadpy->dpy, Metadpy->root, width, height, canvas->depth);
    XPutImage(Metadpy->dpy, tile.pixmap, plain_gc(), canvas, 0, 0, 0, 0, width, height);
    if (mask) {
        tile.mask_gc = mask->create_gc(tile.pixmap);
    }
    return &td.original32_tiles.emplace(key, tile).first->second;
}

/*!
 * @brief タイルの上に実際のフォントで文字を描く (黒い縁取り付き)
 * @param td 端末
 * @param x 描く範囲の左端 (画素)
 * @param y 描く範囲の上端 (画素)
 * @param width 描く範囲の幅 (画素)
 * @param height 描く範囲の高さ (画素)
 * @param character 文字
 * @param color 文字の色
 */
void draw_original32_glyph(const term_data &td, int x, int y, int width, int height, char character, int color)
{
    const auto &font = *td.fnt;
    const auto text_x = x + (width - font.wid) / 2;
    const auto text_y = y + (height - font.hgt) / 2 + font.asc;
    const auto draw = [&](int dx, int dy, const infoclr &iclr) {
#ifdef USE_XFT
        if (use_xft_runtime) {
            // ASCII の文字なので UTF-8 への変換は要らない
            XftDrawString8(td.win->draw, &iclr.fg.xft, font.xft_info, text_x + dx, text_y + dy, reinterpret_cast<const FcChar8 *>(&character), 1);
            return;
        }
#endif
        XmbDrawString(Metadpy->dpy, td.win->drawable, font.fontset_info, iclr.gc, text_x + dx, text_y + dy, &character, 1);
    };
    for (const auto &[dx, dy] : { std::pair{ -1, 0 }, std::pair{ 1, 0 }, std::pair{ 0, -1 }, std::pair{ 0, 1 } }) {
        draw(dx, dy, *clr[TERM_DARK]);
    }
    draw(0, 0, *clr[color]);

    auto left = text_x - font.ink_left;
    auto top = text_y - font.asc;
    auto right = text_x + font.wid + font.ink_right;
    auto bottom = top + font.hgt;
#ifdef USE_XFT
    if (use_xft_runtime) {
        // TrueType の字形は送り幅の外へはみ出すことがあるので、実際に描く範囲も含める
        XGlyphInfo extents;
        XftTextExtents8(Metadpy->dpy, font.xft_info, reinterpret_cast<const FcChar8 *>(&character), 1, &extents);
        left = std::min(left, text_x - extents.x);
        top = std::min(top, text_y - extents.y);
        right = std::max(right, text_x - extents.x + extents.width);
        bottom = std::max(bottom, text_y - extents.y + extents.height);
    }
#endif

    // 縁取りは上下左右に 1 画素ずらして描くので、1 セルのタイルではタイルの外へ出る
    Infowin_mark_dirty(left - 1, top - 1, right - left + 2, bottom - top + 2);
}
}

/*!
 * @brief Original32 のタイルを描く
 * @details Windows 版の term_pict_win() の Original32 の描画と同じ順で、地形の上にアクターやアイテムを重ねる。
 */
static errr game_term_pict_original32_x11(TERM_LEN x, TERM_LEN y, const std::vector<uint8_t> &foreground_attributes, std::string_view cp, const std::vector<uint8_t> &background_attributes, std::string_view tcp)
{
    const auto n = static_cast<int>(foreground_attributes.size());
    auto *td = static_cast<term_data *>(game_term->data);
    const auto *canvas = td->original32_canvas;
    const auto black = original32_converter->to_pixel(0);
    auto px = x * td->fnt->wid + td->win->ox;
    const auto py = y * td->fnt->hgt + td->win->oy;
    for (auto i = 0; i < n; ++i, px += td->fnt->wid) {
        // 一括描画には、左側のタイルで描画済みの右半分が含まれることがある。
        if (original_tiles::is_bigtile_continuation({ foreground_attributes[i], cp[i] })) {
            continue;
        }
        const auto block = term_tile_block_at(term_pict_buffer(), x + i, y);
        const auto width = std::min(td->fnt->wid * block.width, canvas->width);
        const auto height = std::min(td->fnt->hgt * block.height, canvas->height);
        const auto copy_tile = [&](const Original32Tile *tile) {
            if (tile == nullptr) {
                return;
            }
            auto *gc = plain_gc();
            if (tile->mask_gc != nullptr) {
                gc = tile->mask_gc;
                XSetClipOrigin(Metadpy->dpy, gc, px, py);
            }
            XCopyArea(Metadpy->dpy, tile->pixmap, td->win->drawable, gc, 0, 0, width, height, px, py);
        };
        // 透過しない地形のタイルは描く範囲をすべて覆うので、黒く塗るのはタイルが無いか透過するときだけでよい
        const auto *terrain = find_original32_tile(*td, width, height, { background_attributes[i], tcp[i] });
        if ((terrain == nullptr) || (terrain->mask_gc != nullptr)) {
            fill_rectangle(td->win->drawable, black, px, py, width, height);
        }
        copy_tile(terrain);
        const DisplaySymbol foreground{ foreground_attributes[i], cp[i] };
        const auto is_catalog_monster = original_tiles::monster_catalog_available && original_tiles::decode_monster_catalog_tile(foreground).has_value();
        const auto glyph_color = is_catalog_monster ? tl::optional<int>{} : original_tiles::decode_glyph_color(foreground);
        if (is_catalog_monster || (!glyph_color && ((foreground_attributes[i] != background_attributes[i]) || (cp[i] != tcp[i])))) {
            copy_tile(find_original32_tile(*td, width, height, foreground));
        }
        Infowin_mark_dirty(px, py, width, height);
        if (glyph_color) {
            draw_original32_glyph(*td, px, py, width, height, static_cast<char>(cp[i] & 0x7f), *glyph_color);
        }
    }

    s_ptr->drawn = false;
    return 0;
}
#endif

#ifdef USE_XIM
static void IMDestroyCallback(XIM, XPointer, XPointer);

static void IMInstantiateCallback(Display *display, XPointer unused1, XPointer unused2)
{
    XIM xim;
    XIMCallback ximcallback;
    XIMStyles *xim_styles = nullptr;
    int i;

    (void)unused1;
    (void)unused2;

    xim = XOpenIM(display, nullptr, nullptr, nullptr);
    if (!xim) {
        fmt::println("can't open IM");
        return;
    }

    ximcallback.callback = IMDestroyCallback;
    ximcallback.client_data = nullptr;
    XSetIMValues(xim, XNDestroyCallback, &ximcallback, nullptr);
    XGetIMValues(xim, XNQueryInputStyle, &xim_styles, nullptr);
    for (i = 0; i < xim_styles->count_styles; i++) {
        if (xim_styles->supported_styles[i] == (XIMPreeditNothing | XIMStatusNothing)) {
            break;
        }
    }
    const auto is_supported = i < xim_styles->count_styles;
    XFree(xim_styles);
    if (!is_supported) {
        fmt::println("Sorry, your IM does not support 'Root' preedit style...");
        XCloseIM(xim);
        return;
    }

    Metadpy->xim = xim;

    for (i = 0; i < MAX_TERM_DATA; i++) {
        infowin *iwin = data[i].win.get();
        if (!iwin) {
            continue;
        }
        iwin->xic = XCreateIC(xim, XNInputStyle, (XIMPreeditNothing | XIMStatusNothing), XNClientWindow, iwin->win, XNFocusWindow, iwin->win, nullptr);
        if (!iwin->xic) {
            fmt::println("Can't create input context for Term{}", i);
            continue;
        }

        // XGetICValues はフィルタするイベントのマスクを long へ書く
        long filter_events = 0;
        if (XGetICValues(iwin->xic, XNFilterEvents, &filter_events, nullptr) != nullptr) {
            filter_events = 0;
        }
        iwin->xic_mask = static_cast<uint32_t>(filter_events);

        XSelectInput(Metadpy->dpy, iwin->win, static_cast<long>(iwin->mask | iwin->xic_mask));
    }

    return;
}

static void IMDestroyCallback(XIM xim, XPointer client_data, XPointer call_data)
{
    int i;
    (void)xim;
    (void)client_data;

    if (call_data == nullptr) {
        XRegisterIMInstantiateCallback(Metadpy->dpy, nullptr, nullptr, nullptr, IMInstantiateCallback, nullptr);
    }

    for (i = 0; i < MAX_TERM_DATA; i++) {
        infowin *iwin = data[i].win.get();
        if (!iwin) {
            continue;
        }
        if (iwin->xic_mask) {
            XSelectInput(Metadpy->dpy, iwin->win, static_cast<long>(iwin->mask));
            iwin->xic_mask = 0;
        }
        iwin->xic = nullptr;
    }

    Metadpy->xim = nullptr;
}
#endif

namespace {
//! 終了時に書き戻す設定 (起動時に読んだ設定ファイルの中身)。ターミナルを作り終えるまでと、設定ファイルを読めなかったときは書き戻さない
tl::optional<X11Settings> settings_to_save;

//! 設定ファイルを読めず書き戻さないときに、フォントの種類を替える前のフォントを覚えておく先
X11Settings fonts_without_settings_file;

#ifdef USE_XFT
//! 終了時にフォントの種類を設定ファイルへ書くか。フォントの環境変数で種類を決めたときは、メニューで切り替えるまで書かない
bool saves_font_type = true;
#endif

//! 設定ファイルのフォントを使うか、既定のフォントにするかを決めた結果
struct ChosenFont {
    std::string name{}; //!< フォントの名前
    bool keeps_saved_font = false; //!< 設定ファイルのフォントを開けずに既定のフォントにしたか。終了時に設定ファイルのフォントを書き換えない
};

/*!
 * @brief 設定ファイルのフォントを開けるならそれを、開けなければ既定のフォントを使う
 * @param saved_font 設定ファイルのフォント
 * @param default_name 既定のフォントの名前
 * @return 決めたフォント
 * @details 設定ファイルのフォントを一時的に開けない (フォントのディレクトリがまだ無いなど) ときは、次のために設定ファイルの値を残す
 */
ChosenFont saved_font_or_default(const tl::optional<std::string> &saved_font, const std::string &default_name)
{
    if (!saved_font) {
        return { .name = default_name, .keeps_saved_font = false };
    }

    if (can_open_font(*saved_font)) {
        return { .name = *saved_font, .keeps_saved_font = false };
    }

    return { .name = default_name, .keeps_saved_font = true };
}

//! 共通のフォントを使うターミナルが使うフォント
ChosenFont common_font;

/*!
 * @brief 設定ファイルのパスを求める
 * @return ユーザーディレクトリの x11.json のパス
 */
std::filesystem::path settings_file_path()
{
    return path_parse(path_build(ANGBAND_DIR_USER, X11SettingsFile::FILE_NAME));
}

/*!
 * @brief 環境変数を読む
 * @param name 環境変数の名前
 * @return 値。無ければ tl::nullopt
 */
tl::optional<std::string> lookup_environment(std::string_view name)
{
    const std::string key(name);
    if (const auto *value = getenv(key.data())) {
        return std::string(value);
    }

    return tl::nullopt;
}

/*!
 * @brief ターミナルの既定のフォントを返す
 * @param term_index ターミナルの番号
 * @return メインのウィンドウとサブウィンドウで、使う種類 (TrueType かビットマップか) のフォントの既定値。
 * TrueType フォントは、ANGBAND_X11_DEFAULT_FONT_<番号> があればそれを既定にする
 * @details パッケージの起動スクリプトが、同梱したフォントを既定のフォントとして渡すのに使う。
 * 利用者の指定 (ANGBAND_X11_FONT_<番号>) と違い、既定のフォントなので x11.json に保存したフォントより優先せず、保存もしない
 */
std::string default_font(int term_index)
{
#ifdef USE_XFT
    if (use_xft_runtime) {
        if (auto package_default = lookup_environment(fmt::format("ANGBAND_X11_DEFAULT_FONT_{}", term_index)); package_default && !package_default->empty()) {
            return std::move(*package_default);
        }

        return (term_index == 0) ? DEFAULT_X11_FONT_TRUETYPE : DEFAULT_X11_FONT_TRUETYPE_SUB;
    }
#endif
    return (term_index == 0) ? DEFAULT_X11_FONT_BMP : DEFAULT_X11_FONT_BMP_SUB;
}

/*!
 * @brief 共通のフォントの既定値を返す
 * @return ビルドのサブウィンドウの既定のフォント。共通のフォントを使うのは、既定ではサブウィンドウだけなので
 * @details ANGBAND_X11_DEFAULT_FONT_1 はターミナル 1 だけの既定なので、共通のフォントの既定には使わない
 */
std::string default_common_font()
{
#ifdef USE_XFT
    if (use_xft_runtime) {
        return DEFAULT_X11_FONT_TRUETYPE_SUB;
    }
#endif
    return DEFAULT_X11_FONT_BMP_SUB;
}

/*!
 * @brief ターミナルが共通のフォントと違う既定のフォントを持つかを調べる
 * @param term_index ターミナルの番号
 * @return メインのウィンドウか、既定のフォントが共通のフォントの既定と違うサブウィンドウ (ANGBAND_X11_DEFAULT_FONT_<番号> で別のフォントを指定したもの) なら true
 * @details そのようなターミナルは、指定が無ければ共通のフォントを使わず、自分の既定のフォントを使う
 */
bool has_own_default_font(int term_index)
{
    return (term_index == 0) || (default_font(term_index) != default_common_font());
}

/*!
 * @brief ウィンドウの、書式が 32 のプロパティを読む
 * @param win ウィンドウ
 * @param name プロパティの名前
 * @param type プロパティの型 (XA_CARDINAL・XA_ATOM など)
 * @param max_count 読む値の数の上限
 * @return 値の並び。プロパティが無い、型か書式が違うときは tl::nullopt
 */
tl::optional<std::vector<int64_t>> get_long_property(Window win, const char *name, Atom type, int max_count)
{
    const auto atom = XInternAtom(DPY, name, True);
    if (atom == None) {
        return tl::nullopt;
    }

    Atom actual_type;
    int format;
    unsigned long count;
    unsigned long remaining;
    unsigned char *prop = nullptr;
    if ((XGetWindowProperty(DPY, win, atom, 0, static_cast<long>(max_count), False, type, &actual_type, &format, &count, &remaining, &prop) != Success) || (prop == nullptr)) {
        return tl::nullopt;
    }

    const auto free_prop = util::make_finalizer([prop] { XFree(prop); });
    if ((actual_type != type) || (format != 32)) {
        return tl::nullopt;
    }

    // 書式が 32 の値は long の配列で返る。符号拡張を残すため、64bit の符号付きで持つ
    const auto *values = reinterpret_cast<const long *>(prop);
    std::vector<int64_t> result;
    result.reserve(static_cast<size_t>(count));
    for (size_t index = 0; index < static_cast<size_t>(count); ++index) {
        result.push_back(static_cast<int64_t>(values[index]));
    }
    return result;
}

/*!
 * @brief ウィンドウの枠の幅のうち、左と上の分を求める
 * @param win ウィンドウ
 * @return 左と上の枠の幅 (画素)。ウィンドウマネージャが _NET_FRAME_EXTENTS を設定していなければ tl::nullopt
 */
tl::optional<std::pair<int, int>> get_frame_extents(Window win)
{
    // 並びは左・右・上・下
    const auto extents = get_long_property(win, "_NET_FRAME_EXTENTS", XA_CARDINAL, 4);
    if (!extents || (extents->size() != 4)) {
        return tl::nullopt;
    }

    return std::make_pair(static_cast<int>((*extents)[0]), static_cast<int>((*extents)[2]));
}

/*!
 * @brief ウィンドウを含む最も外側のウィンドウ (ルートウィンドウの子) を求める
 * @param win ウィンドウ
 * @return ウィンドウマネージャが付けた枠のウィンドウ。枠が無ければ win。求められなければ tl::nullopt
 */
tl::optional<Window> find_top_level_window(Window win)
{
    while (true) {
        Window root;
        Window parent;
        Window *children = nullptr;
        unsigned int count;
        if (!XQueryTree(DPY, win, &root, &parent, &children, &count)) {
            return tl::nullopt;
        }

        if (children != nullptr) {
            XFree(children);
        }

        if ((parent == root) || (parent == None)) {
            return win;
        }

        win = parent;
    }
}

/*!
 * @brief ウィンドウの枠の左上の位置を求める
 * @param win ウィンドウ
 * @return 画面の上の位置 (画素)。求められなければ tl::nullopt
 * @details ウィンドウマネージャが枠を付けると、ConfigureNotify の位置は枠から見た位置になるので、画面から見た位置に直し、枠の分を引く。
 * 枠の幅 (_NET_FRAME_EXTENTS) が分からないときは、枠のウィンドウ (ルートウィンドウの子) の、境界線を含めた外側の位置を使う。
 * 起動時にこの位置を USPosition で渡すと、ウィンドウマネージャは枠の左上をこの位置に置く (ICCCM の NorthWestGravity)
 */
tl::optional<std::pair<int, int>> get_frame_position(Window win)
{
    int x;
    int y;
    Window child;
    if (const auto extents = get_frame_extents(win)) {
        if (!XTranslateCoordinates(DPY, win, Metadpy->root, 0, 0, &x, &y, &child)) {
            return tl::nullopt;
        }

        return std::make_pair(x - extents->first, y - extents->second);
    }

    // 枠のウィンドウの境界線の外側の左上を使う。境界線の内側 (XTranslateCoordinates の原点) だと、起動のたびに境界線の幅だけずれていく
    const auto top_level = find_top_level_window(win);
    Window root;
    unsigned int width;
    unsigned int height;
    unsigned int border_width;
    unsigned int depth;
    if (!top_level || !XGetGeometry(DPY, *top_level, &root, &x, &y, &width, &height, &border_width, &depth)) {
        return tl::nullopt;
    }

    return std::make_pair(x, y);
}

/*!
 * @brief ウィンドウが最大化・全画面表示・最小化・シェードされているかを調べる
 * @param win ウィンドウ
 * @return ウィンドウマネージャが _NET_WM_STATE に最大化 (縦か横)・全画面表示・最小化 (HIDDEN)・シェードを設定していれば true。
 * これらの大きさや位置は、ウィンドウマネージャが一時的に決めたものである
 */
bool has_temporary_geometry(Window win)
{
    const auto states = get_long_property(win, "_NET_WM_STATE", XA_ATOM, 64);
    if (!states) {
        return false;
    }

    const std::array<Atom, 5> temporary_states{
        XInternAtom(DPY, "_NET_WM_STATE_MAXIMIZED_VERT", True),
        XInternAtom(DPY, "_NET_WM_STATE_MAXIMIZED_HORZ", True),
        XInternAtom(DPY, "_NET_WM_STATE_FULLSCREEN", True),
        XInternAtom(DPY, "_NET_WM_STATE_HIDDEN", True),
        XInternAtom(DPY, "_NET_WM_STATE_SHADED", True),
    };
    return std::ranges::any_of(*states, [&temporary_states](int64_t state) {
        return (static_cast<Atom>(state) != None) && std::ranges::contains(temporary_states, static_cast<Atom>(state));
    });
}

/*!
 * @brief 今の画面 (ルートウィンドウ) の大きさを求める
 * @return 幅と高さ (画素)
 * @details WidthOfScreen・HeightOfScreen は接続したときの値のままで、起動後に xrandr などで画面を広げても変わらないので、ルートウィンドウに問い合わせる
 */
std::pair<int, int> get_screen_size()
{
    Window root;
    int x;
    int y;
    unsigned int width;
    unsigned int height;
    unsigned int border_width;
    unsigned int depth;
    if (!XGetGeometry(DPY, Metadpy->root, &root, &x, &y, &width, &height, &border_width, &depth)) {
        return { WidthOfScreen(Metadpy->screen), HeightOfScreen(Metadpy->screen) };
    }

    return { static_cast<int>(width), static_cast<int>(height) };
}

/*!
 * @brief ウィンドウの中身に使える画面の大きさを求める
 * @param win ウィンドウ
 * @return 今のデスクトップの作業領域 (_NET_WORKAREA。無ければ画面全体) から、ウィンドウの枠 (_NET_FRAME_EXTENTS) の幅を除いた大きさ
 * @details パネルやタイトルバーの分を除き、ウィンドウマネージャがウィンドウを収める大きさにする
 */
std::pair<int, int> get_usable_screen_size(Window win)
{
    auto [width, height] = get_screen_size();
    const auto desktop = get_long_property(Metadpy->root, "_NET_CURRENT_DESKTOP", XA_CARDINAL, 1);
    const auto index = (desktop && !desktop->empty()) ? static_cast<size_t>((*desktop)[0]) : size_t{ 0 };
    // 並びはデスクトップごとに x・y・幅・高さ
    const auto workarea = get_long_property(Metadpy->root, "_NET_WORKAREA", XA_CARDINAL, static_cast<int>((index + 1) * 4));
    if (workarea && (workarea->size() >= (index + 1) * 4)) {
        width = static_cast<int>((*workarea)[index * 4 + 2]);
        height = static_cast<int>((*workarea)[index * 4 + 3]);
    }

    // 並びは左・右・上・下
    const auto extents = get_long_property(win, "_NET_FRAME_EXTENTS", XA_CARDINAL, 4);
    if (extents && (extents->size() == 4)) {
        width -= static_cast<int>((*extents)[0] + (*extents)[1]);
        height -= static_cast<int>((*extents)[2] + (*extents)[3]);
    }

    return std::make_pair(width, height);
}

/*!
 * @brief ウィンドウの枠の左上の位置を、画面の中にあるときだけ求める
 * @param td ターミナルのデータ
 * @return 枠の左上の位置。画面の左や上へ一部がはみ出した位置は画面の端にする (設定ファイルでは扱わないため)。
 * 位置を求められないとき、またはウィンドウ全体が画面の外 (ほかの仮想デスクトップのページなど) にあるときは tl::nullopt
 */
tl::optional<std::pair<int, int>> get_onscreen_frame_position(const term_data &td)
{
    const auto position = get_frame_position(td.win->win);
    if (!position) {
        return tl::nullopt;
    }

    const auto [x, y] = *position;
    const auto [screen_width, screen_height] = get_screen_size();
    const auto is_outside = (x >= screen_width) || (y >= screen_height) || (x + td.win->w <= 0) || (y + td.win->h <= 0);
    if (is_outside) {
        return tl::nullopt;
    }

    return std::make_pair(std::max(x, 0), std::max(y, 0));
}

/*!
 * @brief フォントの名前を設定の欄に書き戻す
 * @param saved_font 書き戻す先の欄
 * @param name 今のフォントの名前
 * @param default_name 既定のフォントの名前
 * @details 既定のフォントは書かない。日本語版と英語版はユーザーディレクトリを共有するので、片方の既定のフォントをもう片方で使わないようにする。
 * 設定ファイルは UTF-8 なので、UTF-8 でない名前 (ほかのロケールの環境変数で指定したものなど) は書かずに前の値を残す。
 */
void write_back_font_name(tl::optional<std::string> &saved_font, const std::string &name, const std::string &default_name)
{
    if (name == default_name) {
        saved_font = tl::nullopt;
    } else if (is_utf8_str(name)) {
        saved_font = name;
    }
}

/*!
 * @brief 開いているターミナルの今のフォントを、そのターミナルの設定の今の種類のフォントに書き戻す
 * @param td ターミナルのデータ
 * @param i ターミナルの番号
 * @param term 書き戻す先の設定
 */
void write_back_font(const term_data &td, int i, X11TermSettings &term)
{
    // 設定ファイルのフォントを一時的に開けなかった (フォントのディレクトリがまだ無いなど) ときは、次の起動のために前の値を残す
    if (td.keeps_saved_font) {
        return;
    }

    // 共通のフォントを使うターミナルは、使わなくしたときのために、個別のフォントの欄を残す
    term.use_common_font = td.uses_common_font;
    if (td.uses_common_font) {
        return;
    }

    write_back_font_name(font_slot(term, use_xft_runtime), td.fnt->name, default_font(i));
}

/*!
 * @brief 今の共通のフォントを、設定の今の種類の共通のフォントに書き戻す
 * @param settings 書き戻す先の設定
 * @details ターミナルのフォントと同じく、既定のフォントと UTF-8 でない名前は書かず、開けなかった設定ファイルのフォントは残す
 */
void write_back_common_font(X11Settings &settings)
{
    if (common_font.keeps_saved_font) {
        return;
    }

    write_back_font_name(font_slot(settings.common_font, use_xft_runtime), common_font.name, default_common_font());
}

/*!
 * @brief 開いているターミナルの今の状態を、そのターミナルの設定に書き戻す
 * @param td ターミナルのデータ
 * @param i ターミナルの番号
 * @param term 書き戻す先の設定
 */
void write_back_term(const term_data &td, int i, X11TermSettings &term)
{
    write_back_font(td, i, term);

    // 最大化・全画面表示・最小化・シェードの大きさと位置を普通の値として残すと、次の起動で元の大きさや位置に戻せなくなるので、読んだときの値を残す
    if (has_temporary_geometry(td.win->win)) {
        return;
    }

    // ウィンドウマネージャによっては大きさのヒントの上限を超えて広げられるので、読める範囲に収める
    const auto max_length = X11SettingsFile::max_term_length(i == 0);
    term.cols = std::min<int>(td.t.wid, max_length);
    term.rows = std::min<int>(td.t.hgt, max_length);
    term.inner_border_x = td.win->ox;
    term.inner_border_y = td.win->oy;
    // 位置を求められないとき、またはウィンドウ全体が画面の外にあるときは、読んだときの位置を残す
    if (const auto position = get_onscreen_frame_position(td); position) {
        term.x = position->first;
        term.y = position->second;
    }
}

/*!
 * @brief 起動引数のタイルの種類を、設定ファイルのタイルの種類にする
 * @param mode タイルの種類 (GRAPHICS_*)
 * @return 設定ファイルのタイルの種類。知らない種類は文字で描くものとする
 */
X11Graphics x11_graphics(uint8_t mode)
{
    switch (mode) {
    case GRAPHICS_ORIGINAL:
        return X11Graphics::ORIGINAL;
    case GRAPHICS_ADAM_BOLT:
        return X11Graphics::ADAM_BOLT;
    case GRAPHICS_ORIGINAL_TERRAIN:
        return X11Graphics::ORIGINAL_TERRAIN;
    default:
        return X11Graphics::NONE;
    }
}

/*!
 * @brief 設定ファイルのタイルの種類を、起動引数のタイルの種類にする
 * @param graphics 設定ファイルのタイルの種類
 * @return タイルの種類 (GRAPHICS_*)
 */
uint8_t graphics_mode(X11Graphics graphics)
{
    switch (graphics) {
    case X11Graphics::ORIGINAL:
        return GRAPHICS_ORIGINAL;
    case X11Graphics::ADAM_BOLT:
        return GRAPHICS_ADAM_BOLT;
    case X11Graphics::ORIGINAL_TERRAIN:
        return GRAPHICS_ORIGINAL_TERRAIN;
    case X11Graphics::NONE:
        return GRAPHICS_NONE;
    }

    return GRAPHICS_NONE;
}

/*!
 * @brief 本体の起動引数で求めたタイル・効果音・BGM を、X11 版のコマンドラインの設定に加える
 * @param settings X11 版のコマンドラインの設定
 * @details 本体の -g・-v・-b は、X11 版の -a などと同じく設定ファイルより優先する。どれも有効にする指定だけなので、指定が無ければ設定ファイルに従う
 */
void add_main_command_line_settings(X11Settings &settings)
{
    if (!settings.graphics && (arg_graphics != GRAPHICS_NONE)) {
        settings.graphics = x11_graphics(arg_graphics);
    }

    if (arg_sound) {
        settings.sound = true;
    }

    if (arg_music) {
        settings.music = true;
    }
}

/*!
 * @brief 重ねた設定のタイル・効果音・BGM を、起動引数の値にする
 * @param settings 重ねた設定
 * @details タイルの画像を読めないときも求めた値のまま残し、終了時に設定ファイルの値を書き換えない
 */
void apply_graphics_and_sound(const X11Settings &settings)
{
    arg_graphics = graphics_mode(settings.graphics.value_or(X11Graphics::NONE));
    arg_bigtile = use_bigtile = settings.bigtile.value_or(false);
    original_tiles::double_map_size = settings.double_map_size.value_or(false);
    arg_sound = settings.sound.value_or(false);
    arg_music = settings.music.value_or(false);
}

/*!
 * @brief 今のウィンドウの状態を書き戻した設定を作る
 * @param settings 書き戻す元の設定 (起動時に読んだ設定)
 * @return 表示しているターミナルのフォント・大きさ・位置などとターミナルごとの表示の有無、フォントの種類、
 * タイル・効果音・BGM を上書きした設定。
 * 隠しているターミナルは、フォントを除き、隠したときに書き戻した値 (起動時から隠しているものは読んだときの値) を残す
 */
X11Settings collect_settings(X11Settings settings)
{
    // ターミナルの数は、表示の有無を読まない以前の版でも、表示していた最後のサブウィンドウまで開くように書く
    int term_count = 0;
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        const auto &td = data[i];
        if (!td.win || !td.fnt) {
            continue;
        }

        settings.terms[i].visible = td.visible;
        if (!td.visible) {
            // 隠しているウィンドウの大きさと位置は、隠したときに書き戻してある (起動時から隠しているものは読んだときのまま)。
            // フォントは隠している間もメニューで変えられるので書き戻す
            write_back_font(td, i, settings.terms[i]);
            continue;
        }

        term_count = i + 1;
        write_back_term(td, i, settings.terms[i]);
    }

    settings.term_count = term_count;
    write_back_common_font(settings);
    settings.graphics = x11_graphics(arg_graphics);
    settings.bigtile = arg_bigtile;
    settings.double_map_size = original_tiles::double_map_size;
    settings.sound = arg_sound;
    settings.music = arg_music;
    // TrueType フォントを使えないビルドは、使えるビルドとユーザーディレクトリを共有したときに種類を書き換えないよう、読んだ値を残す
#ifdef USE_XFT
    if (saves_font_type) {
        settings.use_truetype = use_xft_runtime;
    }
#endif
    return settings;
}

/*!
 * @brief 設定ファイルを書く
 * @param settings 設定
 * @return 書けたら true。書けなければ標準エラー出力に知らせる
 */
bool write_settings_file(const X11Settings &settings)
{
    const auto path = settings_file_path();
    if (!X11SettingsFile::save(path, settings)) {
        fmt::println(stderr, "Cannot save the X11 settings file '{}'", path.string());
        return false;
    }

    return true;
}

/*!
 * @brief 終了するときに、今のウィンドウの状態を設定ファイルに書き戻す
 * @details 設定ファイルを読めなかったときは、手で編集した中身を消さないよう書き戻さない
 */
void save_settings()
{
    // 異常終了 (緊急セーブ) では、X の応答を待つ問い合わせをしない
    if (!settings_to_save || AngbandSystem::get_instance().is_panic_save_executed()) {
        return;
    }

    auto settings = collect_settings(std::move(*settings_to_save));
    settings_to_save = tl::nullopt;
    write_settings_file(settings);
}

/*!
 * @brief 設定のメニューで、今のウィンドウの状態を設定ファイルに書き戻す
 * @return 書いたら空、書かなかったらその理由
 * @details 書いた設定を、終了時に書き戻す元にもする
 */
tl::expected<void, std::string> save_settings_now()
{
    if (!settings_to_save) {
        return tl::make_unexpected(_("起動時に設定ファイルを読めなかったので、保存しません", "The settings file was not read at startup, so it is not saved"));
    }

    auto settings = collect_settings(*settings_to_save);
    if (!write_settings_file(settings)) {
        return tl::make_unexpected(_("設定ファイルに書けません", "Cannot write the settings file"));
    }

    settings_to_save = std::move(settings);
    return {};
}

/*!
 * @brief ウィンドウの今のヒント (WM_NORMAL_HINTS) を読み、一部を書き換えて設定し直す
 * @param win ウィンドウ
 * @param modify ヒントを書き換える処理。書き換えない欄は今の値のまま残る
 */
template <typename Modify>
void update_normal_hints(Window win, Modify &&modify)
{
    auto *const hints = XAllocSizeHints();
    if (hints == nullptr) {
        quit("XAllocSizeHints failed");
    }

    long supplied;
    XGetWMNormalHints(Metadpy->dpy, win, hints, &supplied);
    modify(*hints);
    XSetWMNormalHints(Metadpy->dpy, win, hints);
    XFree(hints);
}

/*!
 * @brief ウィンドウの大きさのヒント (最小と最大の大きさ、大きさを変える単位) を、フォントの大きさに合わせる
 * @param td ターミナルのデータ
 * @details 位置などのほかのヒントは残す
 */
void set_size_hints(const term_data &td)
{
    const auto is_main = &td == &data[0];
    const auto border_x = td.win->ox * 2;
    const auto border_y = td.win->oy * 2;
    const auto min_cols = is_main ? MAIN_TERM_MIN_COLS : 1;
    const auto min_rows = is_main ? MAIN_TERM_MIN_ROWS : 1;
    const auto max_length = X11SettingsFile::max_term_length(is_main);
    update_normal_hints(td.win->win, [&](XSizeHints &hints) {
        hints.flags |= PMinSize | PMaxSize | PResizeInc | PBaseSize;
        hints.min_width = min_cols * td.fnt->wid + border_x;
        hints.min_height = min_rows * td.fnt->hgt + border_y;
        hints.max_width = max_length * td.fnt->wid + border_x;
        hints.max_height = max_length * td.fnt->hgt + border_y;
        hints.width_inc = td.fnt->wid;
        hints.height_inc = td.fnt->hgt;
        hints.base_width = border_x;
        hints.base_height = border_y;
    });
}

/*!
 * @brief ウィンドウの位置を、利用者の指定 (USPosition) としてウィンドウマネージャに渡す
 * @param td ターミナルのデータ
 * @param position 枠の左上の位置。tl::nullopt なら位置の指定を外す
 * @details 位置を利用者の指定として渡すと、ウィンドウマネージャが自動で配置せずに、その位置に置く。ほかのヒントは残す
 */
void set_position_hint(const term_data &td, const tl::optional<std::pair<int, int>> &position)
{
    update_normal_hints(td.win->win, [&position](XSizeHints &hints) {
        if (position) {
            hints.flags |= USPosition;
            std::tie(hints.x, hints.y) = *position;
        } else {
            hints.flags &= ~USPosition;
        }
    });
}

/*!
 * @brief サブウィンドウの、最大化などの一時的な状態でない位置と大きさを覚える
 * @param td ターミナルのデータ
 * @details 表示していて一時的な状態でないときだけ覚える。位置は、画面の中にあるときだけ覚える
 */
void remember_normal_geometry(term_data &td)
{
    if (!td.visible || has_temporary_geometry(td.win->win)) {
        return;
    }

    td.normal_size = std::make_pair(td.t.wid, td.t.hgt);
    if (const auto position = get_onscreen_frame_position(td); position) {
        td.restore_position = position;
    }
}

/*!
 * @brief ウィンドウを取り下げ、入力を受けていたならメインのウィンドウに移す
 * @param win 取り下げるウィンドウ
 * @details 入力を受けていたウィンドウを取り下げると、ウィンドウマネージャによってはどのウィンドウも入力を受けなくなるので、メインのウィンドウに移す
 */
void withdraw_window(Window win)
{
    Window focus;
    int revert_to;
    XGetInputFocus(Metadpy->dpy, &focus, &revert_to);
    XWithdrawWindow(Metadpy->dpy, win, XScreenNumberOfScreen(Metadpy->screen));
    if ((focus == win) && data[0].win->mapped) {
        is_moving_focus = true;
        XSetInputFocus(Metadpy->dpy, data[0].win->win, RevertToParent, CurrentTime);
        XSync(Metadpy->dpy, False);
        is_moving_focus = false;
    }
}

/*!
 * @brief サブウィンドウを隠す
 * @param i ターミナルの番号 (1 以上)
 * @details ターミナルは残し、ウィンドウを取り下げる (XWithdrawWindow)。描画は UnmapNotify で止まる。
 * 取り下げると枠の位置や大きさを問い合わせられなくなるので、隠す前に設定ファイルへ書き戻し、出し直すための位置と大きさを覚える
 */
void hide_subwindow(int i)
{
    auto &td = data[i];
    if (!td.visible) {
        return;
    }

    if (settings_to_save) {
        write_back_term(td, i, settings_to_save->terms[i]);
    }

    // ウィンドウマネージャによっては、取り下げても最大化などの大きさのまま残すので、出し直すときは一時的でない最後の位置と大きさに戻す
    remember_normal_geometry(td);
    td.visible = false;
    forget_shown_subwindow(td.win->win);
    withdraw_window(td.win->win);
}

/*!
 * @brief サブウィンドウを出す
 * @param i ターミナルの番号 (1 以上)
 * @details 取り下げたウィンドウはウィンドウマネージャが新しく置き直すので、覚えておいた位置を利用者の指定 (USPosition) として渡してから出す。
 * 大きさも、最大化などの一時的でない最後の大きさに戻してから出す。覚えておいた位置が今の画面の外なら、置き場所はウィンドウマネージャに任せる
 */
void show_subwindow(int i)
{
    auto &td = data[i];
    if (td.visible) {
        return;
    }

    const auto [cols, rows] = td.normal_size;
    XResizeWindow(Metadpy->dpy, td.win->win, cols * td.fnt->wid + td.win->ox * 2, rows * td.fnt->hgt + td.win->oy * 2);

    // 隠している間に画面が小さくなると、覚えておいた位置が画面の外になる。起動時の設定ファイルの位置と同じく、左上が画面の外なら位置を指定しない
    if (td.restore_position) {
        const auto [x, y] = *td.restore_position;
        const auto [screen_width, screen_height] = get_screen_size();
        if ((x >= screen_width) || (y >= screen_height)) {
            td.restore_position = tl::nullopt;
        }
    }

    // 前に出したときの USPosition が残っていると古い位置に置かれるので、位置を指定しないときは外す
    set_position_hint(td, td.restore_position);

    if (td.restore_position) {
        const auto [x, y] = *td.restore_position;
        XMoveWindow(Metadpy->dpy, td.win->win, x, y);
    }

    td.visible = true;
    XMapRaised(Metadpy->dpy, td.win->win);
}

/*!
 * @brief サブウィンドウの表示を切り替える
 * @param i ターミナルの番号 (1 以上)
 * @details MapNotify・UnmapNotify が届く前に続けて押されても交互に切り替わるよう、表示の有無だけで決める
 */
void toggle_subwindow(int i)
{
    if (data[i].visible) {
        hide_subwindow(i);
        return;
    }

    show_subwindow(i);
}

//! 文字の大きさに拡大して使うタイルの画像 (8x8・16x16) のファイル。フォントを替えたときに読み直す
struct TileImageFile {
    std::string path; //!< 画像のファイル
    int tile_width = 0; //!< 画像の 1 つのタイルの幅 (画素)
    int tile_height = 0; //!< 画像の 1 つのタイルの高さ (画素)
};

TileImageFile tile_image_file;

//! 読み込んで描くのに使っているタイルの種類。画面の書き出しの間に use_graphics を下ろしても変わらない
X11Graphics loaded_graphics = X11Graphics::NONE;

//! フォントの大きさに合わせて作り直した、タイルの画像
struct ResizedTiles {
    XImage *tiles = nullptr; //!< 8x8・16x16 のタイルを、セルの大きさに拡大した画像
    XImage *original32_canvas = nullptr; //!< Original32 のタイルの作業用の画像
};

/*!
 * @brief ターミナルが X サーバに置いたタイルの画像を片付ける
 * @param td ターミナルのデータ
 */
void free_tiles(term_data &td)
{
    if (td.tiles != None) {
        XFreeGC(Metadpy->dpy, td.tiles_mask_gc);
        XFreePixmap(Metadpy->dpy, td.tiles);
        td.tiles = None;
    }

    for (const auto &[key, tile] : td.original32_tiles) {
        if (tile.mask_gc != nullptr) {
            XFreeGC(Metadpy->dpy, tile.mask_gc);
        }
        XFreePixmap(Metadpy->dpy, tile.pixmap);
    }

    td.original32_tiles.clear();
}

/*!
 * @brief BMP のタイルの画像を読む
 * @return 読んだ画像。呼び出し側が XDestroyImage で片付ける。BMP のタイルを使っていないとき、読めないときは nullptr
 * @details ターミナルごとの拡大・縮小の元になる。ターミナルの数だけ読み直さないよう、呼び出し側で一度だけ読む
 */
XImage *read_tile_bmp()
{
    if (!use_graphics) {
        return nullptr;
    }

#ifdef HAVE_LIBPNG
    if (ANGBAND_GRAF == "original32") {
        return nullptr;
    }
#endif

    return ReadBMP(Metadpy->dpy, tile_image_file.path.data());
}

/*!
 * @brief 使わなかったタイルの画像を片付ける
 * @param resized 作ったタイルの画像
 */
void discard_resized_tiles(const ResizedTiles &resized)
{
    if (resized.tiles != nullptr) {
        XDestroyImage(resized.tiles);
    }

    if (resized.original32_canvas != nullptr) {
        XDestroyImage(resized.original32_canvas);
    }
}

/*!
 * @brief フォントの大きさに合わせたタイルの画像を作る
 * @param fnt 新しいフォント
 * @param tiles_raw read_tile_bmp() で読んだ BMP のタイルの画像。BMP のタイルを使わないときは nullptr
 * @return 作った画像。タイルを使っていないときは空。作れないときは tl::nullopt
 */
tl::optional<ResizedTiles> create_tiles_for_font(const infofnt &fnt, XImage *tiles_raw)
{
    if (!use_graphics) {
        return ResizedTiles{};
    }

#ifdef HAVE_LIBPNG
    if (ANGBAND_GRAF == "original32") {
        // 拡大した地図のタイル (4 セル × 2 行) まで描ける大きさにする
        auto *const canvas = create_original32_canvas(Metadpy->dpy, fnt.wid * 4, fnt.hgt * 2);
        if (canvas == nullptr) {
            return tl::nullopt;
        }

        return ResizedTiles{ .original32_canvas = canvas };
    }
#endif

    if (tiles_raw == nullptr) {
        return tl::nullopt;
    }

    auto *const tiles = ResizeImage(Metadpy->dpy, tiles_raw, tile_image_file.tile_width, tile_image_file.tile_height, fnt.twid, fnt.hgt);
    if (tiles == nullptr) {
        return tl::nullopt;
    }

    return ResizedTiles{ .tiles = tiles };
}

/*!
 * @brief ターミナルのタイルの画像を、フォントの大きさに合わせて作り直したものに替える
 * @param td ターミナルのデータ。新しいフォントにしておく
 * @param resized 作り直した画像。この関数が片付ける
 */
void replace_tiles(term_data &td, const ResizedTiles &resized)
{
    if (resized.tiles != nullptr) {
        free_tiles(td);
        upload_tiles(td, resized.tiles);
        XDestroyImage(resized.tiles);
    }

    if (resized.original32_canvas != nullptr) {
        free_tiles(td);
        XDestroyImage(td.original32_canvas);
        td.original32_canvas = resized.original32_canvas;
    }
}

/*!
 * @brief フォントを替えたターミナルのウィンドウを、列数と行数を保つ大きさにして描き直す
 * @param td ターミナルのデータ
 * @details 最大化などで大きさを変えられないときは、今の大きさに収まる列数と行数にする
 */
void refit_window(term_data &td)
{
    term_activate(&td.t);
    Infowin_set(td.win.get());
    Infofnt_set(td.fnt.get());
    const auto width = td.t.wid * td.fnt->wid + Infowin->ox * 2;
    const auto height = td.t.hgt * td.fnt->hgt + Infowin->oy * 2;
    if (has_temporary_geometry(td.win->win)) {
        fit_term_to_window(td);
    } else {
        Infowin_resize(width, height);
    }

    // 古いフォントで描いた内容を残さないよう、オフスクリーンを作り直して全体を描き直す
    XFreePixmap(Metadpy->dpy, Infowin->drawable);
    Infowin->drawable = None;
    Infowin_create_buffer(std::max<int>(width, Infowin->w), std::max<int>(height, Infowin->h));
    Infowin_mark_dirty(0, 0, Infowin->buffer_w, Infowin->buffer_h);
    term_redraw();
}

/*!
 * @brief フォントを開く
 * @param name フォントの名前
 * @return 開いたフォント。開けないときは理由を標準エラーに出し、空を返す
 */
std::unique_ptr<infofnt> open_infofnt(std::string_view name)
{
    auto fnt = std::make_unique<infofnt>();
    auto *const current_font = Infofnt;
    Infofnt_set(fnt.get());
    const auto opened = Infofnt_init_data(name);
    Infofnt_set(current_font);
    if (!opened) {
        fmt::println(stderr, "{}", opened.error());
        Infofnt_close(*fnt);
        return nullptr;
    }

    return fnt;
}

/*!
 * @brief メインのウィンドウの最小の大きさが、そのフォントで収まるかを調べる
 * @param td メインのウィンドウのターミナルのデータ
 * @param fnt 新しいフォント
 * @return 最小の列数と行数 (MAIN_TERM_MIN_COLS×MAIN_TERM_MIN_ROWS) のウィンドウが収まるなら true。
 * 最大化などで大きさを変えられないときは今のウィンドウに、それ以外は画面の作業領域から枠を除いた大きさに収まるかを見る。
 * 最小の大きさが今のフォントより大きくならないときも true
 * @details ウィンドウを画面に収めるウィンドウマネージャは、最小の大きさより縮める。
 * 縮められたウィンドウは fit_term_to_window() が最小の大きさへ戻すので、その大きさの変更が繰り返される。
 * 最大化したウィンドウは大きさを変えられないので、収まらない行と列が見えなくなる。
 * 設定ファイルのフォントや作業領域の縮小で、今のフォントがすでに収まらないこともある。
 * そのときも小さくできるよう、最小の大きさが広がらない変更は収まるかを見ずに許す
 */
bool fits_main_minimum(const term_data &td, const infofnt &fnt)
{
    const auto [area_width, area_height] = has_temporary_geometry(td.win->win) ? std::pair<int, int>{ td.win->w, td.win->h } : get_usable_screen_size(td.win->win);
    const auto width = MAIN_TERM_MIN_COLS * fnt.wid + td.win->ox * 2;
    const auto height = MAIN_TERM_MIN_ROWS * fnt.hgt + td.win->oy * 2;
    const auto current_width = MAIN_TERM_MIN_COLS * td.fnt->wid + td.win->ox * 2;
    const auto current_height = MAIN_TERM_MIN_ROWS * td.fnt->hgt + td.win->oy * 2;
    if ((width <= current_width) && (height <= current_height)) {
        return true;
    }

    return (width <= area_width) && (height <= area_height);
}

/*!
 * @brief ターミナルのフォントを替える
 * @param td ターミナルのデータ
 * @param name 新しいフォントの名前
 * @return 替えたら true。フォントを開けないとき、メインのウィンドウの最小の大きさが収まらないとき、
 * フォントの大きさのタイルを作れないときは、何も変えずに false
 * @details 替えたフォントは終了時に設定ファイルへ書く
 */
/*!
 * @brief 替える前に開いたフォントと、その大きさのタイルの画像
 * @details 替えずに捨てるときは discard_prepared_font() で片付ける
 */
struct PreparedFont {
    std::unique_ptr<infofnt> fnt; //!< 開いたフォント
    ResizedTiles tiles; //!< フォントの大きさに合わせたタイルの画像
};

/*!
 * @brief 使わなかったフォントとタイルの画像を片付ける
 * @param prepared 開いたフォントとタイルの画像
 */
void discard_prepared_font(PreparedFont &prepared)
{
    Infofnt_close(*prepared.fnt);
    discard_resized_tiles(prepared.tiles);
}

/*!
 * @brief フォントを開き、その大きさのタイルの画像を作る
 * @param name フォントの名前
 * @return 開いたフォントとタイルの画像。フォントを開けないとき、タイルを作れないときは tl::nullopt
 */
tl::optional<PreparedFont> prepare_font(std::string_view name)
{
    auto fnt = open_infofnt(name);
    if (!fnt) {
        return tl::nullopt;
    }

    auto *const tiles_raw = read_tile_bmp();
    auto resized = create_tiles_for_font(*fnt, tiles_raw);
    if (tiles_raw != nullptr) {
        XDestroyImage(tiles_raw);
    }

    if (!resized) {
        fmt::println(stderr, "Cannot prepare the tiles for the font \"{}\".", name);
        Infofnt_close(*fnt);
        return tl::nullopt;
    }

    return PreparedFont{ .fnt = std::move(fnt), .tiles = *resized };
}

/*!
 * @brief 開いたフォントにターミナルを替え、ウィンドウの大きさを合わせる
 * @param td ターミナルのデータ
 * @param prepared 開いたフォントとタイルの画像。この関数が td へ移す
 * @details フォントを替えたので、起動時に開けなかった設定ファイルのフォントや共通のフォントを待つ印は下ろす
 */
void replace_font(term_data &td, PreparedFont &&prepared)
{
    Infofnt_close(*td.fnt);
    td.fnt = std::move(prepared.fnt);
    td.keeps_saved_font = false;
    td.awaits_common_font = false;
    replace_tiles(td, prepared.tiles);
    set_size_hints(td);
    refit_window(td);
}

#ifdef USE_XFT
/*!
 * @brief ウィンドウの TrueType フォントの描画の準備を、今のフォントの種類に合わせて作る・片付ける
 * @param iwin ウィンドウ
 */
void update_xft_draw(infowin &iwin)
{
    if (use_xft_runtime && !iwin.draw) {
        iwin.draw = XftDrawCreate(Metadpy->dpy, iwin.drawable, DefaultVisualOfScreen(Metadpy->screen), Metadpy->cmap);
    } else if (!use_xft_runtime && iwin.draw) {
        XftDrawDestroy(iwin.draw);
        iwin.draw = nullptr;
    }
}
#endif

/*!
 * @brief いくつかのターミナルのフォントを、まとめて替える
 * @param names ターミナルごとの新しいフォントの名前。替えないターミナルは tl::nullopt
 * @param checks_main_minimum メインのウィンドウの最小の大きさが収まるかを見るか
 * @return 替えたら true。1 つでもフォントを開けない、タイルを作れない、収まらないときは、どれも替えずに false
 */
bool replace_fonts(const std::array<tl::optional<std::string>, MAX_TERM_DATA> &names, bool checks_main_minimum)
{
    std::array<tl::optional<PreparedFont>, MAX_TERM_DATA> prepared{};
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        if (!names[i] || !data[i].fnt) {
            continue;
        }

        prepared[i] = prepare_font(*names[i]);
        const auto fits = prepared[i] && (!checks_main_minimum || (i != 0) || fits_main_minimum(data[0], *prepared[i]->fnt));
        if (fits) {
            continue;
        }

        for (auto &opened : prepared) {
            if (opened) {
                discard_prepared_font(*opened);
            }
        }

        return false;
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        if (prepared[i]) {
#ifdef USE_XFT
            update_xft_draw(*data[i].win);
#endif
            replace_font(data[i], std::move(*prepared[i]));
        }
    }

    return true;
}

/*!
 * @brief ターミナルのフォントを替える
 * @param td ターミナルのデータ
 * @param name 新しいフォントの名前
 * @return 替えたら true。フォントを開けないとき、メインのウィンドウの最小の大きさが収まらないとき、
 * フォントの大きさのタイルを作れないときは、何も変えずに false
 * @details 替えたフォントは終了時に設定ファイルへ書く
 */
bool apply_font(term_data &td, std::string_view name)
{
    std::array<tl::optional<std::string>, MAX_TERM_DATA> names{};
    names[std::distance(std::begin(data), &td)] = std::string(name);
    return replace_fonts(names, true);
}

/*!
 * @brief 共通のフォントを替え、共通のフォントを使うすべてのターミナルに使う
 * @param name 新しいフォントの名前
 * @return 替えたら true。どれかのターミナルで替えられないときは、どれも替えずに false
 * @details 起動時に共通のフォントを開けず代わりのフォントにしていた隠すウィンドウも、新しい共通のフォントにする
 */
bool apply_common_font(std::string_view name)
{
    std::array<tl::optional<std::string>, MAX_TERM_DATA> names{};
    std::array<bool, MAX_TERM_DATA> awaits_common_fonts{};
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        awaits_common_fonts[i] = data[i].awaits_common_font;
        if (data[i].uses_common_font || awaits_common_fonts[i]) {
            names[i] = std::string(name);
        }
    }

    // 共通のフォントを使うターミナルが無いときも、開けないフォントにはしない
    const auto is_used = std::ranges::any_of(names, [](const tl::optional<std::string> &font) { return font.has_value(); });
    if (!is_used && !can_open_font(name)) {
        return false;
    }

    if (!replace_fonts(names, true)) {
        return false;
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        if (awaits_common_fonts[i]) {
            data[i].uses_common_font = true;
        }
    }

    common_font = { .name = std::string(name), .keeps_saved_font = false };
    return true;
}

/*!
 * @brief ターミナルのフォントを替える。共通のフォントを使うターミナルでは、共通のフォントを替える
 * @param td ターミナルのデータ
 * @param name 新しいフォントの名前
 * @return 替えたら true
 */
bool apply_term_font(term_data &td, std::string_view name)
{
    return td.uses_common_font ? apply_common_font(name) : apply_font(td, name);
}

/*!
 * @brief ターミナルが共通のフォントを使うようにする
 * @param term_index ターミナルの番号
 * @details 共通のフォントに替える。替えられなければベルを鳴らして何もしない
 */
void use_common_font_in(int term_index)
{
    auto &td = data[term_index];
    if (td.uses_common_font) {
        return;
    }

    if (!apply_font(td, common_font.name)) {
        Metadpy_do_beep();
        return;
    }

    td.uses_common_font = true;
}

#ifdef USE_XFT
/*!
 * @brief fontconfig のパターンを名前に直す
 * @param pattern パターン
 * @return フォントの名前。直せないときは tl::nullopt
 */
tl::optional<std::string> unparse_font_pattern(FcPattern *pattern)
{
    auto *const unparsed = FcNameUnparse(pattern);
    if (unparsed == nullptr) {
        return tl::nullopt;
    }

    std::string name(reinterpret_cast<const char *>(unparsed));
    std::free(unparsed);
    return name;
}

/*!
 * @brief fontconfig の書式のフォントの名前を解析する
 * @param name フォントの名前
 * @return 解析したパターン。破棄するときに FcPatternDestroy() を呼ぶ。解析できないときは空
 */
std::unique_ptr<FcPattern, decltype(&FcPatternDestroy)> parse_font_pattern(std::string_view name)
{
    const std::string font_name(name);
    return { FcNameParse(reinterpret_cast<const FcChar8 *>(font_name.data())), &FcPatternDestroy };
}

/*!
 * @brief TrueType フォントの名前を、一段大きく・小さくした名前にする
 * @param fnt 今のフォント
 * @param step 大きくするなら正、小さくするなら負
 * @return 新しい名前。それ以上大きく・小さくできないときは tl::nullopt
 * @details 画素で大きさを指定した名前 (pixelsize) は画素の大きさを、それ以外はポイントの大きさを変える。
 * 大きさを書いていない名前は、開いたフォントの大きさから数える。名前は fontconfig の書き方に直る (項目の順など)
 */
tl::optional<std::string> next_truetype_font_name(const infofnt &fnt, int step)
{
    const auto pattern_holder = parse_font_pattern(fnt.name);
    if (!pattern_holder) {
        return tl::nullopt;
    }

    auto *const pattern = pattern_holder.get();
    const char *object = FC_SIZE;
    double current = 0.0;
    if (FcPatternGetDouble(pattern, FC_PIXEL_SIZE, 0, &current) == FcResultMatch) {
        object = FC_PIXEL_SIZE;
    } else if ((FcPatternGetDouble(pattern, FC_SIZE, 0, &current) != FcResultMatch) && (FcPatternGetDouble(fnt.xft_info->pattern, FC_SIZE, 0, &current) != FcResultMatch)) {
        return tl::nullopt;
    }

    const auto next = X11FontSize::next_truetype_size(current, step);
    if (!next) {
        return tl::nullopt;
    }

    FcPatternDel(pattern, object);
    FcPatternAddDouble(pattern, object, *next);
    return unparse_font_pattern(pattern);
}
#endif

/*!
 * @brief ビットマップフォントの名前を、開いたフォントの XLFD に直す
 * @param name フォントの名前 (別名や、ワイルドカードを含む XLFD)
 * @return 開いたフォントの XLFD。開けないときは tl::nullopt
 */
tl::optional<std::string> resolve_xlfd(std::string_view name)
{
    std::string font_name(name);
    auto *const info = XLoadQueryFont(Metadpy->dpy, font_name.data());
    if (info == nullptr) {
        return tl::nullopt;
    }

    tl::optional<std::string> resolved;
    unsigned long atom;
    if (XGetFontProperty(info, XA_FONT, &atom)) {
        if (auto *const atom_name = XGetAtomName(Metadpy->dpy, static_cast<Atom>(atom)); atom_name != nullptr) {
            resolved = atom_name;
            XFree(atom_name);
        }
    }

    XFreeFont(Metadpy->dpy, info);
    if (!resolved || !X11FontSize::is_xlfd(*resolved)) {
        return tl::nullopt;
    }

    return resolved;
}

/*!
 * @brief XLFD と同じ書体で、フォントがある画素の大きさを調べる
 * @param xlfd XLFD
 * @return 画素の大きさの一覧。拡大縮小できるフォントしか無いとき (どの大きさでも作れる) は tl::nullopt
 * @details 拡大縮小できるフォント (大きさが 0 のものと、それを既定の大きさで作ったもの) は、
 * ビットマップを引き伸ばして粗くなるので、ほかの大きさがあれば数えない
 */
tl::optional<std::vector<int>> list_pixel_sizes(std::string_view xlfd)
{
    auto pattern = X11FontSize::xlfd_any_size(xlfd);
    auto count = 0;
    auto **const names = XListFonts(Metadpy->dpy, pattern.data(), std::numeric_limits<uint16_t>::max(), &count);
    if (names == nullptr) {
        return std::vector<int>{};
    }

    std::vector<int> sizes;
    for (auto i = 0; i < count; i++) {
        if (X11FontSize::is_scaled_xlfd(names[i])) {
            continue;
        }

        if (const auto size = X11FontSize::xlfd_pixel_size(names[i]); size) {
            sizes.push_back(*size);
        }
    }

    XFreeFontNames(names);
    if (sizes.empty() && (count > 0)) {
        return tl::nullopt;
    }

    return sizes;
}

//! ビットマップフォント (フォントセット) を、大きさを変えられる形に直したもの
struct BitmapFontSet {
    std::vector<std::pair<std::string, bool>> elements; //!< 要素の名前と、大きさを書き換えるか
    std::vector<std::vector<int>> element_sizes; //!< 開けた要素ごとの、同じ書体のフォントがある画素の大きさ
    int current_size = 0; //!< 今の画素の大きさ
};

/*!
 * @brief ビットマップフォント (フォントセット) の名前を、大きさを変えられる形に直す
 * @param name フォントの名前
 * @return 直したフォントセット。今の大きさが分からないときは tl::nullopt
 * @details 要素は開いたフォントの XLFD に直す。ワイルドカードのままでは大きさごとに別の書体が選ばれ、
 * 小さくしたのに幅が広がることがあるので、今の書体のほかの大きさにする。
 * 文字集合は元の名前の指定のままにし、ロケールが使うほかの文字集合のフォントも選べるようにする。
 * 今の大きさは最初の要素から数える。開けない要素は、そのまま残して大きさを書き換えない
 */
tl::optional<BitmapFontSet> read_bitmap_font_set(std::string_view name)
{
    BitmapFontSet font_set;
    tl::optional<int> current;
    for (auto &element : X11FontSize::split_fontset(name)) {
        auto resolved = resolve_xlfd(element);
        if (!resolved) {
            font_set.elements.emplace_back(std::move(element), false);
            continue;
        }

        if (!current) {
            current = X11FontSize::xlfd_pixel_size(*resolved);
        }

        if (auto sizes = list_pixel_sizes(*resolved); sizes) {
            font_set.element_sizes.push_back(std::move(*sizes));
        }

        font_set.elements.emplace_back(X11FontSize::xlfd_with_charset_of(*resolved, element), true);
    }

    if (!current) {
        return tl::nullopt;
    }

    font_set.current_size = *current;
    return font_set;
}

/*!
 * @brief フォントセットの要素の画素の大きさを書き換えた名前を作る
 * @param font_set フォントセット
 * @param pixel_size 画素の大きさ
 * @return カンマでつないだフォントセットの名前
 */
std::string bitmap_font_name_at(const BitmapFontSet &font_set, int pixel_size)
{
    std::string name;
    for (const auto &[element, resizes] : font_set.elements) {
        if (!name.empty()) {
            name.append(",");
        }

        name.append(resizes ? X11FontSize::xlfd_with_pixel_size(element, pixel_size) : element);
    }

    return name;
}

/*!
 * @brief フォントセットに入るフォントごとに、同じ書体のフォントがある画素の大きさを調べる
 * @param name フォントセットの名前
 * @return フォントごとの画素の大きさの一覧。拡大縮小できるフォントしか無いフォントは含めない
 * @details 文字集合を省いた要素からは、ロケールが使う文字集合ごとに別のフォントが開かれる。
 * 1 つの文字集合の大きさだけで選ぶと、ほかの文字集合のフォントが無い大きさになり、その文字集合の字が欠けるので、
 * 開いたフォントすべての大きさを調べる。今の大きさで欠けている文字集合は数えない
 */
std::vector<std::vector<int>> list_fontset_pixel_sizes(std::string_view name)
{
    std::string font_name(name);
    char **missing_list;
    int missing_count;
    char *default_string;
    const auto info = XCreateFontSet(Metadpy->dpy, font_name.data(), &missing_list, &missing_count, &default_string);
    if (missing_count > 0) {
        XFreeStringList(missing_list);
    }

    if (info == nullptr) {
        return {};
    }

    const auto free_info = util::make_finalizer([info] { XFreeFontSet(Metadpy->dpy, info); });
    XFontStruct **fonts;
    char **font_names;
    const auto font_count = XFontsOfFontSet(info, &fonts, &font_names);
    std::vector<std::vector<int>> available_sizes;
    for (auto i = 0; i < font_count; ++i) {
        if (!X11FontSize::is_xlfd(font_names[i])) {
            continue;
        }

        if (auto sizes = list_pixel_sizes(font_names[i]); sizes) {
            available_sizes.push_back(std::move(*sizes));
        }
    }

    return available_sizes;
}

/*!
 * @brief ビットマップフォント (フォントセット) の名前を、一段大きく・小さくした名前にする
 * @param name 今のフォントの名前
 * @param step 大きくするなら正、小さくするなら負
 * @return 新しい名前。それ以上大きく・小さくできないときは tl::nullopt
 * @details 開けた要素と、今の大きさで開けるすべての文字集合に、フォントがある次の大きさにする。
 * 要素ごとに大きさが違うフォントセットでは、今の大きさ (最初の要素の大きさ) に書き換えると開けない要素があるので、
 * 要素を開いたときの大きさからも調べる
 */
tl::optional<std::string> next_bitmap_font_name(std::string_view name, int step)
{
    const auto font_set = read_bitmap_font_set(name);
    if (!font_set) {
        return tl::nullopt;
    }

    auto available_sizes = list_fontset_pixel_sizes(bitmap_font_name_at(*font_set, font_set->current_size));
    available_sizes.insert(available_sizes.end(), font_set->element_sizes.begin(), font_set->element_sizes.end());
    const auto next = X11FontSize::next_bitmap_size(font_set->current_size, step, available_sizes);
    if (!next) {
        return tl::nullopt;
    }

    return bitmap_font_name_at(*font_set, *next);
}

/*!
 * @brief フォントの名前を、一段大きく・小さくした名前にする
 * @param fnt 今のフォント
 * @param step 大きくするなら正、小さくするなら負
 * @return 新しい名前。それ以上大きく・小さくできないときは tl::nullopt
 */
tl::optional<std::string> next_font_name(const infofnt &fnt, int step)
{
#ifdef USE_XFT
    if (use_xft_runtime) {
        return next_truetype_font_name(fnt, step);
    }
#endif
    return next_bitmap_font_name(fnt.name, step);
}

#ifdef USE_XFT
/*!
 * @brief fontconfig のパターンに大きさ (ポイントか画素) が書いてあるかを調べる
 * @param pattern パターン
 * @return 書いてあれば true
 */
bool has_font_size(FcPattern *pattern)
{
    double size;
    return (FcPatternGetDouble(pattern, FC_PIXEL_SIZE, 0, &size) == FcResultMatch) || (FcPatternGetDouble(pattern, FC_SIZE, 0, &size) == FcResultMatch);
}

/*!
 * @brief 名前のフォントを開いて、その大きさ (ポイント) をパターンに足す
 * @param pattern パターン
 * @param name フォントの名前
 * @return 足せたら true。フォントを開けないとき、大きさが分からないときは false
 * @details 大きさを書いていない名前を、大きさを変えたあとの名前 (開いたフォントの大きさを書く) と比べるのに使う
 */
bool add_opened_font_size(FcPattern *pattern, const std::string &name)
{
    auto *const font = XftFontOpenName(Metadpy->dpy, XScreenNumberOfScreen(Metadpy->screen), name.data());
    if (font == nullptr) {
        return false;
    }

    double size;
    const auto found = FcPatternGetDouble(font->pattern, FC_SIZE, 0, &size) == FcResultMatch;
    XftFontClose(Metadpy->dpy, font);
    return found && FcPatternAddDouble(pattern, FC_SIZE, size);
}
#endif

/*!
 * @brief フォントの名前を、大きさを変えたときと同じ書き方に直す
 * @param name フォントの名前
 * @return 直した名前。直せないときは tl::nullopt
 * @details 大きさを変えて元の大きさに戻した名前と比べるのに使う
 */
tl::optional<std::string> normalized_font_name(std::string_view name)
{
#ifdef USE_XFT
    if (use_xft_runtime) {
        const auto pattern_holder = parse_font_pattern(name);
        if (!pattern_holder) {
            return tl::nullopt;
        }

        auto *const pattern = pattern_holder.get();
        const std::string font_name(name);
        if (!has_font_size(pattern) && !add_opened_font_size(pattern, font_name)) {
            return tl::nullopt;
        }

        return unparse_font_pattern(pattern);
    }
#endif
    const auto font_set = read_bitmap_font_set(name);
    if (!font_set) {
        return tl::nullopt;
    }

    return bitmap_font_name_at(*font_set, font_set->current_size);
}

/*!
 * @brief フォントを一段大きく・小さくした名前を求める
 * @param fnt 今のフォント
 * @param step 大きくするなら正、小さくするなら負
 * @param default_name 既定のフォントの名前
 * @return 新しい名前。既定のフォントの大きさに戻ったときは既定の名前。それ以上大きく・小さくできないときは tl::nullopt
 * @details 既定のフォントの大きさに戻ったときは既定の名前で開き、終了時に設定ファイルへ書かないようにする。
 * 書くと、同じユーザーディレクトリを使う日本語版と英語版の間で既定のフォントが入れ替わらなくなる
 */
tl::optional<std::string> resized_font_name(const infofnt &fnt, int step, const std::string &default_name)
{
    const auto name = next_font_name(fnt, step);
    if (!name) {
        return tl::nullopt;
    }

    if (const auto normalized = normalized_font_name(default_name); normalized && (str_tolower(*normalized) == str_tolower(*name))) {
        return default_name;
    }

    return name;
}

/*!
 * @brief ターミナルのフォントを一段大きく・小さくする
 * @param td ターミナルのデータ
 * @param step 大きくするなら正、小さくするなら負
 * @details それ以上大きく・小さくできないときや、フォントを開けないときは、ベルを鳴らして何もしない。
 * 共通のフォントを使うターミナルでは、共通のフォントを変える
 */
void change_font_size(term_data &td, int step)
{
    const auto default_name = td.uses_common_font ? default_common_font() : default_font(static_cast<int>(&td - data));
    const auto name = resized_font_name(*td.fnt, step, default_name);
    if (!name || !apply_term_font(td, *name)) {
        Metadpy_do_beep();
    }
}

/*!
 * @brief 共通のフォントを一段大きく・小さくする
 * @param step 大きくするなら正、小さくするなら負
 * @details 共通のフォントを使うターミナルが無いときは、共通のフォントを一時的に開いて大きさを求める。
 * それ以上大きく・小さくできないときや、フォントを開けないときは、ベルを鳴らして何もしない
 */
void change_common_font_size(int step)
{
    const auto it = std::ranges::find_if(data, [](const term_data &td) { return td.fnt && td.uses_common_font; });
    if (it != std::end(data)) {
        change_font_size(*it, step);
        return;
    }

    auto prepared = prepare_font(common_font.name);
    if (!prepared) {
        Metadpy_do_beep();
        return;
    }

    auto &opened = *prepared;
    const auto name = resized_font_name(*opened.fnt, step, default_common_font());
    discard_prepared_font(opened);
    if (!name || !apply_common_font(*name)) {
        Metadpy_do_beep();
    }
}

/*!
 * @brief 設定のメニューのウィンドウ
 * @details 開くまで作らない。閉じたら隠し、次に開くときに使い直す
 */
struct SettingsMenuWindow {
    std::unique_ptr<infowin> win; //!< ウィンドウ
    std::unique_ptr<infofnt> fnt; //!< 描くフォント (settings_menu_font())
    std::unique_ptr<infoclr> selected_clr; //!< カーソルのある行の色 (地の色と文字の色を入れ替えたもの)
    X11SettingsMenu menu; //!< 項目とカーソル
    std::array<X11MenuTermState, MAX_TERM_DATA> shown_terms{}; //!< 最後に描いたときのターミナルの状態
    bool is_open = false; //!< 開いているか
    Window shown_subwindow = None; //!< メニューで出したサブウィンドウ。メニューかほかのウィンドウを操作するまで、そこに届いたキーをメニューへ回す
    bool returns_focus = false; //!< shown_subwindow に入力が移ったら一度だけメニューへ戻すか
};

SettingsMenuWindow settings_menu;

//! メニューの文字の周りの余白 (画素)
constexpr auto SETTINGS_MENU_BORDER = 4;

/*!
 * @brief 設定のメニューのウィンドウかを調べる
 * @param win ウィンドウ
 * @return 設定のメニューのウィンドウなら true
 */
bool is_settings_menu_window(Window win)
{
    return settings_menu.win && (settings_menu.win->win == win);
}

/*!
 * @brief メニューに見せるターミナルの状態を集める
 * @return ターミナルごとの名前・フォント・表示の有無
 */
std::array<X11MenuTermState, MAX_TERM_DATA> collect_menu_terms()
{
    std::array<X11MenuTermState, MAX_TERM_DATA> terms{};
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        const auto &td = data[i];
        terms[i] = { .title = angband_term_name[i], .font = td.fnt ? td.fnt->name : std::string(), .visible = td.visible, .uses_common_font = td.uses_common_font };
    }

    return terms;
}

/*!
 * @brief メニューに見せるタイルと音の状態を集める
 * @return タイルの種類・2 倍幅のタイル・マップの拡大・効果音・BGM の状態
 */
X11MenuMediaState collect_menu_media()
{
#ifdef HAVE_LIBPNG
    constexpr auto can_use_original32 = true;
#else
    constexpr auto can_use_original32 = false;
#endif
    return {
        // 起動時に読めなかった種類も求めた種類のまま見せ、そこから「使わない」へ切り替えられるようにする
        .graphics = x11_graphics(arg_graphics),
        .can_use_original32 = can_use_original32,
        .can_double_map = loaded_graphics == X11Graphics::ORIGINAL_TERRAIN,
        .bigtile = use_bigtile,
        .double_map_size = original_tiles::double_map_size,
        .sound = arg_sound,
        .music = arg_music,
    };
}

/*!
 * @brief 今の Infowin・Infofnt・Infoclr を覚え、戻り値を破棄するときに戻す
 * @return 戻す処理を持つ finalizer。変数で受ける
 */
[[nodiscard]] auto keep_current_infos()
{
    return util::make_finalizer([win = Infowin, font = Infofnt, color = Infoclr] {
        Infowin_set(win);
        Infofnt_set(font);
        Infoclr_set(color);
    });
}

/*!
 * @brief 設定のメニューを描く
 * @details ウィンドウの大きさは描く行に合わせる。大きさを変えられないよう、大きさのヒントの最小と最大を同じにする。
 * フォントの名前が長いと画面からはみ出し、右端が見えなくなるので、幅は画面の作業領域に収める (収まらない行の右端は切れる)
 */
void draw_settings_menu()
{
    auto &menu_window = settings_menu;
    const auto lines = menu_window.menu.render();
    auto cols = 0;
    for (const auto &line : lines) {
        cols = std::max(cols, static_cast<int>(str_display_width(line.text)));
    }

    const auto restore = keep_current_infos();
    Infowin_set(menu_window.win.get());
    Infofnt_set(menu_window.fnt.get());
    const auto usable_width = get_usable_screen_size(Infowin->win).first;
    const auto content_width = cols * Infofnt->wid + SETTINGS_MENU_BORDER * 2;
    const auto width = (usable_width > 0) ? std::min(content_width, usable_width) : content_width;
    const auto height = static_cast<int>(lines.size()) * Infofnt->hgt + SETTINGS_MENU_BORDER * 2;
    if ((width != Infowin->w) || (height != Infowin->h)) {
        update_normal_hints(Infowin->win, [width, height](XSizeHints &hints) {
            hints.flags |= PMinSize | PMaxSize;
            hints.min_width = hints.max_width = width;
            hints.min_height = hints.max_height = height;
        });
        Infowin_resize(width, height);
        Infowin->w = static_cast<int16_t>(width);
        Infowin->h = static_cast<int16_t>(height);
        Infowin_create_buffer(std::max(width, static_cast<int>(Infowin->buffer_w)), std::max(height, static_cast<int>(Infowin->buffer_h)));
    }

    Infowin_wipe();
    for (int y = 0; y < static_cast<int>(lines.size()); y++) {
        const auto &line = lines[y];
        // カーソルのある行は、ウィンドウの幅いっぱいまで色を入れ替える
        auto text = line.text;
        if (line.selected) {
            text.append(cols - str_display_width(text), ' ');
        }

        if (text.empty()) {
            continue;
        }

        Infoclr_set(line.selected ? menu_window.selected_clr.get() : clr[TERM_WHITE].get());
        Infofnt_text_std(0, y, text, static_cast<int>(str_display_width(text)));
    }

    Infowin_present();
    Metadpy_update(1, 0, 0);
}

/*!
 * @brief 設定のメニューを描くフォントを返す
 * @return TrueType フォントなら等幅の 12 ポイント、ビットマップフォントなら文字の幅がそろった 16 画素
 * @details 項目を桁でそろえて描くので、文字の幅がそろったフォントにする。TrueType はサブウィンドウの既定と同じ等幅のフォントで、ビットマップは、英語版のサブウィンドウの既定が文字の間隔を指定していないので、メニューだけ間隔を指定したフォントにする
 */
std::string settings_menu_font()
{
#ifdef USE_XFT
    if (use_xft_runtime) {
        return DEFAULT_X11_FONT_TRUETYPE_SUB;
    }
#endif
    return DEFAULT_X11_FONT_BMP_MENU;
}

/*!
 * @brief 設定のメニューのウィンドウを作る
 * @return 作れたら true。メニューのフォントを開けないときは false
 */
bool create_settings_menu_window()
{
    auto &menu_window = settings_menu;
    auto fnt = open_infofnt(settings_menu_font());
    if (!fnt) {
        return false;
    }

    const auto restore = keep_current_infos();
    menu_window.fnt = std::move(fnt);
    Infofnt_set(menu_window.fnt.get());
    menu_window.selected_clr = std::make_unique<infoclr>();
    Infoclr_set(menu_window.selected_clr.get());
    Infoclr_init_ppn(Metadpy->bg, Metadpy->fg, "cpy", 0);

    menu_window.win = std::make_unique<infowin>();
    Infowin_set(menu_window.win.get());
    Infowin_init_top(0, 0, 1, 1, 0, Metadpy->fg, Metadpy->bg);
    Infowin_set_mask(static_cast<uint32_t>(ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask));
    // 日本語の名前は XStringListToTextProperty() では Latin-1 として送られて化けるので、UTF-8 で設定する
    std::string title = _("変愚蛮怒の設定", "Hengband settings");
    // WM_HINTS の入力の指定が無いと、ウィンドウマネージャによってはメニューにキー入力を渡さないので、ゲームのウィンドウと同じく入力を受けると示す
    XWMHints wm_hints{};
    wm_hints.flags = InputHint;
    wm_hints.input = True;
    Xutf8SetWMProperties(Metadpy->dpy, Infowin->win, title.data(), title.data(), nullptr, 0, nullptr, &wm_hints, nullptr);
    // COMPOUND_TEXT の WM_NAME を読めないウィンドウマネージャもあるので、EWMH の UTF-8 の名前も設定する
    for (const auto *const property : { "_NET_WM_NAME", "_NET_WM_ICON_NAME" }) {
        XChangeProperty(Metadpy->dpy, Infowin->win, XInternAtom(Metadpy->dpy, property, False), xa_utf8, 8, PropModeReplace, reinterpret_cast<const unsigned char *>(title.data()), static_cast<int>(title.length()));
    }
    Infowin->ox = SETTINGS_MENU_BORDER;
    Infowin->oy = SETTINGS_MENU_BORDER;
    XSetTransientForHint(Metadpy->dpy, Infowin->win, data[0].win->win);
    set_wm_protocols(Infowin->win);
    return true;
}

/*!
 * @brief 今のターミナルの状態をメニューに渡して描き直す
 * @details 描いたときの状態を覚え、refresh_settings_menu() で変わったかを見る
 */
void sync_settings_menu()
{
    auto &menu_window = settings_menu;
    menu_window.shown_terms = collect_menu_terms();
    menu_window.menu.set_common_font(common_font.name);
    menu_window.menu.set_media(collect_menu_media());
    menu_window.menu.update(menu_window.shown_terms);
    draw_settings_menu();
}

/*!
 * @brief 設定のメニューを開く
 * @details メニューのフォントを開けないときは、ベルを鳴らして開かない
 */
void open_settings_menu()
{
    auto &menu_window = settings_menu;
    if (!menu_window.win && !create_settings_menu_window()) {
        Metadpy_do_beep();
        return;
    }

    menu_window.menu.reset();
#ifdef USE_XFT
    menu_window.menu.set_font_type(use_xft_runtime);
#endif
    menu_window.is_open = true;
    sync_settings_menu();
    XMapRaised(Metadpy->dpy, menu_window.win->win);
}

/*!
 * @brief 設定のメニューを閉じる
 */
void close_settings_menu()
{
    auto &menu_window = settings_menu;
    if (!menu_window.is_open) {
        return;
    }

    menu_window.is_open = false;
    menu_window.shown_subwindow = None;
    withdraw_window(menu_window.win->win);
}

#ifdef USE_XFT
/*!
 * @brief 設定のメニューのウィンドウを壊す
 * @details フォントの種類を替えたときに、メニューのフォントと描画の準備を作り直すために使う。次に開くときに作り直す
 */
void destroy_settings_menu_window()
{
    auto &menu_window = settings_menu;
    if (!menu_window.win) {
        return;
    }

    close_settings_menu();
    Infofnt_close(*menu_window.fnt);
    XFreeGC(Metadpy->dpy, menu_window.selected_clr->gc);
    auto &iwin = *menu_window.win;
    if (iwin.draw) {
        XftDrawDestroy(iwin.draw);
    }

    XFreePixmap(Metadpy->dpy, iwin.drawable);
    XDestroyWindow(Metadpy->dpy, iwin.win);
    menu_window.win.reset();
    menu_window.fnt.reset();
    menu_window.selected_clr.reset();
}
#endif

/*!
 * @brief 設定のメニューを開く・閉じる
 */
void toggle_settings_menu()
{
    if (settings_menu.is_open) {
        close_settings_menu();
    } else {
        open_settings_menu();
    }
}

/*!
 * @brief 開いている設定のメニューを、ターミナルの今の状態に合わせて描き直す
 * @details フォントや表示の有無が最後に描いたときと変わっていなければ描き直さない
 */
void refresh_settings_menu()
{
    auto &menu_window = settings_menu;
    if (!menu_window.is_open) {
        return;
    }

    if (collect_menu_terms() == menu_window.shown_terms) {
        return;
    }

    sync_settings_menu();
}

#ifdef USE_XFT
/*!
 * @brief TrueType フォントの名前のファミリを読む
 * @param name フォントの名前
 * @return 最初のファミリ。読めないときは tl::nullopt
 */
tl::optional<std::string> truetype_family(std::string_view name)
{
    const auto pattern = parse_font_pattern(name);
    if (!pattern) {
        return tl::nullopt;
    }

    FcChar8 *family = nullptr;
    if (FcPatternGetString(pattern.get(), FC_FAMILY, 0, &family) != FcResultMatch) {
        return tl::nullopt;
    }

    return std::string(reinterpret_cast<const char *>(family));
}

/*!
 * @brief TrueType フォントの文字の送り幅を測る
 * @param font フォント
 * @param characters 測る文字 (UTF-8)
 * @return 1 文字ずつの送り幅。フォントに無い文字は 0
 */
std::vector<int> measure_advances(XftFont *font, std::string_view characters)
{
    std::vector<int> advances;
    while (!characters.empty()) {
        const auto length = utf8_next_char_byte_length(characters);
        if (length == 0) {
            break;
        }

        const std::string character(characters.substr(0, length));
        characters.remove_prefix(length);
        FcChar32 code = 0;
        FcUtf8ToUcs4(reinterpret_cast<const FcChar8 *>(character.data()), &code, length);
        if (!XftCharExists(Metadpy->dpy, font, code)) {
            advances.push_back(0);
            continue;
        }

        XGlyphInfo extents;
        XftTextExtentsUtf8(Metadpy->dpy, font, reinterpret_cast<const FcChar8 *>(character.data()), length, &extents);
        advances.push_back(extents.xOff);
    }

    return advances;
}

/*!
 * @brief TrueType フォントのファミリの文字の幅がそろっているかを、実際に測って調べる
 * @param family ファミリ
 * @return ASCII の文字の送り幅がそろい、日本語版では全角の文字がその 2 倍の幅なら true
 * @details fontconfig は、等幅でも文字の間隔 (spacing) を記録しないフォント (Noto Sans Mono CJK JP など) があるので、測って確かめる
 */
bool measures_fixed_width(const std::string &family)
{
    auto *const font = XftFontOpen(Metadpy->dpy, XScreenNumberOfScreen(Metadpy->screen), XFT_FAMILY, XftTypeString, family.data(), XFT_PIXEL_SIZE, XftTypeDouble, 16.0, nullptr);
    if (font == nullptr) {
        return false;
    }

    const auto close_font = util::make_finalizer([font] { XftFontClose(Metadpy->dpy, font); });
    return X11FontChoice::is_fixed_width(measure_advances(font, "iMW0.@"), measure_advances(font, _("あ漢ア", "")));
}

/*!
 * @brief 選べる TrueType フォントのファミリを集める
 * @return 別名の monospace と、文字の幅がそろった (日本語版は日本語を含む) フォントのファミリ
 * @details 日本語のフォントは、全角の文字を半角の 2 倍の幅にした dual (spacing=90) のものが多いので、それも含める。
 * 文字の間隔を記録していないフォントは測って確かめる。測るのに時間がかかるので、一度作った一覧を使い回す
 */
const std::vector<std::string> &list_truetype_families()
{
    static tl::optional<std::vector<std::string>> cached_families;
    if (cached_families) {
        return *cached_families;
    }

    auto *const pattern = FcNameParse(reinterpret_cast<const FcChar8 *>(_(":lang=ja", "")));
    auto *const object_set = FcObjectSetBuild(FC_FAMILY, FC_SPACING, nullptr);
    const auto destroy = util::make_finalizer([pattern, object_set] {
        FcObjectSetDestroy(object_set);
        if (pattern != nullptr) {
            FcPatternDestroy(pattern);
        }
    });
    auto *const font_set = (pattern == nullptr) ? nullptr : FcFontList(nullptr, pattern, object_set);
    std::set<std::string> fixed_families;
    std::set<std::string> unknown_families;
    for (auto i = 0; (font_set != nullptr) && (i < font_set->nfont); i++) {
        FcChar8 *family = nullptr;
        if (FcPatternGetString(font_set->fonts[i], FC_FAMILY, 0, &family) != FcResultMatch) {
            continue;
        }

        std::string name(reinterpret_cast<const char *>(family));
        int spacing = 0;
        const auto has_spacing = FcPatternGetInteger(font_set->fonts[i], FC_SPACING, 0, &spacing) == FcResultMatch;
        if (has_spacing && ((spacing == FC_MONO) || (spacing == FC_DUAL))) {
            fixed_families.insert(std::move(name));
        } else {
            unknown_families.insert(std::move(name));
        }
    }

    if (font_set != nullptr) {
        FcFontSetDestroy(font_set);
    }

    std::vector<std::string> families(fixed_families.begin(), fixed_families.end());
    for (const auto &family : unknown_families) {
        if (!fixed_families.contains(family) && measures_fixed_width(family)) {
            families.push_back(family);
        }
    }

    cached_families = X11FontChoice::sort_truetype_families(families, { "monospace" });
    return *cached_families;
}

/*!
 * @brief TrueType フォントの名前のファミリを替える
 * @param name 今のフォントの名前
 * @param family 新しいファミリ
 * @return 大きさなどの属性を残してファミリを替えた名前。名前を読めないときは tl::nullopt
 */
tl::optional<std::string> truetype_font_with_family(std::string_view name, std::string_view family)
{
    const auto pattern_holder = parse_font_pattern(name);
    if (!pattern_holder) {
        return tl::nullopt;
    }

    auto *const pattern = pattern_holder.get();
    const std::string family_name(family);
    FcPatternDel(pattern, FC_FAMILY);
    FcPatternAddString(pattern, FC_FAMILY, reinterpret_cast<const FcChar8 *>(family_name.data()));
    return unparse_font_pattern(pattern);
}
#endif

/*!
 * @brief 名前に合うフォントの名前を X サーバに問い合わせる
 * @param pattern フォントの名前。ワイルドカードを含んでよい
 * @return 合うフォントの名前
 */
std::vector<std::string> list_font_names(const std::string &pattern)
{
    auto count = 0;
    auto **const names = XListFonts(Metadpy->dpy, pattern.data(), std::numeric_limits<uint16_t>::max(), &count);
    if (names == nullptr) {
        return {};
    }

    std::vector<std::string> font_names(names, names + count);
    XFreeFontNames(names);
    return font_names;
}

/*!
 * @brief 選べるビットマップフォントの書体を集める
 * @return ASCII を含み、文字の幅がそろったフォントの書体 ("-foundry-family-weight-slant-setwidth")
 */
const std::vector<std::string> &list_bitmap_families()
{
    // 一覧を開くたびにフォントの名前をすべて問い合わせないよう、TrueType の書体と同じく最初に読んだ一覧を使い回す
    static tl::optional<std::vector<std::string>> cached_families;
    if (cached_families) {
        return *cached_families;
    }

    cached_families = X11FontChoice::sort_bitmap_families(list_font_names("-*-*-*-*-*-*-*-*-*-*-*-*-iso8859-1"));
    return *cached_families;
}

/*!
 * @brief ビットマップフォント (フォントセット) の最初の要素の書体を読む
 * @param name フォントの名前
 * @return 最初の要素を開いたフォントの書体。開けないときは tl::nullopt
 */
tl::optional<std::string> bitmap_family(std::string_view name)
{
    const auto elements = X11FontSize::split_fontset(name);
    if (elements.empty()) {
        return tl::nullopt;
    }

    return resolve_xlfd(elements.front()).and_then([](const std::string &xlfd) { return X11FontSize::xlfd_family(xlfd); });
}

//! フォントセットを開いて調べた結果
struct FontSetProbe {
    std::set<std::string> missing_charsets; //!< フォントの無い文字集合
    int font_count; //!< 含むフォントの数
};

/*!
 * @brief フォントセットを開けるか、開いたときに欠ける文字集合とフォントの数を調べる
 * @param name フォントセットの名前
 * @return 調べた結果。開けないときは tl::nullopt
 */
tl::optional<FontSetProbe> probe_font_set(std::string_view name)
{
    std::string font_name(name);
    char **missing_list;
    int missing_count;
    char *default_string;
    const auto info = XCreateFontSet(Metadpy->dpy, font_name.data(), &missing_list, &missing_count, &default_string);
    std::set<std::string> missing_charsets;
    if (missing_count > 0) {
        missing_charsets.insert(missing_list, missing_list + missing_count);
        XFreeStringList(missing_list);
    }

    if (info == nullptr) {
        return tl::nullopt;
    }

    XFontStruct **fonts;
    char **font_names;
    const auto font_count = XFontsOfFontSet(info, &fonts, &font_names);
    XFreeFontSet(Metadpy->dpy, info);
    return FontSetProbe{ .missing_charsets = std::move(missing_charsets), .font_count = font_count };
}

/*!
 * @brief フォントセットを開いて、フォントが無い文字集合を調べる
 * @param name フォントセットの名前
 * @return 欠ける文字集合。フォントセットを開けないときは tl::nullopt
 */
tl::optional<std::set<std::string>> find_missing_charsets(std::string_view name)
{
    return probe_font_set(name).map([](const FontSetProbe &probe) { return probe.missing_charsets; });
}

/*!
 * @brief ビットマップのフォントセットの大きさを読む
 * @param name フォントセットの名前
 * @return 最初に解決できた要素の画素の大きさ。読めないときは tl::nullopt
 * @details read_bitmap_font_set() と同じ大きさを、要素ごとの大きさの一覧を問い合わせずに読む
 */
tl::optional<int> bitmap_pixel_size(std::string_view name)
{
    for (const auto &element : X11FontSize::split_fontset(name)) {
        const auto resolved = resolve_xlfd(element);
        if (const auto pixel_size = resolved.and_then([](const std::string &xlfd) { return X11FontSize::xlfd_pixel_size(xlfd); }); pixel_size) {
            return pixel_size;
        }
    }

    return tl::nullopt;
}

/*!
 * @brief ビットマップフォント (フォントセット) の最初の要素の書体を替える
 * @param name 今のフォントの名前
 * @param family 新しい書体
 * @return 今の大きさにできるだけ近い、その書体にある大きさにした名前。
 * 書体の大きさを調べられないとき、または欠ける文字集合が今より増えない大きさが無いときは tl::nullopt
 */
tl::optional<std::string> bitmap_font_with_family(std::string_view name, std::string_view family)
{
    const auto current_size = bitmap_pixel_size(name);
    const auto spacings = X11FontChoice::fixed_width_spacings(list_font_names(X11FontChoice::bitmap_family_pattern(family)));
    if (!current_size || spacings.empty()) {
        return tl::nullopt;
    }

    const auto sizes = spacings | std::views::keys | std::ranges::to<std::vector<int>>();

    // 選んだ書体の大きさだけで選ぶと、ほかの要素 (日本語の文字集合など) のフォントが無い大きさになって字が欠けるので、
    // 今の大きさに近い順に、欠ける文字集合が今より増えない大きさを探す
    const auto current_missing = find_missing_charsets(name);
    for (const auto pixel_size : X11FontChoice::sizes_by_nearness(sizes, *current_size)) {
        auto new_name = X11FontChoice::bitmap_fontset_with_family(name, family, pixel_size, spacings.at(pixel_size));
        if (const auto missing = find_missing_charsets(new_name); missing && (!current_missing || std::ranges::includes(*current_missing, *missing))) {
            return new_name;
        }
    }

    return tl::nullopt;
}

/*!
 * @brief 今の種類のフォントの名前から書体を読む
 * @param name フォントの名前
 * @return 書体の名前。読めないときは tl::nullopt
 */
tl::optional<std::string> current_font_family(std::string_view name)
{
#ifdef USE_XFT
    return use_xft_runtime ? truetype_family(name) : bitmap_family(name);
#else
    return bitmap_family(name);
#endif
}

/*!
 * @brief 今の種類で選べる書体の一覧を返す
 * @return 書体の一覧
 */
const std::vector<std::string> &list_font_families()
{
#ifdef USE_XFT
    return use_xft_runtime ? list_truetype_families() : list_bitmap_families();
#else
    return list_bitmap_families();
#endif
}

/*!
 * @brief 設定のメニューに、ターミナルのフォントの一覧を見せる
 * @param term_index ターミナルの番号
 */
void show_font_choices(const X11MenuCommand &command)
{
    const auto &name = command.is_common_font ? common_font.name : data[command.term_index].fnt->name;
    const auto current = current_font_family(name).value_or("");
    auto &menu = settings_menu.menu;
    if (command.is_common_font) {
        menu.show_common_font_list(list_font_families(), current);
        return;
    }

    menu.show_font_list(command.term_index, list_font_families(), current);
}

/*!
 * @brief フォントが指定の書体かを調べる
 * @param name フォントの名前
 * @param family 書体
 * @return 同じ書体なら true (大文字と小文字は区別しない)
 */
bool has_font_family(std::string_view name, std::string_view family)
{
    const auto current_family = current_font_family(name);
    return current_family && (str_tolower(*current_family) == str_tolower(family));
}

/*!
 * @brief フォントの書体だけを替えた名前を求める
 * @param name 今のフォントの名前
 * @param family 書体
 * @return 新しい名前。作れないときは tl::nullopt
 */
tl::optional<std::string> font_with_family(std::string_view name, std::string_view family)
{
#ifdef USE_XFT
    return use_xft_runtime ? truetype_font_with_family(name, family) : bitmap_font_with_family(name, family);
#else
    return bitmap_font_with_family(name, family);
#endif
}

/*!
 * @brief 設定のメニューで選んだ書体のフォントにする
 * @param term_index ターミナルの番号
 * @param family 一覧で選んだファミリまたは書体
 * @details 大きさは今のフォントに合わせる。共通のフォントを使っていたターミナルは、個別のフォントにする。
 * 今と同じ書体なら、フォントは替えない。替えられないときはベルを鳴らして知らせ、共通のフォントを使っていたならそのままにする
 */
void choose_font_family(int term_index, std::string_view family)
{
    auto &td = data[term_index];
    // 今と同じ書体のときは、既定のフォントの名前を書き換えないようフォントを替えない
    if (!has_font_family(td.fnt->name, family)) {
        const auto name = font_with_family(td.fnt->name, family);
        if (!name || !apply_font(td, *name)) {
            Metadpy_do_beep();
            settings_menu.menu.set_message(_("そのフォントにできません", "Cannot use that font"));
            return;
        }
    }

    // 書体を選んだので、共通のフォントを使っていたターミナルも個別のフォントにする。
    // 同じ書体でフォントを替えなかったときも、開けずに残していた設定ファイルのフォントは、終了時に今のフォントで書き換える
    td.uses_common_font = false;
    td.awaits_common_font = false;
    td.keeps_saved_font = false;
}

/*!
 * @brief 共通のフォントの書体を替える
 * @param family 書体
 */
void choose_common_font_family(std::string_view family)
{
    // 今と同じ書体のときは、既定のフォントの名前を書き換えないようフォントを替えない。
    // 選んだのは今のフォントなので、開けずに残していた設定ファイルの共通のフォントは、終了時に今のフォントで書き換える
    if (has_font_family(common_font.name, family)) {
        common_font.keeps_saved_font = false;
        return;
    }

    const auto name = font_with_family(common_font.name, family);
    if (!name || !apply_common_font(*name)) {
        Metadpy_do_beep();
        settings_menu.menu.set_message(_("そのフォントにできません", "Cannot use that font"));
    }
}

#ifdef USE_XFT
/*!
 * @brief フォントの種類ごとのフォントを覚えておく先を返す
 * @return 設定ファイルを書き戻すときはその設定。書き戻さないときは、それとは別の覚え先
 * @details 設定ファイルを読めなかったときも、種類を往復したときに前のフォントへ戻せるようにする
 */
X11Settings &fonts_by_type()
{
    return settings_to_save ? *settings_to_save : fonts_without_settings_file;
}

/*!
 * @brief フォントの種類を替えたあとの、ターミナルのフォントを決める
 * @param term_index ターミナルの番号
 * @return 新しい種類で前に使っていたフォント (起動時に読んだ設定か、前に種類を替えたときに覚えたもの)。開けなければ既定のフォント
 * @details 前に使っていたフォントを一時的に開けない (フォントのディレクトリがまだ無いなど) ときは、起動時と同じく、次のために設定ファイルの値を残す
 */
ChosenFont font_after_type_switch(int term_index)
{
    return saved_font_or_default(font_slot(fonts_by_type().terms[term_index], use_xft_runtime), default_font(term_index));
}

/*!
 * @brief フォントの種類を替えたあとの、共通のフォントを決める
 * @return 新しい種類で前に使っていた共通のフォント。開けなければ既定のフォント
 * @details 前に使っていたフォントを一時的に開けないときは、次のために設定ファイルの値を残す
 */
ChosenFont common_font_after_type_switch()
{
    return saved_font_or_default(font_slot(fonts_by_type().common_font, use_xft_runtime), default_common_font());
}

/*!
 * @brief フォントの種類 (TrueType かビットマップか) を切り替える
 * @return 切り替えたら空、切り替えなかったらその理由
 * @details 新しい種類で、開いているターミナルのフォントとメニューのフォントを開けて、メインのウィンドウの最小の大きさが画面に収まるときだけ切り替える。
 * そうでなければ何も変えない。隠しているウィンドウでフォントを開けないときは、起動時と同じくメインのウィンドウのフォントにし、設定ファイルの値は残す。
 * 共通のフォントを使うターミナルは、新しい種類の共通のフォントにする。隠しているウィンドウで共通のフォントを開けないときは、
 * メインのウィンドウのフォントにし、次に共通のフォントを替えたときに共通のフォントを使う。
 * 切り替えた種類は終了時に設定ファイルへ書く
 */
tl::expected<void, std::string> switch_font_type()
{
    const auto to_truetype = !use_xft_runtime;
    if (to_truetype && (DefaultVisualOfScreen(Metadpy->screen)->c_class != TrueColor)) {
        return tl::make_unexpected(_("この画面では TrueType フォントを使えません", "TrueType fonts need a TrueColor display"));
    }

    // 元の種類に戻したときに今のフォントを使えるよう、今の種類のフォントを覚えておく
    auto &fonts = fonts_by_type();
    write_back_common_font(fonts);
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        if (data[i].fnt) {
            write_back_font(data[i], i, fonts.terms[i]);
        }
    }

    use_xft_runtime = to_truetype;
    // メニューは新しい種類のフォントで開き直すので、そのフォントを開けないときは切り替えない
    if (!can_open_font(settings_menu_font())) {
        use_xft_runtime = !to_truetype;
        return tl::make_unexpected(_("メニューのフォントを開けないので、切り替えません", "Cannot open the font of the menu, so the font type is not switched"));
    }

    const auto new_common_font = common_font_after_type_switch();
    std::array<ChosenFont, MAX_TERM_DATA> new_fonts{};
    std::array<bool, MAX_TERM_DATA> uses_common_fonts{};
    std::array<bool, MAX_TERM_DATA> awaits_common_fonts{};
    std::array<tl::optional<std::string>, MAX_TERM_DATA> names{};
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        // 隠すウィンドウで共通のフォントを開けずに代わりのフォントにしていたターミナルも、新しい種類では共通のフォントを使う
        uses_common_fonts[i] = data[i].uses_common_font || data[i].awaits_common_font;
        new_fonts[i] = uses_common_fonts[i] ? new_common_font : font_after_type_switch(i);
        names[i] = new_fonts[i].name;
        // 起動時と同じく、隠しているウィンドウでフォントを開けないときはメインのウィンドウのフォントにし、設定ファイルの値は残す
        if ((i != 0) && data[i].fnt && !data[i].visible && !can_open_font(*names[i])) {
            names[i] = names[0];
            new_fonts[i].keeps_saved_font = true;
            awaits_common_fonts[i] = uses_common_fonts[i];
            uses_common_fonts[i] = false;
        }
    }

    if (!replace_fonts(names, true)) {
        use_xft_runtime = !to_truetype;
        return tl::make_unexpected(_("フォントを開けないか、メインのウィンドウが画面に収まらないので、切り替えません", "Cannot open the fonts, or the main window does not fit on the screen, so the font type is not switched"));
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        data[i].uses_common_font = uses_common_fonts[i];
        data[i].awaits_common_font = awaits_common_fonts[i];
        if (!uses_common_fonts[i]) {
            data[i].keeps_saved_font = new_fonts[i].keeps_saved_font;
        }
    }

    common_font = new_common_font;
    saves_font_type = true;
    return {};
}
#endif

/*!
 * @brief タイルの種類の画像を用意し、描くときに使う値を決める
 * @param graphics タイルの種類
 * @return 用意できたら空、できなければ理由
 * @details 8x8・16x16 のタイルは画像のファイルを覚え、ターミナルごとにフォントの大きさへ拡大・縮小するときに読む。
 * Original32 のタイルは画像を読み込んでおく
 */
tl::expected<void, std::string> select_tile_image(X11Graphics graphics)
{
    switch (graphics) {
    case X11Graphics::NONE:
        use_graphics = false;
        ANGBAND_GRAF = "ascii";
        return {};
    case X11Graphics::ORIGINAL:
        tile_image_file = { .path = path_build(ANGBAND_DIR_XTRA, "graf/8x8.bmp").string(), .tile_width = 8, .tile_height = 8 };
        use_graphics = true;
        ANGBAND_GRAF = "old";
        return {};
    case X11Graphics::ADAM_BOLT:
        tile_image_file = { .path = path_build(ANGBAND_DIR_XTRA, "graf/16x16.bmp").string(), .tile_width = 16, .tile_height = 16 };
        use_graphics = true;
        ANGBAND_GRAF = "new";
        return {};
    case X11Graphics::ORIGINAL_TERRAIN:
#ifdef HAVE_LIBPNG
        if (!load_original32(path_build(ANGBAND_DIR_XTRA, "graf/original32.png"))) {
            return tl::make_unexpected(_("Original32 のタイルの画像を読み込めません", "Cannot read the Original32 tile image"));
        }

        use_graphics = true;
        ANGBAND_GRAF = "original32";
        return {};
#else
        return tl::make_unexpected(_("このビルドでは Original32 のタイルを使えません (libpng が要ります)", "Original32 tiles are not available in this build (libpng is required)"));
#endif
    }

    return tl::make_unexpected(std::string());
}

/*!
 * @brief ターミナルのタイルの画像を、作り直したものに替える
 * @param td ターミナルのデータ
 * @param resized 作り直した画像。この関数が片付ける。タイルを使わないときは空
 * @param graphics タイルの種類
 */
void install_tiles(term_data &td, const ResizedTiles &resized, X11Graphics graphics)
{
    free_tiles(td);
    if (td.original32_canvas != nullptr) {
        XDestroyImage(td.original32_canvas);
    }

    td.original32_canvas = resized.original32_canvas;
    if (resized.tiles != nullptr) {
        upload_tiles(td, resized.tiles);
        XDestroyImage(resized.tiles);
    }

    td.t.higher_pict = graphics != X11Graphics::NONE;
    x11_terminal_set_graphics(static_cast<int>(&td - data), graphics);
}

/*!
 * @brief タイルを替えてよいかを調べる
 * @return 替えてよければ空、替えられなければ理由
 * @details 画面の書き出し (GraphicsSuspender) の間は use_graphics を一時的に下ろしている。そこでタイルやマップの拡大を替えると、
 * 戻したときにタイルと表示の範囲が食い違うので替えない
 */
tl::expected<void, std::string> check_tiles_changeable()
{
    if ((loaded_graphics != X11Graphics::NONE) && !use_graphics) {
        return tl::make_unexpected(_("画面を書き出している間は、タイルを替えられません", "Tiles cannot be changed while the screen is being dumped"));
    }

    return {};
}

/*!
 * @brief タイルの種類と 2 倍幅のタイルを替える
 * @param graphics タイルの種類
 * @param bigtile 2 倍幅のタイルにするか
 * @return 替えたら空、替えなかったら理由
 * @details すべてのターミナルで、フォントの大きさに合わせたタイルの画像を作れたときだけ替え、作れなければ何も変えない。
 * 画面の書き出しのためにタイルを外している間も替えない。求めるタイルの種類 (arg_graphics) は呼び出し側が決める。ウィンドウは描き直さない
 */
tl::expected<void, std::string> change_tiles(X11Graphics graphics, bool bigtile)
{
    if (auto changeable = check_tiles_changeable(); !changeable) {
        return changeable;
    }

    const auto previous_use_graphics = use_graphics;
    const auto previous_graf = ANGBAND_GRAF;
    const auto previous_image = tile_image_file;
    const auto previous_bigtile = use_bigtile;
    const auto restore = [&] {
        use_graphics = previous_use_graphics;
        ANGBAND_GRAF = previous_graf;
        tile_image_file = previous_image;
        use_bigtile = previous_bigtile;
        for (auto &td : data) {
            if (td.fnt) {
                set_tile_width(*td.fnt, previous_bigtile);
            }
        }
    };

    // 同じ種類のまま幅だけを替えるときは、画像を読み直さない (Original32 の画像は大きく、読み直しに失敗すると使っている画像の情報まで消える)
    if (graphics != loaded_graphics) {
        if (auto selected = select_tile_image(graphics); !selected) {
            restore();
            return selected;
        }
    }

    use_bigtile = bigtile;
    auto *const tiles_raw = read_tile_bmp();
    const auto tiles_raw_finalizer = util::make_finalizer([tiles_raw] {
        if (tiles_raw != nullptr) {
            XDestroyImage(tiles_raw);
        }
    });
    std::array<ResizedTiles, MAX_TERM_DATA> resized{};
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        if (!data[i].fnt) {
            continue;
        }

        set_tile_width(*data[i].fnt, bigtile);
        if (auto tiles = create_tiles_for_font(*data[i].fnt, tiles_raw); tiles) {
            resized[i] = *tiles;
            continue;
        }

        std::ranges::for_each(resized, discard_resized_tiles);
        restore();
        return tl::make_unexpected(_("タイルの画像を読めないか、フォントの大きさに拡大・縮小できません", "Cannot read the tile image, or cannot resize it to the font size"));
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        if (data[i].fnt) {
            install_tiles(data[i], resized[i], graphics);
        }
    }

    loaded_graphics = graphics;
    arg_bigtile = bigtile;
    return {};
}

/*!
 * @brief タイルを替えたあと、ウィンドウとゲームの画面を描き直す
 * @param resets_visuals タイルの種類を替えたか。替えたときは、ゲームを始めていれば記号の設定を読み直す
 * @details ゲームを始めていれば、マップの 1 マスの幅が変わったかもしれないので、マップの表示範囲も決め直す。
 * -続く- の待ちの最中は、描き直しの要求だけを残す
 */
void redraw_after_tile_change(bool resets_visuals)
{
    auto *const previous = game_term;
    const auto restore = keep_current_infos();
    for (auto &td : data) {
        if (td.fnt) {
            refit_window(td);
        }
    }

    if (AngbandWorld::get_instance().character_dungeon) {
        if (resets_visuals) {
            reset_visuals(p_ptr);
        }

        term_activate(&data[0].t);
        resize_map();
        // -続く- の待ちの最中に描き直すと入力待ちが入れ子になるので、resize_map() と同じく要求だけを残し、待ちが明けてから描き直す
        if (is_waiting_for_more()) {
            DeferredUpdateRequests::get_instance().fill_up_sub_flags();
        } else {
            do_cmd_redraw(p_ptr);
        }
    }

    term_activate(previous);
}

/*!
 * @brief タイルの種類を描くときに、2 倍幅のタイルにするかを決める
 * @param graphics 描くタイルの種類
 * @return 2 倍幅のタイルにするか
 * @details マップの拡大は 2 倍幅のタイルを前提とするので、Original32 のタイルで拡大するときは 2 倍幅にする (Windows 版と同じ)
 */
bool needs_bigtile(X11Graphics graphics)
{
    const auto zooms = (graphics == X11Graphics::ORIGINAL_TERRAIN) && original_tiles::double_map_size;
    return use_bigtile || zooms;
}

/*!
 * @brief 設定のメニューで、タイルの種類を切り替える
 * @param graphics 切り替える先のタイルの種類
 * @return 切り替えたら空、切り替えなかったら理由
 * @details Original32 のタイルでマップを拡大するときは、2 倍幅のタイルにする
 */
tl::expected<void, std::string> switch_graphics(X11Graphics graphics)
{
    if (auto changed = change_tiles(graphics, needs_bigtile(graphics)); !changed) {
        return changed;
    }

    arg_graphics = graphics_mode(graphics);
    redraw_after_tile_change(true);
    return {};
}

/*!
 * @brief 設定のメニューで、2 倍幅のタイルを使うかを切り替える
 * @return 切り替えたら空、切り替えなかったら理由
 */
tl::expected<void, std::string> toggle_bigtile()
{
    // 起動時に読めなかった種類を求めたままのときも、描いているタイルのまま幅だけを替える
    if (auto changed = change_tiles(loaded_graphics, !use_bigtile); !changed) {
        return changed;
    }

    redraw_after_tile_change(false);
    return {};
}

/*!
 * @brief 設定のメニューで、Original32 のタイルでマップを拡大するかを切り替える
 * @return 切り替えたら空、切り替えなかったら理由
 * @details 拡大するときは 2 倍幅のタイルにする。拡大をやめても 2 倍幅のタイルは続ける (Windows 版と同じ)
 */
tl::expected<void, std::string> toggle_double_map()
{
    if (auto changeable = check_tiles_changeable(); !changeable) {
        return changeable;
    }

    if (loaded_graphics != X11Graphics::ORIGINAL_TERRAIN) {
        return tl::make_unexpected(_("マップの拡大は Original32 のタイルを描いているときだけ使えます", "The map can be doubled only while Original32 tiles are drawn"));
    }

    const auto zooms = !original_tiles::double_map_size;
    if (zooms && !use_bigtile) {
        if (auto changed = change_tiles(loaded_graphics, true); !changed) {
            return changed;
        }
    }

    original_tiles::double_map_size = zooms;
    redraw_after_tile_change(false);
    return {};
}

/*!
 * @brief 設定のメニューで、効果音を鳴らすかを切り替える
 * @return 切り替えたら空、切り替えなかったら理由
 */
tl::expected<void, std::string> toggle_sound()
{
    // 起動時に鳴らせなかったときも求めた値を見せているので、やめる操作で求めた値を下ろせるようにする
    if (arg_sound) {
        arg_sound = use_sound = false;
        return {};
    }

    init_sound();
    if (!use_sound) {
        return tl::make_unexpected(_("効果音を鳴らすプログラムが見つかりません", "Cannot find the program to play sound effects"));
    }

    arg_sound = true;
    return {};
}

/*!
 * @brief 設定のメニューで、BGM を鳴らすかを切り替える
 * @details 鳴らすときは、ゲームを始めていれば今の場所の BGM を鳴らす
 */
void toggle_music()
{
    arg_music = use_music = !use_music;
    if (!use_music) {
        unix_music::stop_music();
        return;
    }

    if (AngbandWorld::get_instance().character_dungeon) {
        select_floor_music(p_ptr);
    }
}

/*!
 * @brief 設定のメニューの操作の結果を、失敗したときだけ知らせる
 * @param result 操作の結果
 */
void report_menu_result(const tl::expected<void, std::string> &result)
{
    if (!result) {
        Metadpy_do_beep();
        settings_menu.menu.set_message(result.error());
    }
}

/*!
 * @brief 設定のメニューのウィンドウに入力を戻す
 * @param time 操作したキーのイベントの時刻
 * @details サブウィンドウを出したり隠したりすると、ウィンドウマネージャによっては出したウィンドウやメインのウィンドウに入力が移る。
 * メニューの操作を続けられるよう、EWMH の _NET_ACTIVE_WINDOW でメニューを前に出して入力を受けるよう頼む。
 * ウィンドウマネージャは要求を届いた順に扱うので、出したウィンドウへ入力を移したあとでこの要求を扱う
 */
void activate_settings_menu(Time time)
{
    const auto win = settings_menu.win->win;
    XEvent ev{};
    ev.xclient.type = ClientMessage;
    ev.xclient.window = win;
    ev.xclient.message_type = XInternAtom(Metadpy->dpy, "_NET_ACTIVE_WINDOW", False);
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = 1; // アプリケーションからの要求
    ev.xclient.data.l[1] = static_cast<long>(time);
    XSendEvent(Metadpy->dpy, Metadpy->root, False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
}

/*!
 * @brief メニューで出したサブウィンドウに入力が移ったら、メニューへ戻す
 * @param focused 入力が移ったウィンドウ
 * @details ウィンドウマネージャによっては、出したウィンドウに入力を移し、_NET_ACTIVE_WINDOW の要求より後に移すこともある。
 * そのままではメニューのつもりで押したキーがゲームへの入力になるので、移ったのを見てから戻す
 */
void return_focus_to_settings_menu(Window focused)
{
    auto &menu_window = settings_menu;
    if (!menu_window.is_open || !menu_window.returns_focus || (focused == None) || (focused != menu_window.shown_subwindow)) {
        return;
    }

    // 利用者がクリックして入力を移したときは、メニューへ戻さない。クリックでは FocusIn が ButtonPress より先に届くので、ボタンの状態で見る
    Window root;
    Window child;
    int root_x;
    int root_y;
    int window_x;
    int window_y;
    unsigned int buttons = 0;
    XQueryPointer(Metadpy->dpy, focused, &root, &child, &root_x, &root_y, &window_x, &window_y, &buttons);
    if ((buttons & (Button1Mask | Button2Mask | Button3Mask | Button4Mask | Button5Mask)) != 0) {
        menu_window.shown_subwindow = None;
        menu_window.returns_focus = false;
        return;
    }

    menu_window.returns_focus = false;
    XRaiseWindow(Metadpy->dpy, menu_window.win->win);
    // メニューが取り下げられた直後などで表示されていないと BadMatch になるが、戻せないだけなので無視する
    is_moving_focus = true;
    XSetInputFocus(Metadpy->dpy, menu_window.win->win, RevertToParent, CurrentTime);
    XSync(Metadpy->dpy, False);
    is_moving_focus = false;
    activate_settings_menu(CurrentTime);
}

/*!
 * @brief 設定のメニューの操作を行う
 * @param command メニューの操作の結果
 * @param time 操作したキーのイベントの時刻
 */
void run_settings_menu_command(const X11MenuCommand &command, Time time)
{
    switch (command.action) {
    case X11MenuAction::NONE:
        break;
    case X11MenuAction::CLOSE:
        close_settings_menu();
        return;
    case X11MenuAction::LIST_FONTS:
        show_font_choices(command);
        break;
    case X11MenuAction::RESIZE_FONT:
        if (command.is_common_font) {
            change_common_font_size(command.step);
        } else {
            change_font_size(data[command.term_index], command.step);
        }

        break;
    case X11MenuAction::TOGGLE_WINDOW: {
        toggle_subwindow(command.term_index);
        const auto &td = data[command.term_index];
        settings_menu.shown_subwindow = td.visible ? td.win->win : None;
        settings_menu.returns_focus = td.visible;
        activate_settings_menu(time);
        break;
    }
    case X11MenuAction::USE_COMMON_FONT:
        use_common_font_in(command.term_index);
        break;
    case X11MenuAction::CHOOSE_FONT:
        if (command.is_common_font) {
            choose_common_font_family(command.font_name);
        } else {
            choose_font_family(command.term_index, command.font_name);
        }

        break;
    case X11MenuAction::SAVE: {
        const auto saved = save_settings_now();
        settings_menu.menu.set_message(saved ? _("保存しました", "Saved") : saved.error());
        break;
    }
    case X11MenuAction::SWITCH_GRAPHICS:
        report_menu_result(switch_graphics(command.graphics));
        break;
    case X11MenuAction::TOGGLE_BIGTILE:
        report_menu_result(toggle_bigtile());
        break;
    case X11MenuAction::TOGGLE_DOUBLE_MAP:
        report_menu_result(toggle_double_map());
        break;
    case X11MenuAction::TOGGLE_SOUND:
        report_menu_result(toggle_sound());
        break;
    case X11MenuAction::TOGGLE_MUSIC:
        toggle_music();
        break;
    case X11MenuAction::SWITCH_FONT_TYPE: {
#ifdef USE_XFT
        const auto switched = switch_font_type();
        if (!switched) {
            report_menu_result(switched);
            break;
        }

        // メニューも新しい種類のフォントで描くよう、ウィンドウを作り直す。
        // 閉じたときに入力はメインのウィンドウへ移るので、作り直したメニューで操作を続けられるよう入力を頼む。
        // 作り直せなかったときはウィンドウが無いので頼まない
        destroy_settings_menu_window();
        open_settings_menu();
        if (settings_menu.is_open) {
            activate_settings_menu(time);
        }

        return;
#else
        break;
#endif
    }
    }

    sync_settings_menu();
}

/*!
 * @brief 設定のメニューで押したキーを、メニューのキーに直す
 * @param ev キーを押したイベント
 * @return メニューのキー。メニューで使わないキーは tl::nullopt
 */
tl::optional<X11MenuKey> to_menu_key(XKeyEvent &ev)
{
    switch (XLookupKeysym(&ev, 0)) {
    case XK_Up:
    case XK_KP_Up:
        return X11MenuKey::UP;
    case XK_Down:
    case XK_KP_Down:
        return X11MenuKey::DOWN;
    case XK_Left:
    case XK_KP_Left:
        return X11MenuKey::LEFT;
    case XK_Right:
    case XK_KP_Right:
        return X11MenuKey::RIGHT;
    case XK_Prior:
    case XK_KP_Prior:
        return X11MenuKey::PAGE_UP;
    case XK_Next:
    case XK_KP_Next:
        return X11MenuKey::PAGE_DOWN;
    case XK_Home:
    case XK_KP_Home:
        return X11MenuKey::HOME;
    case XK_End:
    case XK_KP_End:
        return X11MenuKey::END;
    case XK_Return:
    case XK_KP_Enter:
    case XK_space:
        return X11MenuKey::ENTER;
    case XK_Escape:
        return X11MenuKey::ESCAPE;
    default:
        return tl::nullopt;
    }
}

/*!
 * @brief 設定のメニューへのキー操作を扱う
 * @param key_event キーを押したイベント
 */
void handle_settings_menu_key(XKeyEvent key_event)
{
    if (is_settings_menu_shortcut(key_event)) {
        // メインのウィンドウで押したままにすると、開いたメニューへ自動リピートが届くので、閉じない
        if (!is_auto_repeat(key_event)) {
            close_settings_menu();
        }

        return;
    }

    const auto key = to_menu_key(key_event);
    if (!key) {
        return;
    }

    // Enter や Esc を押したままにしたとき、一覧を開いてすぐ書体を選んだり、一覧とメニューを続けて閉じたりしないよう、最初に押したときだけ扱う
    const auto is_repeated = is_auto_repeat(key_event);
    if (is_repeated && ((*key == X11MenuKey::ENTER) || (*key == X11MenuKey::ESCAPE))) {
        return;
    }

    const auto command = settings_menu.menu.handle_key(*key);
    // ←→ でも表示やフォントの種類、タイルや音を切り替えるので、押したままで往復しないよう、自動リピートでは切り替えない。大きさは続けて変える
    if (is_repeated && (command.action != X11MenuAction::NONE) && (command.action != X11MenuAction::RESIZE_FONT)) {
        return;
    }

    run_settings_menu_command(command, key_event.time);
}

/*!
 * @brief メニューで出したサブウィンドウに届いた操作を振り分ける
 * @param ev サブウィンドウに届いたイベント
 * @return メニューへ回したら true。ゲームへ渡すときは false
 * @details ウィンドウマネージャやコンポジタ (WSLg など) によっては、表示したウィンドウが入力を受け、
 * XSetInputFocus() でも取り返せない。メニューの操作を続けられるよう、そのウィンドウに届いたキーはメニューへ回す。
 * そのウィンドウをクリックしたら、利用者が選んだものとして、以後はゲームへ渡す
 */
bool route_shown_subwindow_event(const XEvent &ev)
{
    auto &menu_window = settings_menu;
    if (!menu_window.is_open || (menu_window.shown_subwindow == None)) {
        return false;
    }

    if (ev.type == ButtonPress) {
        menu_window.shown_subwindow = None;
        menu_window.returns_focus = false;
        return false;
    }

    if ((ev.type != KeyPress) || (ev.xany.window != menu_window.shown_subwindow)) {
        return false;
    }

    handle_settings_menu_key(ev.xkey);
    return true;
}

/*!
 * @brief 隠したサブウィンドウを、メニューで出したサブウィンドウとして扱うのをやめる
 * @param win 隠したウィンドウ
 * @details 閉じるボタンやショートカットで隠して出し直したときは、メニューで出したものではないので、入力をメニューへ回さない
 */
void forget_shown_subwindow(Window win)
{
    auto &menu_window = settings_menu;
    if (menu_window.shown_subwindow != win) {
        return;
    }

    menu_window.shown_subwindow = None;
    menu_window.returns_focus = false;
}

/*!
 * @brief 設定のメニューのウィンドウに届いたイベントを扱う
 * @param ev イベント
 */
void handle_settings_menu_event(const XEvent &ev)
{
    switch (ev.type) {
    case KeyRelease:
        last_key_release = std::make_pair(ev.xkey.keycode, ev.xkey.time);
        return;
    case KeyPress:
        // 閉じる前に溜まっていたキー (Esc の直後の Enter など) で、閉じたメニューを操作しない
        if (!settings_menu.is_open) {
            return;
        }

        // メニューにキーが届いたので、このあと出したサブウィンドウへ入力が移っても戻さない (利用者が自分で移したもの)
        settings_menu.shown_subwindow = None;
        settings_menu.returns_focus = false;
        handle_settings_menu_key(ev.xkey);
        return;
    case Expose: {
        const auto restore = keep_current_infos();
        Infowin_set(settings_menu.win.get());
        Infowin_present_area(ev.xexpose.x, ev.xexpose.y, ev.xexpose.width, ev.xexpose.height);
        return;
    }
    case ClientMessage:
        if ((ev.xclient.message_type == xa_wm_protocols) && (static_cast<Atom>(ev.xclient.data.l[0]) == xa_delete_window)) {
            close_settings_menu();
        }

        return;
    default:
        return;
    }
}
}

static char force_lower(char a)
{
    return isupper(a) ? tolower(a) : a;
}

/*!
 * @brief ターミナルを閉じるときに、ウィンドウの設定を保存してすべてのウィンドウと X の資源を解放する
 * @details quit() から呼ばれる。どのターミナルから呼ばれても、すべてのターミナルを一度に片付ける
 */
static void game_term_nuke_x11(term_type *)
{
    // ウィンドウの位置を X サーバに問い合わせるので、ウィンドウを消す前に書き戻す
    save_settings();

    for (auto i = 0; i < MAX_TERM_DATA; i++) {
        infofnt *ifnt = data[i].fnt.get();
        infowin *iwin = data[i].win.get();
        if (ifnt) {
            Infofnt_close(*ifnt);
        }
#ifdef USE_XIM
        if (iwin && iwin->xic) {
            XDestroyIC(iwin->xic);
        }
#endif
#ifdef USE_XFT
        if (iwin && iwin->draw) {
            XftDrawDestroy(iwin->draw);
        }
#endif
        if (iwin && (iwin->drawable != None)) {
            XFreePixmap(Metadpy->dpy, iwin->drawable);
        }
        free_tiles(data[i]);
        angband_terms[i] = nullptr;
    }

    if (use_music) {
        unix_music::stop_music();
    }

    if (use_sound) {
        unix_sound::finalize_sound();
    }

#ifdef USE_XIM
    if (Metadpy->xim) {
        XCloseIM(Metadpy->xim);
    }
    XUnregisterIMInstantiateCallback(Metadpy->dpy, NULL, NULL, NULL, IMInstantiateCallback, NULL);
#endif
    XCloseDisplay(Metadpy->dpy);
}

/*!
 * @brief ターミナルのウィンドウを作って初期化する
 * @param td ターミナルのデータ
 * @param i ターミナルの番号
 * @param font フォントの名前
 * @param ws ウィンドウの配置
 * @return 常に 0。フォントを読めないときなどは終了する
 */
static errr term_data_init(term_data &td, int i, std::string_view font, const X11WindowLayout &ws, bool visible)
{
    auto *const t = &td.t;

    const concptr name = angband_term_name[i];

    XClassHint *ch;

    char res_name[20];
    char res_class[20];

#ifdef USE_XIM
    XWMHints *wh;
#endif

    // 位置は x と y の両方が指定されたときだけ決める
    const auto has_position = ws.x && ws.y;
    const auto x_pos = ws.x.value_or(-1);
    const auto y_pos = ws.y.value_or(-1);

    td.fnt = std::make_unique<infofnt>();
    Infofnt_set(td.fnt.get());
    if (const auto opened = Infofnt_init_data(font); !opened) {
        quit(opened.error());
    }

    const auto num = ((i == 0) ? 1024 : 16);
    const auto wid = ws.cols * td.fnt->wid + ws.inner_border_x * 2;
    const auto hgt = ws.rows * td.fnt->hgt + ws.inner_border_y * 2;
    td.win = std::make_unique<infowin>();
    Infowin_set(td.win.get());
    Infowin_init_top(x_pos, y_pos, wid, hgt, 0, Metadpy->fg, Metadpy->bg);

    // 入力が移ったことは、入力メソッドのほかに、メニューで出したサブウィンドウからメニューへ入力を戻すのにも使う
    Infowin_set_mask(static_cast<uint32_t>(ExposureMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask | PointerMotionMask | ButtonPressMask | ButtonReleaseMask | FocusChangeMask));

    Infowin_set_name(name);
    Infowin->ox = static_cast<int16_t>(ws.inner_border_x);
    Infowin->oy = static_cast<int16_t>(ws.inner_border_y);
    ch = XAllocClassHint();

    if (ch == nullptr) {
        quit("XAllocClassHint failed");
    }

    strcpy(res_name, name);
    res_name[0] = force_lower(res_name[0]);
    ch->res_name = res_name;

    strcpy(res_class, "Angband");
    ch->res_class = res_class;

    XSetClassHint(Metadpy->dpy, Infowin->win, ch);
    XFree(ch);
    set_size_hints(td);

    const auto position = has_position ? tl::make_optional(std::make_pair(x_pos, y_pos)) : tl::nullopt;
    set_position_hint(td, position);
    // 出し直すときの位置と大きさは、画面の外の位置を捨てて重ねた設定の値から始める
    td.visible = visible;
    td.restore_position = position;
    td.normal_size = std::make_pair(ws.cols, ws.rows);
    if (visible) {
        Infowin_map();
    }

#ifdef USE_XIM
    wh = XAllocWMHints();
    if (wh == nullptr) {
        quit("XAllocWMHints failed");
    }
    wh->flags = InputHint;
    wh->input = True;
    XSetWMHints(Metadpy->dpy, Infowin->win, wh);
    XFree(wh);
#endif

    term_init(t, ws.cols, ws.rows, num);
    t->soft_cursor = true;
    t->attr_blank = TERM_WHITE;
    t->char_blank = ' ';
    t->frontend = x11_terminal_operations(i);
    t->data = &td;
    term_activate(t);

    // term_activate() は表示しているものとみなすので、隠すウィンドウは描画を止める。出したときの MapNotify で描く
    if (!visible) {
        t->mapped_flag = false;
    }

    return 0;
}

void X11TerminalOperations::nuke(term_type &term)
{
    game_term_nuke_x11(&term);
}

int X11TerminalOperations::request(TerminalRequest tr, int value)
{
    return game_term_request_x11(tr, value);
}

void X11TerminalOperations::draw_cursor(int column, int row)
{
    game_term_curs_x11(column, row);
}

void X11TerminalOperations::draw_big_cursor(int column, int row)
{
    game_term_bigcurs_x11(column, row);
}

void X11TerminalOperations::wipe(int column, int row, int cell_count)
{
    game_term_wipe_x11(column, row, cell_count);
}

void X11TerminalOperations::draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text)
{
    game_term_text_x11(column, row, cell_count, color, text);
}

void X11TerminalOperations::draw_tile(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
    const std::vector<uint8_t> &background_attributes, std::string_view background_characters)
{
    switch (this->pict_kind) {
    case PictKind::TILE:
        game_term_pict_x11(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
        return;
    case PictKind::ORIGINAL32:
        game_term_pict_original32_x11(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
        return;
    case PictKind::NONE:
        return;
    }
}

namespace {
#ifdef USE_XFT
/*!
 * @brief fontconfig にそのファミリのフォントがあるかを調べる
 * @param family ファミリ名
 * @return そのファミリ名を持つフォントが 1 つでもあれば true
 */
bool has_fonts_of_family(const FcChar8 *family)
{
    auto *const query = FcPatternBuild(nullptr, FC_FAMILY, FcTypeString, family, nullptr);
    auto *const object_set = FcObjectSetBuild(FC_FAMILY, nullptr);
    auto *const fonts = FcFontList(nullptr, query, object_set);
    const auto found = (fonts != nullptr) && (fonts->nfont > 0);
    if (fonts != nullptr) {
        FcFontSetDestroy(fonts);
    }

    FcObjectSetDestroy(object_set);
    FcPatternDestroy(query);
    return found;
}

/*!
 * @brief 汎用のファミリ (monospace など) の名前かを調べる
 * @param name ファミリ名
 * @return 汎用のファミリなら true
 */
bool is_generic_family(const FcChar8 *name)
{
    constexpr std::array<std::string_view, 8> generic_families{ "monospace", "mono", "sans-serif", "sans", "serif", "system-ui", "cursive", "fantasy" };
    return std::ranges::any_of(generic_families, [name](std::string_view generic) {
        return FcStrCmpIgnoreCase(name, reinterpret_cast<const FcChar8 *>(generic.data())) == 0;
    });
}

/*!
 * @brief 置き換えの規則を当てたファミリの並びに、別名として使えるファミリがあるかを調べる
 * @param requested 指定したフォントのパターン
 * @param substituted 指定したフォントのパターンに置き換えの規則を当てたもの
 * @return 汎用のファミリかフォントのあるファミリが、別名の範囲にあれば true
 * @details prefer の別名は要求の前に足され、結び付きが weak のこともある。
 * どのフォントにも当たらないファミリへの汎用のファミリは、末尾に weak で足される。
 * そのため、最後の要求のファミリまではすべての値を、その後ろは weak の値の手前までを調べる
 */
bool has_aliased_family(FcPattern *requested, FcPattern *substituted)
{
    FcPatternIter iter;
    if (!FcPatternFindIter(substituted, &iter, FC_FAMILY)) {
        return false;
    }

    const auto is_requested = [requested](const FcChar8 *name) {
        FcChar8 *requested_family;
        for (int i = 0; FcPatternGetString(requested, FC_FAMILY, i, &requested_family) == FcResultMatch; i++) {
            if (FcStrCmpIgnoreCase(name, requested_family) == 0) {
                return true;
            }
        }

        return false;
    };
    const auto count = FcPatternIterValueCount(substituted, &iter);
    std::vector<std::pair<const FcChar8 *, FcValueBinding>> candidates;
    auto last_requested = -1;
    for (int i = 0; i < count; i++) {
        FcValue value;
        FcValueBinding binding;
        if ((FcPatternIterGetValue(substituted, &iter, i, &value, &binding) != FcResultMatch) || (value.type != FcTypeString)) {
            continue;
        }

        if (is_requested(value.u.s)) {
            last_requested = static_cast<int>(candidates.size());
        }

        candidates.emplace_back(value.u.s, binding);
    }

    for (const auto &[index, candidate] : std::views::zip(std::views::iota(0), candidates)) {
        const auto &[name, binding] = candidate;
        if ((index > last_requested) && (binding == FcValueBindingWeak)) {
            return false;
        }

        if (is_generic_family(name) || has_fonts_of_family(name)) {
            return true;
        }
    }

    return false;
}

/*!
 * @brief TrueType フォントの名前のファミリが、この環境で使えるかを調べる
 * @param font_name フォントの名前 (fontconfig の書式。ファミリはカンマで複数書ける)
 * @return ファミリの指定が無い、または指定したファミリとその別名の中に、汎用のファミリ (monospace など) か
 * フォントのあるファミリが 1 つでもあるときは true
 * @details XftFontOpenName は、ファミリが無くても近いフォントを選んで成功するので、開けたかどうかでは消えたフォントに気づけない。
 * 指定したファミリに無いときは、指定した名前のパターンに置き換えの規則を当てて別名を調べる
 */
bool has_font_family(const std::string &font_name)
{
    auto *const requested = FcNameParse(reinterpret_cast<const FcChar8 *>(font_name.data()));
    if (requested == nullptr) {
        return false;
    }

    const auto destroy_requested = util::make_finalizer([requested] { FcPatternDestroy(requested); });
    FcChar8 *family;
    auto family_count = 0;
    for (; FcPatternGetString(requested, FC_FAMILY, family_count, &family) == FcResultMatch; family_count++) {
        // 汎用のファミリは置き換えの規則で別の名前 (sans → sans-serif など) に替わることがあるので、置き換える前に見る
        if (is_generic_family(family) || has_fonts_of_family(family)) {
            return true;
        }
    }

    if (family_count == 0) {
        return true;
    }

    // 別名の規則はスタイルなどほかの属性も条件にできるので、指定した名前の属性をすべて残して置き換える
    auto *const substituted = FcPatternDuplicate(requested);
    const auto destroy_substituted = util::make_finalizer([substituted] { FcPatternDestroy(substituted); });
    FcConfigSubstitute(nullptr, substituted, FcMatchPattern);
    return has_aliased_family(requested, substituted);
}
#endif

/*!
 * @brief フォントを開けるかを確かめる
 * @param name フォントの名前
 * @return 使う種類 (TrueType かビットマップか) のフォントとして開ければ true。TrueType フォントは、指定したファミリがこの環境で使えることも確かめる
 */
bool can_open_font(std::string_view name)
{
    if (name.empty()) {
        return false;
    }

    const std::string font_name(name);
#ifdef USE_XFT
    if (use_xft_runtime) {
        if (!has_font_family(font_name)) {
            return false;
        }

        auto *const info = XftFontOpenName(Metadpy->dpy, XScreenNumberOfScreen(Metadpy->screen), font_name.data());
        if (info == nullptr) {
            return false;
        }

        XftFontClose(Metadpy->dpy, info);
        return true;
    }
#endif

    // Infofnt_prepare_fontset() と同じく、フォントを 1 つも含まないフォントセットは使えない
    const auto probe = probe_font_set(font_name);
    return probe && (probe->font_count > 0);
}

/*!
 * @brief ターミナルのフォントを決める
 * @param term_index ターミナルの番号
 * @param file_term 設定ファイルのターミナルの設定
 * @param environment_term 環境変数のターミナルの設定
 * @param visible ウィンドウを表示するか
 * @param fallback_font 隠すウィンドウのフォントを開けないときに使うフォント (メインのウィンドウのフォント)
 * @return フォントの名前と、設定ファイルのフォントを書き換えないか (開けずに別のフォントにしたとき true)
 * @details 表示するウィンドウの環境変数のフォントは、開けなければ終了する。
 * 設定ファイルのフォントは、アンインストールなどで開けなくなっても起動できるよう、警告して既定のフォントにする。
 * 隠すウィンドウは、以前は作らなかったターミナルのフォントで起動できなくならないよう、開けないフォントを警告して fallback_font にする
 */
std::pair<std::string, bool> choose_font(int term_index, const X11TermSettings &file_term, const X11TermSettings &environment_term, bool visible, std::string_view fallback_font)
{
    const auto checked_for_hidden = [&](std::string font, bool keeps_saved_font) -> std::pair<std::string, bool> {
        if (visible || can_open_font(font)) {
            return { std::move(font), keeps_saved_font };
        }

        fmt::println(stderr, "Cannot open the font \"{}\" for the hidden window {}. Using the font of the main window.", font, term_index);
        return { std::string(fallback_font), true };
    };

    const auto &environment_font = font_slot(environment_term, use_xft_runtime);
    if (environment_font) {
        return checked_for_hidden(*environment_font, false);
    }

    const auto &file_font = font_slot(file_term, use_xft_runtime);
    if (!file_font) {
        return checked_for_hidden(default_font(term_index), false);
    }

    if (can_open_font(*file_font)) {
        return { *file_font, false };
    }

    fmt::println(stderr, "Cannot open the font \"{}\" in the X11 settings file. Using the default font.", *file_font);
    return checked_for_hidden(default_font(term_index), true);
}

/*!
 * @brief 共通のフォントを決める
 * @param file_fonts 設定ファイルの共通のフォント
 * @return 共通のフォント。設定ファイルのフォントを開けないときは、警告して既定のフォントにし、設定ファイルのフォントを書き換えない
 */
ChosenFont choose_common_font(const X11FontNames &file_fonts)
{
    const auto &file_font = font_slot(file_fonts, use_xft_runtime);
    auto chosen = saved_font_or_default(file_font, default_common_font());
    if (chosen.keeps_saved_font) {
        fmt::println(stderr, "Cannot open the common font \"{}\" in the X11 settings file. Using the default font.", *file_font);
    }

    return chosen;
}

//! ターミナルのフォントを決めた結果
struct TermFontChoice {
    std::string font; //!< フォントの名前
    bool keeps_saved_font; //!< 設定ファイルのフォントと、共通のフォントを使うかを書き換えないか
    bool uses_common_font; //!< 共通のフォントを使うか
    bool awaits_common_font = false; //!< 共通のフォントを使う設定だが、開けずに代わりのフォントにしたか
};

/*!
 * @brief ターミナルのフォントを、共通のフォントを使うかも含めて決める
 * @param term_index ターミナルの番号
 * @param file_term 設定ファイルのターミナルの設定
 * @param environment_term 環境変数のターミナルの設定
 * @param visible ウィンドウを表示するか
 * @param fallback_font 隠すウィンドウのフォントを開けないときに使うフォント (メインのウィンドウのフォント)
 * @return 決めた結果。共通のフォントを使わないターミナルは choose_font() で決める
 * @details 隠すウィンドウで共通のフォントを開けないときは fallback_font にし、共通のフォントを使う設定は書き換えない
 */
TermFontChoice choose_term_font(int term_index, const X11TermSettings &file_term, const X11TermSettings &environment_term, bool visible, std::string_view fallback_font)
{
    if (!X11SettingsResolver::uses_common_font(file_term, environment_term, has_own_default_font(term_index))) {
        auto [font, keeps_saved_font] = choose_font(term_index, file_term, environment_term, visible, fallback_font);
        return { .font = std::move(font), .keeps_saved_font = keeps_saved_font, .uses_common_font = false };
    }

    if (visible || can_open_font(common_font.name)) {
        return { .font = common_font.name, .keeps_saved_font = false, .uses_common_font = true };
    }

    fmt::println(stderr, "Cannot open the common font \"{}\" for the hidden window {}. Using the font of the main window.", common_font.name, term_index);
    return { .font = std::string(fallback_font), .keeps_saved_font = true, .uses_common_font = false, .awaits_common_font = true };
}

/*!
 * @brief 設定ファイルの位置のうち、画面の外のものを取り消す
 * @param settings 設定ファイルの設定
 * @details 左上が画面 (ルートウィンドウ) の外なら、位置を指定しないものとする。モニタを外したときなどに、見えない位置へ置かないため。
 * 環境変数で明示した位置は、画面の外でもそのまま使うので、重ねる前の設定ファイルの層だけを正す。
 * 大きさの違うモニタを並べたときの、ルートウィンドウの中でどのモニタにも映らない領域は扱わない (XRandR に頼らないため)
 */
void forget_offscreen_positions(X11Settings &settings)
{
    const auto [screen_width, screen_height] = get_screen_size();
    for (auto &term : settings.terms) {
        if (term.x && term.y && ((*term.x >= screen_width) || (*term.y >= screen_height))) {
            term.x = tl::nullopt;
            term.y = tl::nullopt;
        }
    }
}
}

/*!
 * @brief X11 版のフロントエンドを初期化する
 * @param argc 引数の数
 * @param argv 引数 ("--" より後ろの、X11 版のオプション)
 * @return X に接続できなければ -1、それ以外は 0
 * @details ウィンドウの設定は、設定ファイル (x11.json) < 環境変数 < コマンドライン の順に重ねて決める。
 * タイル・効果音・BGM は、設定ファイルと、本体と X11 版のコマンドラインで決める
 */
errr init_x11(int argc, char *argv[])
{
    int i;
    concptr dpy_name = "";
    X11Settings command_line_settings;

    for (i = 1; i < argc; i++) {
        if (prefix(argv[i], "-d")) {
            dpy_name = &argv[i][2];
            continue;
        }

        if (streq(argv[i], "-ft")) {
#ifdef USE_XFT
            command_line_settings.use_truetype = true;
#else
            plog("TrueType fonts are not available in this build");
#endif
            continue;
        }

        if (streq(argv[i], "-fb")) {
            command_line_settings.use_truetype = false;
            continue;
        }

        if (prefix(argv[i], "-s")) {
            smoothRescaling = false;
            continue;
        }

        if (prefix(argv[i], "-a")) {
            command_line_settings.graphics = X11Graphics::ADAM_BOLT;
            continue;
        }

        if (prefix(argv[i], "-o")) {
            command_line_settings.graphics = X11Graphics::ORIGINAL;
            continue;
        }

        if (prefix(argv[i], "-t")) {
            command_line_settings.graphics = X11Graphics::ORIGINAL_TERRAIN;
            continue;
        }

        if (prefix(argv[i], "-z")) {
            command_line_settings.double_map_size = true;
            continue;
        }

        if (prefix(argv[i], "-b")) {
            command_line_settings.bigtile = true;
            continue;
        }

        if (prefix(argv[i], "-n")) {
            command_line_settings.term_count = std::clamp(atoi(&argv[i][2]), 1, MAX_TERM_DATA);
            continue;
        }

        if (prefix(argv[i], "--")) {
            continue;
        }

        plog(fmt::format("Ignoring option: {}", argv[i]));
    }

#ifdef USE_LOCALE

#ifdef JP
    setlocale(LC_ALL, "");

#ifdef DEFAULT_LOCALE
    if (!strcmp(setlocale(LC_ALL, nullptr), "C")) {
        fmt::println("try default locale \"{}\"", DEFAULT_LOCALE);
        setlocale(LC_ALL, DEFAULT_LOCALE);
    }
#endif

    if (!strcmp(setlocale(LC_ALL, nullptr), "C")) {
        fmt::println("WARNING: Locale is not supported. Non-english font may be displayed incorrectly.");
    }

    if (!XSupportsLocale()) {
        fmt::println("can't support locale in X");
        setlocale(LC_ALL, "C");
    }
#else
    setlocale(LC_ALL, "C");
#endif /* JP */

#endif /* USE_LOCALE */

    if (Metadpy_init_name(dpy_name)) {
        return -1;
    }

    // 設定は 設定ファイル < 環境変数 < コマンドライン の順に重ねる
    auto loaded_settings = X11SettingsFile::load(settings_file_path());
    if (!loaded_settings) {
        fmt::println(stderr, "{}", loaded_settings.error());
    }

    auto file_settings = loaded_settings.value_or(X11Settings{});
    forget_offscreen_positions(file_settings);
#ifdef USE_XFT
    const auto has_environment_font = X11SettingsResolver::has_environment_font(lookup_environment);
    use_xft_runtime = X11SettingsResolver::resolve_use_truetype(file_settings, command_line_settings, has_environment_font, true);
    // 環境変数のために保存した種類を使わなかったときは、次の起動のために保存した種類を残す
    saves_font_type = !has_environment_font || command_line_settings.use_truetype.has_value();
#endif
    const auto environment_settings = X11SettingsResolver::read_environment(lookup_environment, use_xft_runtime);
    add_main_command_line_settings(command_line_settings);
    const auto settings = X11SettingsResolver::overlay(X11SettingsResolver::overlay(file_settings, environment_settings), command_line_settings);
    // フォントの幅 (ビッグタイルなら 2 倍) を決める前に、タイルの設定を決める
    apply_graphics_and_sound(settings);
    const auto visible = X11SettingsResolver::visibility(settings, 3);

    xor_ = std::make_unique<infoclr>();
    Infoclr_set(xor_.get());
    Infoclr_init_ppn(Metadpy->fg, Metadpy->bg, "xor", 0);
    for (i = 0; i < 256; ++i) {
        Pixell pixel;
        clr[i] = std::make_unique<infoclr>();
        Infoclr_set(clr[i].get());
        color_table[i][0] = angband_color_table[i][0];
        color_table[i][1] = angband_color_table[i][1];
        color_table[i][2] = angband_color_table[i][2];
        color_table[i][3] = angband_color_table[i][3];
        pixel = ((i == 0) ? Metadpy->bg : Metadpy->fg);
        if (Metadpy->color) {

#ifdef USE_XFT
            XftColor c = create_pixel(Metadpy->dpy, color_table[i][1], color_table[i][2], color_table[i][3]);
            pixel.xft = c;
            pixel.pixel = static_cast<uint32_t>(c.pixel);
#else
            pixel.pixel = create_pixel(Metadpy->dpy, color_table[i][1], color_table[i][2], color_table[i][3]);
#endif
        }

        Infoclr_init_ppn(pixel, Metadpy->bg, "cpy", 0);
    }

    set_atoms();
    common_font = choose_common_font(file_settings.common_font);
    // サブウィンドウは隠すものも作っておき、起動した後に出し直せるようにする
    for (i = 0; i < MAX_TERM_DATA; i++) {
        auto &td = data[i];
        // メインのウィンドウは常に表示するので、代わりのフォントは使わない
        const auto fallback_font = (i == 0) ? std::string_view{} : std::string_view(data[0].fnt->name);
        const auto choice = choose_term_font(i, file_settings.terms[i], environment_settings.terms[i], visible[i], fallback_font);

        term_data_init(td, i, choice.font, X11SettingsResolver::layout(settings.terms[i], i == 0), visible[i]);
        td.keeps_saved_font = choice.keeps_saved_font;
        td.uses_common_font = choice.uses_common_font;
        td.awaits_common_font = choice.awaits_common_font;
        set_wm_protocols(td.win->win);
        angband_terms[i] = game_term;
    }

    // ターミナルを作り終えたら、終了時に設定ファイルへ書き戻す。設定ファイルを読めなかったときは、手で編集した中身を消さないよう書き戻さない
    if (loaded_settings) {
        settings_to_save = std::move(*loaded_settings);
    }

    Infowin_set(data[0].win.get());
    Infowin_raise();
    term_activate(&data[0].t);

#ifdef USE_XIM
    {
        char *p;
        p = XSetLocaleModifiers("");
        if (!p || !*p) {
            p = XSetLocaleModifiers("@im=");
        }
    }
    XRegisterIMInstantiateCallback(Metadpy->dpy, nullptr, nullptr, nullptr, IMInstantiateCallback, nullptr);
#endif

    if (arg_sound) {
        init_sound();
    }
    use_music = arg_music;

    const auto graphics = x11_graphics(arg_graphics);
    if (graphics != X11Graphics::NONE) {
        // 読めなければ文字で描き、求めた種類は設定ファイルに残す
        if (const auto changed = change_tiles(graphics, needs_bigtile(graphics)); !changed) {
            plog(changed.error());
        }
    }

    return 0;
}

#endif /* USE_X11 */
