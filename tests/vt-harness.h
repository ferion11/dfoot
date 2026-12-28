/*
 * A terminal without a window, for the tests and the fuzzer of the VT parser,
 * grid, sixels and selections. The parts that need Wayland are the stubs of
 * the PGO helper; this also verifies that it still links.
 */
#pragma once

#define main pgo_main
#define async_write pgo_async_write
#include "../pgo/pgo.c"
#undef main
#undef async_write

#include <locale.h>

#include "../composed.h"
#include "../grid.h"
#include "../log.h"
#include "../selection.h"
#include "../util.h"
#include "../xmalloc.h"

#define HARNESS_SCROLLBACK 60
#define HARNESS_CELL_WIDTH 8
#define HARNESS_CELL_HEIGHT 15
#define HARNESS_MAX_SIXEL 300

/* Used by terminal.c's own unit tests, in debug builds */
struct fdm *fdm_init(void) { static int dummy; return (struct fdm *)&dummy; }
void fdm_destroy(struct fdm *fdm) {}

static struct config harness_conf;
static struct wayland harness_wayl;
static struct wl_window harness_win;

static void
harness_init(void)
{
    log_init(LOG_COLORIZE_NEVER, false, 0, LOG_CLASS_NONE);
    if (setlocale(LC_CTYPE, "C.UTF-8") == NULL)
        abort();

    harness_conf = (struct config){
        .title = (char *)"dfoot",
        .app_id = (char *)"dfoot",
        .word_delimiters = (char32_t *)U",|:\"'()[]{}<>",
        .security = {.osc52 = OSC52_ENABLED},
        .tweak = {
            .delayed_render_lower_ns = 500000,
            .delayed_render_upper_ns = 8000000,
            .sixel = true,
            .grapheme_shaping = true,
            .grapheme_width_method = GRAPHEME_WIDTH_DOUBLE,
        },
    };
}

/* The number of rows of a grid is always a power of two */
static int
harness_grid_rows(int rows)
{
    return 1u << (32 - __builtin_clz(rows));
}

static struct grid
harness_grid(int num_rows, int cols, int allocated)
{
    struct grid grid = {
        .num_rows = num_rows,
        .num_cols = cols,
        .rows = xcalloc(num_rows, sizeof(grid.rows[0])),
    };
    for (int i = 0; i < allocated; i++)
        grid.rows[i] = grid_row_alloc(cols, true);
    grid.cur_row = grid.rows[0];
    return grid;
}

static struct terminal *
harness_new(int rows, int cols)
{
    struct terminal *term = xmalloc(sizeof(*term));
    *term = (struct terminal){
        .conf = &harness_conf,
        .wl = &harness_wayl,
        .window = &harness_win,
        .scale = 1,
        .width = cols * HARNESS_CELL_WIDTH,
        .height = rows * HARNESS_CELL_HEIGHT,
        .cols = cols,
        .rows = rows,
        .cell_width = HARNESS_CELL_WIDTH,
        .cell_height = HARNESS_CELL_HEIGHT,
        .ptmx = open("/dev/null", O_RDWR | O_CLOEXEC),
        .scroll_region = {0, rows},
        .auto_margin = true,
        .reverse_wrap = true,
        .grapheme_shaping = true,
        .selection = {
            .coords = {{-1, -1}, {-1, -1}},
            .pivot = {{-1, -1}, {-1, -1}},
            .auto_scroll = {.fd = -1},
        },
        .cursor_blink = {.fd = -1},
        .blink = {.fd = -1},
        .flash = {.fd = -1},
        .delayed_render_timer = {.lower_fd = -1, .upper_fd = -1},
        .render = {
            .app_sync_updates = {.timer_fd = -1},
            .title = {.timer_fd = -1},
            .icon = {.timer_fd = -1},
            .app_id = {.timer_fd = -1},
            .scrollback_lines = HARNESS_SCROLLBACK,
        },
        .sixel = {
            .scrolling = true,
            .use_private_palette = true,
            .palette_size = SIXEL_MAX_COLORS,
            .max_width = HARNESS_MAX_SIXEL,
            .max_height = HARNESS_MAX_SIXEL,
        },
        .window_title = xstrdup("dfoot"),
        .cwd = xstrdup("/"),
    };

    term->normal = harness_grid(
        harness_grid_rows(HARNESS_SCROLLBACK + rows - 1), cols, rows);
    term->alt = harness_grid(harness_grid_rows(rows), cols, rows);
    term->grid = &term->normal;
    for (int c = 0; c < cols; c += 8)
        tll_push_back(term->tab_stops, c);
    term_update_ascii_printer(term);

    harness_win = (struct wl_window){.term = term, .is_configured = true};
    tll_push_back(harness_win.tabs, term);
    tll_push_back(harness_wayl.terms, term);
    return term;
}

