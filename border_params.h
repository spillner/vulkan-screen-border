/*
 * Copyright © 2025 by Brent Spillner
 * Derived from code copyright © 2019 Intel Corporation
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */

#ifndef BORDER_PARAMS_H
#define BORDER_PARAMS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#define BORDER_PARAMS                               \
   BORDER_PARAM_BOOL(active)                        \
   BORDER_PARAM_CUSTOM(thickness)                   \
   BORDER_PARAM_CUSTOM(color)                       \
   BORDER_PARAM_BOOL(help)

struct border_params {
   bool active;
   unsigned thickness;
   uint32_t color;         // Notionally RGBA; note that literal ImGui format on a little-endian (x86) machine will be 0xABGR
   const char *color_name; // Saved by parse_color() in case it's ever needed for debugging
   bool help;
};

const extern char *border_param_names[];

void parse_border_env(struct border_params *params,
                       const char *env);

#ifdef __cplusplus
}
#endif

#endif /* BORDER_PARAMS_H */
