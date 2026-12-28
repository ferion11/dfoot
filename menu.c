#include "menu.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <linux/input-event-codes.h>

#define LOG_MODULE "menu"
#define LOG_ENABLE_DBG 0
#include "log.h"
#include "char32.h"
#include "config.h"
#include "debug.h"
#include "render.h"
#include "selection.h"
#include "tabs.h"
#include "terminal.h"
#include "url-mode.h"
#include "util.h"
#include "wayland.h"
#include "xmalloc.h"

/* Longest part of the selection shown in the menu, in characters */
#define TITLE_MAX_LEN 40

const char32_t *
menu_label(enum menu_action action)
{
    switch (action) {
    case MENU_COPY:               return U"Copy selection to clipboard";
    case MENU_PASTE_CLIPBOARD:    return U"Paste clipboard";
    case MENU_PASTE_PRIMARY:      return U"Paste primary selection";
    case MENU_NEWLINES_TO_SPACES: return U"Newlines to spaces";
    case MENU_SHELL_QUOTE:        return U"Shell quote";
    case MENU_OPEN_LINK:          return U"Open link";
    case MENU_ACTION_COUNT:       break;
    }

    BUG("invalid menu action: %d", action);
    return U"";
}

static char *
newlines_to_spaces(const char *text)
{
    char *ret = xstrdup(text);
    for (char *c = ret; *c != '\0'; c++) {
        if (*c == '\n')
            *c = ' ';
    }
    return ret;
}

/* Quotes 'text', such that a POSIX shell sees it as a single word */
static char *
shell_quote(const char *text)
{
    size_t quotes = 0;
    for (const char *c = text; *c != '\0'; c++)
        quotes += *c == '\'';

    /* Each quote is replaced with '\'' */
    char *ret = xmalloc(strlen(text) + 3 * quotes + 3);
    char *out = ret;

    *out++ = '\'';
    for (const char *c = text; *c != '\0'; c++) {
        if (*c == '\'') {
            memcpy(out, "'\\''", 4);
            out += 4;
        } else
            *out++ = *c;
    }
    *out++ = '\'';
    *out = '\0';
    return ret;
}

/*
 * Returns the link in 'text', without surrounding whitespace, or NULL
 * if it is anything else than a single link.
 */
static char *
text_to_link(const char *text)
{
    static const char *const schemes[] = {
        "http://", "https://", "ftp://", "telnet://", "irc://", "news://",
    };

    text += strspn(text, " \t\r\n");
    size_t len = strlen(text);
    while (len > 0 && strchr(" \t\r\n", text[len - 1]) != NULL)
        len--;

    for (size_t i = 0; i < len; i++) {
        const unsigned char c = text[i];
        if (c <= 0x20 || c == 0x7f)
            return NULL;
    }

    for (size_t i = 0; i < ALEN(schemes); i++) {
        const size_t scheme_len = strlen(schemes[i]);
        if (len > scheme_len && strncasecmp(text, schemes[i], scheme_len) == 0)
            return xstrndup(text, len);
    }

    return NULL;
}

UNITTEST
{
    char *s = newlines_to_spaces("a\nb\n\nc");
    xassert(streq(s, "a b  c"));
    free(s);

    s = shell_quote("a b");
    xassert(streq(s, "'a b'"));
    free(s);

    s = shell_quote("it's $HOME\n'");
    xassert(streq(s, "'it'\\''s $HOME\n'\\'''"));
    free(s);

    s = text_to_link(" https://example.org/a?b=c#d \n");
    xassert(streq(s, "https://example.org/a?b=c#d"));
    free(s);

    s = text_to_link("HTTP://example.org");
    xassert(streq(s, "HTTP://example.org"));
    free(s);

    xassert(text_to_link("") == NULL);
    xassert(text_to_link(" \n") == NULL);
    xassert(text_to_link("https://") == NULL);
    xassert(text_to_link("example.org") == NULL);
    xassert(text_to_link("see https://example.org") == NULL);
    xassert(text_to_link("https://a.org https://b.org") == NULL);
    xassert(text_to_link("https://a.org\nrm -rf") == NULL);
    xassert(text_to_link("file:///etc/passwd") == NULL);
}

