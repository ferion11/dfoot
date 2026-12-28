/*
 * Regression tests for client output, resizes and selections that crashed the
 * terminal. One case per run, given by name, or an input of the fuzzer: before being fixed, each of them
 * aborted (debug), was reported by the sanitizers, or failed a CHECK().
 */
#include "vt-harness.h"

#include "test.h"

#define ROWS 8
#define COLS 20

#define ESC "\033"
#define ST ESC "\\"
#define FLAG "\xf0\x9f\x87\xa7\xf0\x9f\x87\xb7"
#define WOMAN "\xf0\x9f\x91\xa9"

static void
feed(struct terminal *term, const char *s)
{
    harness_feed(term, s, strlen(s));
}

static void
feed_many(struct terminal *term, const char *s, int count)
{
    for (int i = 0; i < count; i++)
        feed(term, s);
}

static void
check_cursor(const struct terminal *term)
{
    const struct grid *grid = term->grid;
    const int row = grid->cursor.point.row;

    CHECK(row >= 0 && row < term->rows);
    CHECK(grid->cursor.point.col >= 0 && grid->cursor.point.col < term->cols);
    CHECK(grid->cur_row != NULL);
    CHECK(grid->cur_row == grid->rows[(grid->offset + row) & (grid->num_rows - 1)]);
}

static const struct sixel *
only_sixel(const struct terminal *term)
{
    CHECK(tll_length(term->grid->sixel_images) == 1);
    return &tll_front(term->grid->sixel_images);
}

static void
check_sixel_size(const struct terminal *term, int width, int height)
{
    CHECK(only_sixel(term)->original.width == width);
    CHECK(only_sixel(term)->original.height == height);
}

/* Raster attributes never shrink the image, neither its width... */
static void
sixel_ra_narrower(struct terminal *term)
{
    feed(term, ESC "P0;0q\"1;1;60;6\"1;1;10;100~" ST);
    check_sixel_size(term, 60, 6);
}

/* ...nor its height */
static void
sixel_ra_shorter(struct terminal *term)
{
    feed(term, ESC "P0;0q\"1;1;10;60\"1;1;60;12~" ST);
    check_sixel_size(term, 10, 60);
}

static void
sixel_ra_after_newline(struct terminal *term)
{
    feed(term, ESC "P7;1q-\"1;1;30;~" ST);
    check_sixel_size(term, 1, 12);
}

static void
sixel_ra_grows(struct terminal *term)
{
    feed(term, ESC "P0;0q\"1;1;10;12\"1;1;40;30~" ST);
    check_sixel_size(term, 40, 30);
}

/* The rows beyond the maximum height are dropped */
static void
sixel_too_tall(struct terminal *term)
{
    feed(term, ESC "P7;1q~");
    feed_many(term, "-~", 100);
    feed(term, ST);
    CHECK(tll_length(term->grid->sixel_images) > 0);
    check_cursor(term);
    CHECK(term->grid->cursor.point.row == ROWS - 1);
    feed(term, "x\r\ny\r\n");
    check_cursor(term);
}

/* The column plus the repeat count overflowed, to less than the width */
static void
sixel_repeat_too_many(struct terminal *term)
{
    static const char *const raster[] = {"", "\"2;1", "\"1;5"};

    for (size_t i = 0; i < ALEN(raster); i++) {
        feed(term, ESC "P7;1q");
        feed(term, raster[i]);
        feed(term, "~~~!4294967295~$!4294967296~$~!4294967295~");
        feed(term, "$~~~!99999999999999999999~" ST);
        check_cursor(term);
    }
    CHECK(tll_length(term->grid->sixel_images) > 0);
}

/* The client cannot raise the limits: the buffer's size would overflow */
static void
sixel_geometry_too_large(struct terminal *term)
{
    feed(term, ESC "[?2;3;2000000000;2000000000S");
    feed(term, ESC "P7;1q\"1;1;65536;65536~~~!4294967295~" ST);
    CHECK((unsigned)term->sixel.max_width == SIXEL_MAX_WIDTH);
    CHECK((unsigned)term->sixel.max_height == SIXEL_MAX_HEIGHT);
    check_cursor(term);

    /* Lowering them still works */
    feed(term, ESC "[?2;3;100;50S");
    CHECK(term->sixel.max_width == 100);
    CHECK(term->sixel.max_height == 50);
}

