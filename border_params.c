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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

#include "border_params.h"

#include "util/os_socket.h"
#include "util/u_endian.h"

static const char *module_name = "VkLayer_MESA_screen_border";

typedef uint32_t color_value;

const color_value default_border_color = 0xFFFFFFFF;  // White, for compatibility with Sinden by default
const color_value placeholder_color = 0xFF5F15FF;     // Safety orange so parser errors stand out

struct color_mapping { color_value rgba; const char *name; };
static struct color_mapping color_map[] = {
  { 0x000000FF, "black" },
  { 0xFFFFFFFF, "white" },
  { 0xFF0000FF, "red" },
  { 0x00FF00FF, "green" },
  { 0x0000FFFF, "blue" },
  { 0xFFFF00FF, "yellow" },
  { 0xFF00FFFF, "purple" },
  { 0x00FFFFFF, "cyan" },
  { 0xFF5400FF, "orange" },

  { 0xC04040FF, "lightred" },
  { 0xC04040FF, "pink" },
  { 0x40C040FF, "lightgreen" },
  { 0x4040C0FF, "lightblue" },
  { 0xC0C040FF, "lightyellow" },
  { 0xC040C0FF, "lightpurple" },
  { 0x40C0C0FF, "lightcyan" },
  { 0xF98900FF, "lightorange" },

  { 0x800000FF, "darkred" },
  { 0x008000FF, "darkgreen" },
  { 0x000080FF, "darkblue" },
  { 0x404000FF, "darkyellow" },
  { 0x400040FF, "darkpurple" },
  { 0x004040FF, "darkcyan" },
  { 0xCB7034FF, "darkorange" },
  { 0x808080FF, "gray" },
  { 0x202020FF, "darkgray" },
  { 0xC0C0C0FF, "lightgray" },

  /* Things we forgot to specify in the Treaty of Paris */
  { 0x808080FF, "grey" },
  { 0x202020FF, "darkgrey" },
  { 0xC0C0C0FF, "lightgrey" },

  /* Passing alpha==0 causes a segfault inside ImGui, so use 1 */
  { 0xFFFFFF01, "clear" },
  { 0xFFFFFF01, "transparent" }
};

/* Adapt from RGBA literals to ImGui's internal representation */
#if UTIL_ARCH_LITTLE_ENDIAN
  /* Second-leftmost set of parentheses inside each macro serves only to suppress GCC 15 warnings */
  #define SWIZZLE16(X) (((X) >> 8 & 0xFF) | ((X) & 0xFF) << 8)
  #define SWIZZLE32(X) (SWIZZLE16((X) >> 16) | SWIZZLE16(X) << 16)
  #define SWIZZLE_COLOR(X) SWIZZLE32(X)
#else
  #define SWIZZLE_COLOR(X) (X)
#endif



static color_value parse_color(const char *str, struct border_params *params)
{
   if (!str || !str[0]) {
       params->color_name = strdup("(empty string provided)");
       return SWIZZLE_COLOR(placeholder_color);
   } else if (isdigit(str[0])) {
       // Accept decimal, octal, or 0x-format hexdecimal
       params->color_name = strdup(str);
       return (color_value) SWIZZLE_COLOR(strtoul(str, NULL, 0));
   } else {
       int i;

       for (i = 0; i < sizeof(color_map) / sizeof(color_map[0]); i++)
           if (!strcasecmp(str, color_map[i].name)) {
               params->color_name = strdup(str);
               return SWIZZLE_COLOR(color_map[i].rgba);
           }

       fprintf(stderr, "%s: Color name '%s' unrecognized, applying default color\n", module_name, str);
       params->color_name = malloc(strlen(str) + 22);
       if (params->color_name)
           snprintf((char *) params->color_name, strlen(str) + 22, "Unrecognized color: %s", str);
       return SWIZZLE_COLOR(placeholder_color);
   }
}


static bool parse_bool(const char *str)
{
   if (!strcasecmp(str, "true") || !strcasecmp(str, "yes") || !strcasecmp(str, "on") || !strncasecmp(str, "enable", 6))
       return true;
   else if (!strcasecmp(str, "false") || !strcasecmp(str, "no") || !strcasecmp(str, "off") || !strncasecmp(str, "disable", 7))
       return false;
   else
       return strtol(str, NULL, 0) != 0;
}


static uint32_t parse_uint32(const char *str)
{
   return (uint32_t) strtoul(str, NULL, 0);
}

#define parse_thickness(s, p) parse_uint32(s)


static bool parse_help(const char *str)
{
   fprintf(stderr, "Screen border overlay parameters using VK_LAYER_MESA_BORDER_CONFIG=\n");
#define BORDER_PARAM_BOOL(name)                \
   fprintf(stderr, "\t%s=0|1|true|false|on|off|yes|no|enable(d)|disable(d)\n", #name);
#define BORDER_PARAM_CUSTOM(name)
   BORDER_PARAMS
#undef BORDER_PARAM_BOOL
#undef BORDER_PARAM_CUSTOM
   fprintf(stderr, "\tthickness=pixels\n");
   fprintf(stderr, "\tcolor=(RGBA value or common name)\n");

   return true;
}


static bool is_delimiter(char c)
{
   return c == 0 || c == ',' || c == ':' || c == ';' || c == '=';
}


static int parse_string(const char *s, char *out_param, char *out_value)
{
   int i = 0;

   for (; !is_delimiter(*s); s++, out_param++, i++)
      *out_param = *s;

   *out_param = 0;

   if (*s == '=') {
      s++;
      i++;
      for (; !is_delimiter(*s); s++, out_value++, i++)
         *out_value = *s;
   } else
      *(out_value++) = '1';
   *out_value = 0;

   if (*s && is_delimiter(*s)) {
      s++;
      i++;
   }

   if (*s && !i) {
      fprintf(stderr, "mesa-vk-screen-border: syntax error: unexpected '%c' (%i) while parsing a string\n", *s, *s);
      fflush(stderr);
   }

   return i;
}


const char *border_param_names[] = {
#define BORDER_PARAM_BOOL(name) #name,
#define BORDER_PARAM_CUSTOM(name) #name,
   BORDER_PARAMS
#undef BORDER_PARAM_BOOL
#undef BORDER_PARAM_CUSTOM
};


void parse_border_env(struct border_params *params, const char *env)
{
   uint32_t num;
   char key[256], value[256];

   memset(params, 0, sizeof(*params));
   params->active = true;
   params->thickness = 10;
   params->color = default_border_color;

   if (!env)
      return;

   while ((num = parse_string(env, key, value)) != 0) {
      env += num;

#define BORDER_PARAM_BOOL(name)                                        \
      if (!strcmp(#name, key)) {                                       \
         params->name = parse_bool(value);                             \
         continue;                                                     \
      }
#define BORDER_PARAM_CUSTOM(name)                                      \
      if (!strcmp(#name, key)) {                                       \
         params->name = parse_##name(value, params);                   \
         continue;                                                     \
      }
      BORDER_PARAMS
#undef BORDER_PARAM_BOOL
#undef BORDER_PARAM_CUSTOM
      fprintf(stderr, "Unknown option '%s'\n", key);
   }
}