/*
 * The text the menu works on: what is selected in the terminal or,
 * without that, the primary selection, if it is ours. The latter is
 * the case after transforming it with the menu, or when the selected
 * text has been scrolled out, or overwritten.
 */
static char *
get_text(const struct seat *seat, const struct terminal *term)
{
    char *text = NULL;

    if (term->selection.coords.start.row >= 0 &&
        term->selection.coords.end.row >= 0)
    {
        text = selection_to_text(term);
    } else if (seat->primary.text != NULL)
        text = xstrdup(seat->primary.text);

    if (text != NULL && text[0] == '\0') {
        free(text);
        text = NULL;
    }

    return text;
}

static char32_t *
get_title(const char *text)
{
    char32_t *title = text != NULL ? ambstoc32(text) : NULL;
    if (title == NULL)
        return c32dup(U"(empty)");

    size_t len = 0;
    for (; title[len] != U'\0'; len++) {
        if (len == TITLE_MAX_LEN) {
            title[len - 1] = U'…';
            break;
        }

        const char32_t c = title[len];
        if (c < 0x20 || (c >= 0x7f && c < 0xa0))
            title[len] = U'·';
    }

    title[len] = U'\0';
    return title;
}

UNITTEST
{
    char32_t *t = get_title(NULL);
    xassert(c32cmp(t, U"(empty)") == 0);
    free(t);

    t = get_title("a\nb\tc");
    xassert(c32cmp(t, U"a·b·c") == 0);
    free(t);

    t = get_title("0123456789012345678901234567890123456789");
    xassert(c32len(t) == 40 && t[39] == U'9');
    free(t);

    t = get_title("01234567890123456789012345678901234567890");
    xassert(c32len(t) == 40 && t[39] == U'…');
    free(t);
}

static bool
question_is_active(const struct terminal *term)
{
    return term->window->confirm_close != TAB_CLOSE_NONE ||
        term->paste_confirm.active;
}

bool
popup_is_active(const struct terminal *term)
{
    return term->window->menu.active || question_is_active(term);
}

void
menu_open(struct seat *seat, struct terminal *term)
{
    struct wl_window *win = term->window;

    if (term->shutdown.in_progress || popup_is_active(term) ||
        tll_length(seat->mouse.buttons) > 1)
    {
        /* Also ignored while e.g. selecting with another button */
        return;
    }

    __typeof__(win->menu) *menu = &win->menu;

    menu->active = true;
    menu->dragged = false;
    menu->button = tll_length(seat->mouse.buttons) > 0
        ? tll_front(seat->mouse.buttons).button : 0;
    menu->x = seat->mouse.x;
    menu->y = seat->mouse.y;

    menu->text = get_text(seat, term);
    menu->title = get_title(menu->text);

    const bool has_text = menu->text != NULL;
    char *link = has_text ? text_to_link(menu->text) : NULL;

    menu->enabled[MENU_COPY] = has_text;
    menu->enabled[MENU_PASTE_CLIPBOARD] = selection_clipboard_has_data(seat);
    menu->enabled[MENU_PASTE_PRIMARY] = selection_primary_has_data(seat);
    menu->enabled[MENU_NEWLINES_TO_SPACES] =
        has_text && strchr(menu->text, '\n') != NULL;
    menu->enabled[MENU_SHELL_QUOTE] = has_text;
    menu->enabled[MENU_OPEN_LINK] = link != NULL;
    free(link);

    popup_targets_reset(win, true);
    win->popup.pressed = -1;
    menu->box = (struct rect){0};
    term_xcursor_update(term);
    render_refresh(term);
}