/* The screen does not scroll there: the image ends at the last row */
static void
sixel_below_scroll_region(struct terminal *term)
{
    feed(term, ESC "[1;2r" ESC "[7;1H" ESC "P0;0q\"1;1;10;90~" ST);
    const struct sixel *six = only_sixel(term);
    CHECK(six->pos.row == 6);
    CHECK(six->rows == 2);
    check_cursor(term);
    CHECK(term->grid->offset == 0);
}

/* Without sixel scrolling, an image crossing the end of the ring buffer is
 * split in two, one right below the other */
static void
sixel_no_scrolling_wraps(struct terminal *term)
{
    const int num_rows = term->grid->num_rows;
    while (term->grid->offset != num_rows - 2)
        feed(term, "\r\n");

    term->sixel.scrolling = false;
    feed(term, ESC "P7;0q\"1;1;8;60~" ST);

    CHECK(tll_length(term->grid->sixel_images) == 2);
    bool first = false, second = false;
    tll_foreach(term->grid->sixel_images, it) {
        CHECK(it->item.rows == 2);
        first |= it->item.pos.row == num_rows - 2;
        second |= it->item.pos.row == 0;
    }
    CHECK(first && second);
}

/* The image is as wide as what was drawn */
static void
sixel_width(struct terminal *term)
{
    feed(term, ESC "P7;0q#1;2;50;50;50#2;2;50;50;50#1~~~~~~~~~~" ST);
    check_sixel_size(term, 10, 6);
}

static void
sixel_color_out_of_range(struct terminal *term)
{
    feed(term, ESC "P7;0q#1;2;4000000000;3000000000;200#1~" ST);
    const uint32_t *pixels = only_sixel(term)->original.data;
    CHECK((pixels[0] & 0xffffff) == 0xffffff);
}

/* Only moves the cursor */
static void
sixel_empty(struct terminal *term)
{
    feed(term, ESC "P7;1q----" ST);
    CHECK(tll_length(term->grid->sixel_images) == 0);
    check_cursor(term);
    CHECK(term->grid->cursor.point.row == 1);
}

/* A character wider than the space left on the row it was printed to */
static void
reflow_cut_wide_char(struct terminal *term)
{
    feed(term, ESC "[?7l" ESC "[1;20H" FLAG);
    harness_resize(term, 10, 33);
    harness_resize(term, 8, 11);
    check_cursor(term);
}

static void
reflow_cut_multi_column_text(struct terminal *term)
{
    feed(term, ESC "[?7l" ESC "[1;20H" ESC "]66;w=7;abc" ST);
    harness_resize(term, 10, 33);
    harness_resize(term, 8, 11);
    check_cursor(term);
}

/* Button pressed, but the mouse has not moved until after the row is gone */
static void
selection_start_erased(struct terminal *term)
{
    selection_start(term, 3, 2, SELECTION_CHAR_WISE, false);
    feed_many(term, "text\r\n", 20);
    feed(term, ESC "[3J");
    selection_update(term, 5, 4);
    CHECK(term->selection.coords.start.row < 0);
    CHECK(!term->selection.ongoing);
}

static void
selection_start_scrolled_out(struct terminal *term)
{
    selection_start(term, 3, ROWS - 1, SELECTION_CHAR_WISE, false);
    feed(term, ESC "[1;1H" ESC "M" ESC "M");
    selection_update(term, 5, 4);
    CHECK(term->selection.coords.start.row < 0);
}

/* Only the row above the one where the button was pressed is gone */
static void
selection_previous_row_erased(struct terminal *term)
{
    struct grid *grid = term->grid;

    /* Pressed on what later is the top row, right after the scrollback,
     * with the screen crossing the end of the ring buffer */
    while (grid->offset != grid->num_rows - 1)
        feed(term, "\r\n");
    selection_start(term, 0, 0, SELECTION_CHAR_WISE, false);
    grid_row_free(grid->rows[grid->num_rows - 2]);
    grid->rows[grid->num_rows - 2] = NULL;
    grid->view = 0;
    selection_update(term, 5, 2);
    CHECK(term->selection.coords.end.row == 2);
}

/* The selection must be cleared in the alternate screen, not the normal */
static void
selection_reset_in_alt_screen(struct terminal *term)
{
    feed(term, ESC "[?1049h");
    feed_many(term, "text\r\n", 2 * ROWS - 1);
    selection_start(term, 1, 1, SELECTION_CHAR_WISE, false);
    selection_update(term, 2, 4);
    CHECK(term->selection.coords.start.row >= ROWS);
    feed(term, ESC "c");
    CHECK(term->grid == &term->normal);
    CHECK(term->selection.coords.start.row < 0);
}

