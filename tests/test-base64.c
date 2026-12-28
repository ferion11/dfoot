#include <errno.h>
#include <string.h>

#include "../base64.h"
#include "test.h"

static void
check_decode(const char *encoded, const char *expected, size_t expected_len)
{
    size_t len = 0;
    char *decoded = base64_decode(encoded, &len);
    CHECK(decoded != NULL);
    CHECK(len == expected_len);
    CHECK(memcmp(decoded, expected, len) == 0);
    free(decoded);
}

static void
check_invalid(const char *encoded)
{
    errno = 0;
    CHECK(base64_decode(encoded, NULL) == NULL);
    CHECK(errno == EINVAL);
}

/* Encodes any length the way callers do: full triplets, then the rest */
static void
check_roundtrip(const uint8_t *data, size_t size)
{
    const size_t full = size / 3 * 3;
    char *head = base64_encode(data, full);
    CHECK(head != NULL);

    char encoded[1024];
    int n = snprintf(encoded, sizeof(encoded), "%s", head);
    free(head);

    if (size > full) {
        char tail[4];
        base64_encode_final(&data[full], size - full, tail);
        memcpy(&encoded[n], tail, sizeof(tail));
        encoded[n + 4] = '\0';
    }

    check_decode(encoded, (const char *)data, size);
}

int
main(void)
{
    /* RFC 4648, section 10 */
    check_decode("", "", 0);
    check_decode("Zg==", "f", 1);
    check_decode("Zm8=", "fo", 2);
    check_decode("Zm9v", "foo", 3);
    check_decode("Zm9vYmFy", "foobar", 6);

    check_invalid("Zm9");       /* Not a multiple of four */
    check_invalid("Zm9*");      /* Outside the alphabet */
    check_invalid("Zg==Zm9v");  /* Padding before the end */
    check_invalid("Zg=v");      /* Data after padding */
    check_invalid("=m9v");
    check_invalid("\xff\xff\xff\xff");

    uint8_t data[256];
    for (size_t i = 0; i < sizeof(data); i++)
        data[i] = (uint8_t)i;
    for (size_t size = 0; size <= sizeof(data); size++)
        check_roundtrip(data, size);

    return EXIT_SUCCESS;
}
