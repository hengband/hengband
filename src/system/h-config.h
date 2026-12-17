/*!
 * @file h-config.h
 * @date 2026/12/18
 * @author Habu
 * @brief OSごとの差異を吸収してコンパイルするためのプリプロ群
 * @details The most basic "include" file.
 * This file simply includes other low level header files.
 * Copyright (c) 1997 Ben Harrison, James E. Wilson, Robert A. Koeneke
 */

#pragma once

// @todo このアドレスもそろそろ変えた方が良い気がする.
// そもそもこのご時世にメールによる連絡を試みるか？
constexpr auto MAINTAINER = "echizen@users.sourceforge.jp";

// clang-format off

/*
 * @details
 * 日本語版の内部の文字コードは UTF-8 とする.
 * Unix系は、マルチユーザ対応としてSET_UIDを定義する.
 * フォントやデフォルトのlibパス等も定義する.
 * HAVE_CONFIG_Hは、autoconfによりコンパイラスイッチ「-DHAVE_CONFIG_H」が付加される.
 */
#undef PATH_SEP
#ifdef _WIN32
  #define PATH_SEP "\\"
#else
  #define PATH_SEP "/"
  #define SET_UID
  #define PRIVATE_USER_PATH "~/.angband"
  #define SAVEFILE_USE_UID
  
  #if !defined(HAVE_CONFIG_H)
    #define HAVE_USLEEP
  #endif
  
  #define SAFE_SETUID
  /* Pick up system's definition of _POSIX_SAVED_IDS. */
  #include <unistd.h>
  #ifdef _POSIX_SAVED_IDS
    #define SAFE_SETUID_POSIX
  #endif
  
  #ifndef DEFAULT_LIB_PATH
    #define DEFAULT_LIB_PATH "./lib/"
  #endif
  
  #ifdef JP
    #define DEFAULT_X11_FONT_BMP "12x24,-*-*-medium-r-normal--24-*-*-*-*-*-jisx0208.1983-0"
    #define DEFAULT_X11_FONT_BMP_SUB "8x16,-*-*-medium-r-normal--16-*-*-*-*-*-jisx0208.1983-0"
    #define DEFAULT_X11_FONT_BMP_MENU DEFAULT_X11_FONT_BMP_SUB
  #else
    #define DEFAULT_X11_FONT_BMP "-*-*-medium-r-normal--24-*-*-*-*-*-iso8859-1"
    #define DEFAULT_X11_FONT_BMP_SUB "-*-*-medium-r-normal--16-*-*-*-*-*-iso8859-1"
    #define DEFAULT_X11_FONT_BMP_MENU "-*-*-medium-r-normal--16-*-*-*-c-*-iso8859-1"
  #endif
  
  #ifdef USE_XFT
    #ifdef JP
      #define DEFAULT_X11_FONT_TRUETYPE "monospace:size=24:lang=ja:spacing=90"
      #define DEFAULT_X11_FONT_TRUETYPE_SUB "sans:size=12:lang=ja"
      #define DEFAULT_X11_FONT_TRUETYPE_MENU "monospace:size=12:lang=ja:spacing=90"
    #else
      #define DEFAULT_X11_FONT_TRUETYPE "monospace:size=24:lang=en:spacing=90"
      #define DEFAULT_X11_FONT_TRUETYPE_SUB "sans:size=12:lang=en"
      #define DEFAULT_X11_FONT_TRUETYPE_MENU "monospace:size=12:lang=en:spacing=90"
    #endif
  #endif
  
  #ifndef HAVE_CONFIG_H
    #ifdef JP
    #define USE_XIM
    #endif
  
    #if defined(USE_XIM)
    #define USE_LOCALE
    #endif
  #endif
#endif

// clang-format on