/* Still works when the row is there */
static void
selection_start_kept(struct terminal *term)
{
    selection_start(term, 3, 2, SELECTION_CHAR_WISE, false);
    feed(term, "text\r\n" ESC "[3J");
    selection_update(term, 5, 4);
    CHECK(term->selection.coords.start.row == 2);
    CHECK(term->selection.coords.end.row == 4);
}

/* Wide characters do not fit: the row has only the spacers */
static void
selection_one_column(struct terminal *term)
{
    static const enum selection_kind kinds[] = {
        SELECTION_CHAR_WISE, SELECTION_WORD_WISE, SELECTION_LINE_WISE,
        SELECTION_BLOCK, SELECTION_QUOTE_WISE,
    };
    harness_resize(term, ROWS, 1);
    feed(term, "a" WOMAN FLAG "b" WOMAN);
    for (size_t i = 0; i < ALEN(kinds); i++) {
        for (int row = 0; row < ROWS; row++) {
            selection_start(term, 0, row, kinds[i], false);
            for (int to = 0; to < ROWS; to++)
                selection_update(term, 0, to);
            selection_cancel(term);
        }
    }
}

/* The resize leaves the cursor outside the region */
static void
origin_mode_resized(struct terminal *term)
{
    feed(term, ESC "[1;5r" ESC "[?6h");
    feed_many(term, "text\r\n", 40);
    harness_resize(term, 24, COLS);
    const int row = term->grid->cursor.point.row;
    CHECK(row >= 5);
    feed(term, "\n");
    check_cursor(term);
    CHECK(term->grid->cursor.point.row == row);
    feed(term, ESC "[2B" ESC "[2A");
    check_cursor(term);
}

static void
color_with_too_many_digits(struct terminal *term)
{
    term->colors.bg = 0x123456;
    feed(term, ESC "]11;#ffffffffffffffffffffffffffffffffffff" ST);
    CHECK(term->colors.bg == 0x123456);
    feed(term, ESC "]11;#" ST);
    CHECK(term->colors.bg == 0x123456);
    feed(term, ESC "]11;#ffff00008000" ST);
    CHECK(term->colors.bg == 0xff0080);
    feed(term, ESC "]11;rgb:fffffffff/fffffffff/fffffffff" ST);
    CHECK(term->colors.bg == 0xff0080);
    feed(term, ESC "]11;rgb:1/22/3333" ST);
    CHECK(term->colors.bg == 0x102233);
}

static const struct {
    const char *name;
    void (*run)(struct terminal *term);
} cases[] = {
#define CASE(name) {#name, &name}
    CASE(sixel_ra_narrower),
    CASE(sixel_ra_shorter),
    CASE(sixel_ra_after_newline),
    CASE(sixel_ra_grows),
    CASE(sixel_too_tall),
    CASE(sixel_repeat_too_many),
    CASE(sixel_geometry_too_large),
    CASE(sixel_below_scroll_region),
    CASE(sixel_no_scrolling_wraps),
    CASE(sixel_width),
    CASE(sixel_color_out_of_range),
    CASE(sixel_empty),
    CASE(reflow_cut_wide_char),
    CASE(reflow_cut_multi_column_text),
    CASE(selection_start_erased),
    CASE(selection_start_scrolled_out),
    CASE(selection_previous_row_erased),
    CASE(selection_reset_in_alt_screen),
    CASE(selection_start_kept),
    CASE(selection_one_column),
    CASE(origin_mode_resized),
    CASE(color_with_too_many_digits),
#undef CASE
};

static void
play(const char *path)
{
    static uint8_t data[4096];
    FILE *f = fopen(path, "re");
    CHECK(f != NULL);
    const size_t size = fread(data, 1, sizeof(data), f);
    CHECK(size > 0 && size < sizeof(data));
    fclose(f);
    harness_play(data, size);
}

int
main(int argc, const char *const *argv)
{
    harness_init();

    if (argc == 3 && strcmp(argv[1], "--play") == 0) {
        play(argv[2]);
        return EXIT_SUCCESS;
    }

    for (size_t i = 0; i < ALEN(cases); i++) {
        if (argc != 2 || strcmp(argv[1], cases[i].name) != 0)
            continue;

        struct terminal *term = harness_new(ROWS, COLS);
        cases[i].run(term);
        harness_free(term);
        return EXIT_SUCCESS;
    }

    fprintf(stderr, "usage: %s <case> | --play <input>\n", argv[0]);
    for (size_t i = 0; i < ALEN(cases); i++)
        fprintf(stderr, "  %s\n", cases[i].name);
    return EXIT_FAILURE;
}
