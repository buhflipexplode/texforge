/* SPDX-License-Identifier: 0BSD */
/*
 * Feature-test macro.  Every source file includes this header before any
 * system header so that POSIX.1-2008 interfaces are declared in strict C99
 * mode.  No GNU extensions are requested.
 */
#ifndef TEXFORGE_POSIX_H
#define TEXFORGE_POSIX_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#endif