void
menu_close(struct wl_window *win)
{
    __typeof__(win->menu) *menu = &win->menu;

    if (!menu->active)
        return;

    free(menu->text);
    free(menu->title);
    menu->text = NULL;
    menu->title = NULL;
    menu->active = false;

    term_xcursor_update(win->term);
    render_refresh(win->term);
}

void
menu_key(struct terminal *term, xkb_keysym_t sym)
{
    if (sym == XKB_KEY_Escape)
        menu_close(term->window);
}

/* Takes ownership of 'text' */
static void
replace_selection(struct seat *seat, struct terminal *term, char *text,
                  uint32_t serial)
{
    /* What is selected on the screen isn't the selection anymore */
    selection_cancel(term);

    switch (term->conf->selection_target) {
    case SELECTION_TARGET_NONE:
    case SELECTION_TARGET_PRIMARY:
        break;

    case SELECTION_TARGET_CLIPBOARD:
    case SELECTION_TARGET_BOTH: {
        char *copy = xstrdup(text);
        if (!text_to_clipboard(seat, term, copy, serial))
            free(copy);
        break;
    }
    }

    if (!text_to_primary(seat, term, text, serial))
        free(text);
}

static void
menu_execute(struct seat *seat, struct terminal *term, enum menu_action action,
             uint32_t serial)
{
    struct wl_window *win = term->window;

    /* Close it first; pasting may ask for confirmation */
    char *text = win->menu.text;
    win->menu.text = NULL;
    menu_close(win);

    if (term->shutdown.in_progress) {
        free(text);
        return;
    }

    switch (action) {
    case MENU_COPY:
        if (text_to_clipboard(seat, term, text, serial))
            text = NULL;  /* Now owned by the clipboard */
        break;

    case MENU_PASTE_CLIPBOARD:
        selection_from_clipboard(seat, term, serial);
        break;

    case MENU_PASTE_PRIMARY:
        selection_from_primary(seat, term);
        break;

    case MENU_NEWLINES_TO_SPACES:
        replace_selection(seat, term, newlines_to_spaces(text), serial);
        break;

    case MENU_SHELL_QUOTE:
        replace_selection(seat, term, shell_quote(text), serial);
        break;

    case MENU_OPEN_LINK: {
        char *link = text_to_link(text);
        if (link != NULL)
            urls_launch(seat, term, link, serial);
        free(link);
        break;
    }

    case MENU_ACTION_COUNT:
        BUG("invalid menu action");
        break;
    }

    free(text);
}

static void
question_answer(struct terminal *term, enum question_answer answer)
{
    const xkb_keysym_t sym = answer == ANSWER_YES ? XKB_KEY_y : XKB_KEY_n;

    /* Same order as for keyboard input */
    if (term->window->confirm_close != TAB_CLOSE_NONE)
        tab_confirm_close_input(term, sym);
    else if (term->paste_confirm.active)
        selection_paste_confirm_input(term, sym);
}

void
popup_targets_reset(struct wl_window *win, bool is_menu)
{
    win->popup.count = 0;
    win->popup.is_menu = is_menu;
}

void
popup_target_add(struct wl_window *win, int id, int x, int y,
                 int width, int height)
{
    xassert(win->popup.count < ALEN(win->popup.targets));

    win->popup.targets[win->popup.count++] = (struct popup_target){
        .id = id,
        .rect = {.x = x, .y = y, .width = width, .height = height},
    };
}

static int
target_at(const struct terminal *term, int x, int y)
{
    const struct wl_window *win = term->window;

    /* Not rendered yet */
    if (!popup_is_active(term) || win->popup.is_menu == question_is_active(term))
        return -1;

    for (size_t i = 0; i < win->popup.count; i++) {
        const struct rect *r = &win->popup.targets[i].rect;
        if (x >= r->x && x < r->x + r->width &&
            y >= r->y && y < r->y + r->height)
        {
            return win->popup.targets[i].id;
        }
    }

    return -1;
}

