#include <string.h>

#include "../tokenize.h"
#include "test.h"

/* tokenize_cmdline() modifies its argument when removing escapes */
static void
check(const char *cmdline, const char *const *expected)
{
    char *copy = strdup(cmdline);
    char **argv = NULL;
    CHECK(copy != NULL);
    CHECK(tokenize_cmdline(copy, &argv));

    size_t i = 0;
    for (; expected[i] != NULL; i++) {
        CHECK(argv[i] != NULL);
        CHECK(strcmp(argv[i], expected[i]) == 0);
        free(argv[i]);
    }
    CHECK(argv[i] == NULL);

    free(argv);
    free(copy);
}

static void
check_invalid(const char *cmdline)
{
    char *copy = strdup(cmdline);
    char **argv = NULL;
    CHECK(copy != NULL);
    CHECK(!tokenize_cmdline(copy, &argv));
    CHECK(argv == NULL);
    free(copy);
}

#define ARGV(...) (const char *const []){__VA_ARGS__, NULL}

int
main(void)
{
    check("", (const char *const []){NULL});
    check("htop", ARGV("htop"));
    check("sh -c ls", ARGV("sh", "-c", "ls"));
    check("sh   -c   ls", ARGV("sh", "-c", "ls"));
    check("sh -c \"echo a b\"", ARGV("sh", "-c", "echo a b"));
    check("sh -c 'echo a b' x", ARGV("sh", "-c", "echo a b", "x"));
    check("'my program' arg", ARGV("my program", "arg"));
    check("echo \"a \\\"b\\\" c\"", ARGV("echo", "a \"b\" c"));

    /* More arguments than the initial allocation */
    check("0 1 2 3 4 5 6 7 8 9 a b",
          ARGV("0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "a", "b"));

    check_invalid("echo \"unterminated");
    check_invalid("'unterminated");

    return EXIT_SUCCESS;
}