static void
harness_free(struct terminal *term)
{
    selection_cancel(term);
    tll_free(harness_win.tabs);
    tll_free(harness_wayl.terms);
    close(term->ptmx);

    notify_free(term, &term->kitty_notification);
    free(term->vt.dcs.data);
    free(term->vt.osc.data);
    free(term->vt.osc8.uri);
    composed_free(term->composed);
    free(term->app_id);
    free(term->window_title);
    free(term->cwd);
    tll_free_and_free(term->window_title_stack, free);
    sixel_fini(term);
    grid_free(&term->normal);
    grid_free(&term->alt);
    tll_free(term->tab_stops);
    tll_foreach(term->ptmx_buffers, it) {
        free(it->item.data);
        tll_remove(term->ptmx_buffers, it);
    }
    free(term->mouse_user_cursor);
    free(term->color_stack.stack);
    free(term);
}

static inline void
harness_feed(struct terminal *term, const void *data, size_t len)
{
    vt_from_slave(term, data, len);
}

/* What render_resize() does with the grids */
static inline void
harness_resize(struct terminal *term, int rows, int cols)
{
    const int old_rows = term->rows;
    if (rows == old_rows && cols == term->cols)
        return;

    struct coord *start = &term->selection.coords.start;
    struct coord *end = &term->selection.coords.end;

    if (term->grid == &term->alt)
        selection_cancel(term);
    else {
        /* selection_finalize() */
        term->selection.ongoing = false;
        if (end->row >= 0) {
            start->row &= term->grid->num_rows - 1;
            end->row &= term->grid->num_rows - 1;
        }
    }

    struct coord *const tracking_points[] = {start, end};
    grid_resize_and_reflow(
        &term->normal, term, harness_grid_rows(HARNESS_SCROLLBACK + rows - 1),
        cols, old_rows, rows,
        end->row >= 0 ? ALEN(tracking_points) : 0, tracking_points);
    grid_resize_without_reflow(
        &term->alt, harness_grid_rows(rows), cols, old_rows, rows);

    tll_free(term->tab_stops);
    for (int c = 0; c < cols; c += 8)
        tll_push_back(term->tab_stops, c);

    term->cols = cols;
    term->rows = rows;
    term->width = cols * HARNESS_CELL_WIDTH;
    term->height = rows * HARNESS_CELL_HEIGHT;
    sixel_reflow(term);

    if (term->scroll_region.start >= term->rows)
        term->scroll_region.start = 0;
    if (term->scroll_region.end > term->rows ||
        term->scroll_region.end >= old_rows)
    {
        term->scroll_region.end = term->rows;
    }

    term->render.last_cursor.row = NULL;
    tll_free(term->normal.scroll_damage);
    tll_free(term->alt.scroll_damage);
    term_damage_view(term);
}

static inline void
harness_action(struct terminal *term, uint8_t what, uint8_t a, uint8_t b)
{
    static const enum selection_kind kinds[] = {
        SELECTION_CHAR_WISE, SELECTION_WORD_WISE, SELECTION_QUOTE_WISE,
        SELECTION_LINE_WISE, SELECTION_BLOCK,
    };

    switch (what % 5) {
    case 0:
        harness_resize(term, 1 + a % 40, 1 + b % 60);
        break;
    case 1:
        selection_start(term, a % term->cols, b % term->rows,
                        kinds[(a >> 5) % ALEN(kinds)], false);
        break;
    case 2:
        selection_update(term, a % term->cols, b % term->rows);
        break;
    case 3:
        selection_cancel(term);
        break;
    case 4:
        /* Never in the middle of a sequence */
        if (term->vt.state == 0)
            term_reset(term, a & 1);
        break;
    }
}

/*
 * The input is client output. A 0xff byte, which is never part of valid UTF-8,
 * starts instead a user action, in three bytes: <action> <a> <b>.
 */
static inline void
harness_play(const uint8_t *data, size_t size)
{
    struct terminal *term = harness_new(8, 20);

    for (size_t i = 0; i < size;) {
        if (data[i] == 0xff) {
            if (i + 3 >= size)
                break;
            harness_action(term, data[i + 1], data[i + 2], data[i + 3]);
            i += 4;
            continue;
        }

        const uint8_t *end = memchr(&data[i], 0xff, size - i);
        const size_t len = end != NULL ? (size_t)(end - &data[i]) : size - i;
        harness_feed(term, &data[i], len);
        i += len;
    }

    harness_free(term);
}