UNITTEST
{
    struct wl_window win = {0};
    struct terminal term = {.window = &win};
    win.term = &term;

    popup_targets_reset(&win, false);
    popup_target_add(&win, ANSWER_YES, 10, 10, 20, 5);
    popup_target_add(&win, ANSWER_NO, 40, 10, 20, 5);

    /* Nothing is asked */
    xassert(!popup_is_active(&term));
    xassert(target_at(&term, 10, 10) == -1);

    win.confirm_close = TAB_CLOSE_ALL;
    xassert(popup_is_active(&term));
    xassert(target_at(&term, 10, 10) == ANSWER_YES);
    xassert(target_at(&term, 29, 14) == ANSWER_YES);
    xassert(target_at(&term, 30, 14) == -1);
    xassert(target_at(&term, 29, 15) == -1);
    xassert(target_at(&term, 9, 10) == -1);
    xassert(target_at(&term, 40, 10) == ANSWER_NO);

    /* Targets of the question, when the menu hasn't been rendered yet */
    win.confirm_close = TAB_CLOSE_NONE;
    win.menu.active = true;
    xassert(popup_is_active(&term));
    xassert(target_at(&term, 10, 10) == -1);
}

int
popup_hovered(const struct terminal *term)
{
    if (term->active_surface != TERM_SURF_GRID)
        return -1;

    tll_foreach(term->wl->seats, it) {
        const struct seat *seat = &it->item;
        if (seat->mouse_focus != term)
            continue;

        const int id = target_at(term, seat->mouse.x, seat->mouse.y);
        if (id >= 0)
            return id;
    }

    return -1;
}

void
popup_motion(struct seat *seat, struct terminal *term, int old_x, int old_y)
{
    __typeof__(term->window->menu) *menu = &term->window->menu;
    const int x = seat->mouse.x;
    const int y = seat->mouse.y;

    if (menu->active &&
        (abs(x - menu->x) >= term->cell_height ||
         abs(y - menu->y) >= term->cell_height))
    {
        menu->dragged = true;
    }

    if (target_at(term, old_x, old_y) != target_at(term, x, y))
        render_refresh(term);
}

static void
menu_button(struct seat *seat, struct terminal *term, uint32_t button,
            bool pressed, uint32_t serial)
{
    struct wl_window *win = term->window;
    __typeof__(win->menu) *menu = &win->menu;

    const struct rect *box = &menu->box;
    const int x = seat->mouse.x;
    const int y = seat->mouse.y;
    const bool inside =
        x >= box->x && x < box->x + box->width &&
        y >= box->y && y < box->y + box->height;

    if (pressed) {
        /* The button that opened the menu has been released */
        menu->button = 0;
        menu->dragged = true;

        if (!inside)
            menu_close(win);
        return;
    }

    if (menu->button != 0 && menu->button != button)
        return;

    /*
     * Releasing the button that opened the menu selects an entry, if
     * the pointer has been moved there. A simple click leaves the
     * menu open.
     */
    menu->button = 0;
    if (!menu->dragged)
        return;

    const int id = target_at(term, x, y);
    if (id >= 0)
        menu_execute(seat, term, id, serial);
    else if (!inside)
        menu_close(win);
}

void
popup_button(struct seat *seat, struct terminal *term, uint32_t button,
             bool pressed, uint32_t serial)
{
    struct wl_window *win = term->window;

    if (question_is_active(term)) {
        if (button != BTN_LEFT)
            return;

        /* Must be both pressed, and released, on the same answer */
        const int id = target_at(term, seat->mouse.x, seat->mouse.y);
        if (pressed)
            win->popup.pressed = id;
        else {
            const bool same = id >= 0 && id == win->popup.pressed;
            win->popup.pressed = -1;
            if (same)
                question_answer(term, id);
        }
        return;
    }

    /* A button held since before this question */
    win->popup.pressed = -1;

    if (win->menu.active && (button == BTN_LEFT || button == BTN_RIGHT ||
                             button == win->menu.button || pressed))
    {
        menu_button(seat, term, button, pressed, serial);
    }
}
