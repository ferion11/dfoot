/*
 * libFuzzer target for the configuration parser; see scripts/fuzz.sh
 */
#include "../log.h"

#include "../config.c"

#include <sanitizer/lsan_interface.h>
#include <sys/mman.h>

void
user_notification_add_fmt(user_notifications_t *notifications,
                          enum user_notification_kind kind,
                          const char *fmt, ...)
{
}

int LLVMFuzzerInitialize(int *argc, char ***argv);
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerInitialize(int *argc, char ***argv)
{
    /* fontconfig leaks when parsing the system's fonts.conf */
    __lsan_disable();
    FcInit();
    __lsan_enable();

    log_init(LOG_COLORIZE_NEVER, false, 0, LOG_CLASS_NONE);
    return 0;
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    /* Would read arbitrary files, or block on e.g. a terminal */
    if (memmem(data, size, "include", 7) != NULL)
        return -1;

    int fd = memfd_create("fuzz-config", MFD_CLOEXEC);
    if (fd < 0 || write(fd, data, size) != (ssize_t)size)
        abort();

    char path[64];
    snprintf(path, sizeof(path), "/proc/self/fd/%d", fd);

    struct config conf = {0};
    user_notifications_t notifications = tll_init();
    config_override_t overrides = tll_init();
    config_load(&conf, path, &notifications, &overrides, false, false);
    config_free(&conf);
    close(fd);
    return 0;
}
