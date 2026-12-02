# Selectable Text for C
A small single-header C library for Windows and POSIX operating systems that let's you create simple CLI menus.

# Usage
Download the header file and include it. Below is a usage example.
```c
#include <stdio.h>
#include "selectable_text.h"

static void action_a(void) { puts("Selected action one."); }
static void action_b(void) { puts("Selected action two."); }
static void action_c(void) { puts("Selected action three."); }

int main(void)
{
	// text surrounded by backticks ` is parsed into selectable actions
	const char *fmt_text =
		"Please select an action.\n"
		"`[1]` Action one\n"
		"`[2]` Action two\n"
		"`[3]` Action three\n";
	struct selectable_text stext = {0};
	int ret;

	// parses the format text and fills in stext
	ret = st_load_fmt_string(fmt_text, &stext);
	if (ret) {
		fprintf(stderr, "failed to load text: %d\n", ret);
		return 1;
	}

	// returns the index of the selected action, or a negative errno
	ret = st_prompt_user(&stext);
	st_free(&stext);

	switch (ret) {
	case 0:
		action_a();
		break;
	case 1:
		action_b();
		break;
	case 2:
		action_c();
		break;
	default:
		fprintf(stderr, "prompt failed: %d\n", ret);
		return 1;
	}

	return 0;
}
```
