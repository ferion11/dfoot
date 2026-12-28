#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <uchar.h>

#include <xkbcommon/xkbcommon.h>

struct seat;
struct terminal;
struct wl_window;

/*
 * The parts of the overlay that react to the mouse: the context menu,
 * and the answers to questions (closing several tabs, or confirming a
 * paste). While one of them is shown, mouse events on the grid are
 * handled here, instead of by the terminal, or its client.
 */

enum menu_action {
    MENU_COPY,
    MENU_PASTE_CLIPBOARD,
    MENU_PASTE_PRIMARY,
    MENU_NEWLINES_TO_SPACES,
    MENU_SHELL_QUOTE,
    MENU_OPEN_LINK,
    MENU_ACTION_COUNT,
};

enum question_answer {
    ANSWER_YES,
    ANSWER_NO,
};

/* Label of a menu entry */
const char32_t *menu_label(enum menu_action action);

/* Opens the context menu, at the pointer */
void menu_open(struct seat *seat, struct terminal *term);
void menu_close(struct wl_window *win);
void menu_key(struct terminal *term, xkb_keysym_t sym);

/* True if the context menu, or a question, is shown */
bool popup_is_active(const struct terminal *term);

/*
 * What can be clicked; set each time the overlay is rendered. 'id' is
 * an enum menu_action, or an enum question_answer.
 */
void popup_targets_reset(struct wl_window *win, bool is_menu);
void popup_target_add(
    struct wl_window *win, int id, int x, int y, int width, int height);

/* The target under a pointer, or -1 */
int popup_hovered(const struct terminal *term);

void popup_motion(
    struct seat *seat, struct terminal *term, int old_x, int old_y);
void popup_button(
    struct seat *seat, struct terminal *term, uint32_t button, bool pressed,
    uint32_t serial);
