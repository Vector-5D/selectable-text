// SPDX-License-Identifier: MIT
//
// selectable_text.h - single-header CLI selectable text library for C
//
// Copyright (c) 2026 Vector-5D
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#ifndef SELECTABLE_TEXT_H
#define SELECTABLE_TEXT_H

// INCLUDES

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
    #include <windows.h>
    #include <conio.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif

// TYPES

typedef enum st_key {
    ST_KEY_ENTER = '\n',
    ST_KEY_UP = 1001,
    ST_KEY_DOWN = 1002,
    ST_KEY_RIGHT = 1003,
    ST_KEY_LEFT = 1004,
} st_key_t;

typedef struct st_action {
    size_t start_pos;
    size_t end_pos;
} st_action_t;

typedef struct st_actions {
    struct st_action* items;
    size_t count;
    size_t capacity;
} st_actions_t;

typedef struct selectable_text {
    char *fmt_text;
    char *text;
    size_t count;
    struct st_actions actions;
} selectable_text_t;

// PUBLIC API

static inline int st_load_fmt_string(
    const char *fmt,
    selectable_text_t *txt
);

static inline int st_prompt_user(const selectable_text_t *txt);

static inline void st_free(selectable_text_t *txt);

// TERMINAL HELPERS

#ifdef _WIN32

static inline void st_enable_ansi(void) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    
    if (GetConsoleMode(h, &mode)) {
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
}

static inline int st_read_key(void) {
    int c = _getch();

    if (c == 0xE0 || c == 0) {
        switch (_getch()) {
            case 72: return ST_KEY_UP;
            case 80: return ST_KEY_DOWN;
            case 77: return ST_KEY_RIGHT;
            case 75: return ST_KEY_LEFT;
            default: return 0;
        }
    }

    if (c == '\r' || c == '\n') {
        return ST_KEY_ENTER;
    }
}

#else // POSIX

// Unnessecary step on POSIX
static inline void st_enable_ansi(void) {
    
}

static inline int st_read_key(void) {
	struct termios old_t, new_t;
	int c, seq1, seq2;

	if (tcgetattr(STDIN_FILENO, &old_t))
		return -EIO;

	new_t = old_t;
	new_t.c_lflag &= ~(ICANON | ECHO);
	if (tcsetattr(STDIN_FILENO, TCSANOW, &new_t))
		return -EIO;

	c = getchar();
	if (c == 27) {
		seq1 = getchar();
		seq2 = getchar();
		if (seq1 == '[') {
			switch (seq2) {
			case 'A': c = ST_KEY_UP; break;
			case 'B': c = ST_KEY_DOWN; break;
			case 'C': c = ST_KEY_RIGHT; break;
			case 'D': c = ST_KEY_LEFT; break;
			}
		}
	} else if (c == '\r' || c == '\n') {
		c = ST_KEY_ENTER;
	}

	tcsetattr(STDIN_FILENO, TCSANOW, &old_t);

	return c == EOF ? -EIO : c;
}

#endif

static inline char *st_strdup(const char *s)
{
	size_t len = strlen(s) + 1;
	char *p = malloc(len);

	if (p)
		memcpy(p, s, len);

	return p;
}

// ACTION ARRAY

static inline int st_actions_append(
    st_actions_t *acts,
    st_action_t *act
) {
    st_action_t *tmp;
    size_t new_cap;

    if (acts->count >= acts->capacity) {
        new_cap = acts->capacity ? acts->capacity * 2 : 1;
        tmp = realloc(acts->items, new_cap * sizeof(*acts->items));

        if (!tmp) {
            return -ENOMEM;
        }

        acts->items = tmp;
        acts->capacity = new_cap;
    }

    acts->items[acts->count++] = *act;

    return 0;
}

static inline void st_actions_free(st_actions_t* acts) {
    free(acts->items);
    acts->items = NULL;
    acts->count = 0;
    acts->capacity = 0;
}

// PUBLIC API IMPLEMENTATIONS

static inline int st_load_fmt_string(
    const char *fmt,
    selectable_text_t *txt
) {
    struct st_action act;
    size_t n = 0;
    size_t i = 0;
    size_t plain_len = 0;
    size_t start = 0;
    bool open = false;
    char *plain;
    int ret;

    if (!fmt || !txt) {
        return -EINVAL;
    }

    memset(txt, 0, sizeof(*txt));

    n = strlen(fmt);
    plain = malloc(n + 1);
    if (!plain) {
        return -ENOMEM;
    }

    for (i = 0; i < n; i++) {
        if (fmt[i] != '`') {
            plain[plain_len++] = fmt[i];
            continue;
        }

        if (!open) {
            open = true;
            start = plain_len;
            continue;
        }

        // Empty selection so nothing to highlight
        if (plain_len == start) {
            ret = -EINVAL;
            goto err_free_plain;
        }

        act.start_pos = start;
        act.end_pos = plain_len - 1;
        ret = st_actions_append(&txt->actions, &act);

        if (ret) {
            goto err_free_plain;
        }

        open = false;
    }

    // Unmatched backtick
    if (open) {
        ret = -EINVAL;
        goto err_free_plain;
    }

    plain[plain_len] = '\0';

    txt->fmt_text = st_strdup(fmt);

    	if (!txt->fmt_text) {
		ret = -ENOMEM;
		goto err_free_plain;
	}

	txt->text = plain;
	txt->count = txt->actions.count;

	return 0;

    err_free_plain:
	    free(plain);
	    st_actions_free(&txt->actions);

	    return ret;
}

static inline int st_prompt_user(const struct selectable_text *txt)
{
	const char *start_reverse = "\033[7m";
	const char *end_reverse = "\033[0m";
	const char *clear_screen = "\033[2J\033[H";
	const struct st_action *act;
	size_t i, len, sel = 0;
	int key;

	if (!txt || !txt->fmt_text || !txt->text || !txt->count)
		return -EINVAL;

	st_enable_ansi();
	len = strlen(txt->text);

	do {
		act = &txt->actions.items[sel];

		fputs(clear_screen, stdout);
		for (i = 0; i < len; i++) {
			if (i == act->start_pos)
				fputs(start_reverse, stdout);

			putchar(txt->text[i]);

			if (i == act->end_pos)
				fputs(end_reverse, stdout);
		}
		fflush(stdout);

		key = st_read_key();
		if (key < 0) {
			fputs(end_reverse, stdout);
			return key;
		}

		if (key == ST_KEY_UP || key == ST_KEY_LEFT)
			sel = sel ? sel - 1 : txt->count - 1;
		else if (key == ST_KEY_DOWN || key == ST_KEY_RIGHT)
			sel = sel + 1 < txt->count ? sel + 1 : 0;
	} while (key != ST_KEY_ENTER);

	fputs(end_reverse, stdout);

	return (int)sel;
}

static inline void st_free(struct selectable_text *txt)
{
	if (!txt)
		return;

	st_actions_free(&txt->actions);
	free(txt->fmt_text);
	free(txt->text);
	txt->fmt_text = NULL;
	txt->text = NULL;
	txt->count = 0;
}

#endif // SELECTABLE_TEXT_H
