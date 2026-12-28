#include <string.h>

#include "../uri.h"
#include "test.h"

struct uri {
    char *scheme, *user, *password, *host, *path, *query, *fragment;
    uint16_t port;
};

static bool
parse(const char *s, struct uri *uri)
{
    return uri_parse(
        s, strlen(s), &uri->scheme, &uri->user, &uri->password, &uri->host,
        &uri->port, &uri->path, &uri->query, &uri->fragment);
}

static bool
same(const char *a, const char *b)
{
    return a == NULL || b == NULL ? a == b : strcmp(a, b) == 0;
}

static void
check(const char *s, struct uri expected)
{
    struct uri uri;
    CHECK(parse(s, &uri));
    CHECK(same(uri.scheme, expected.scheme));
    CHECK(same(uri.user, expected.user));
    CHECK(same(uri.password, expected.password));
    CHECK(same(uri.host, expected.host));
    CHECK(same(uri.path, expected.path));
    CHECK(same(uri.query, expected.query));
    CHECK(same(uri.fragment, expected.fragment));
    CHECK(uri.port == expected.port);

    free(uri.scheme);
    free(uri.user);
    free(uri.password);
    free(uri.host);
    free(uri.path);
    free(uri.query);
    free(uri.fragment);
}

static void
check_invalid(const char *s)
{
    struct uri uri;
    CHECK(!parse(s, &uri));

    /* All outputs are optional */
    CHECK(!uri_parse(s, strlen(s), NULL, NULL, NULL, NULL, NULL, NULL, NULL,
                     NULL));
}

int
main(void)
{
    check("https://user:pw@example.org:8080/a/b?q=1#frag",
          (struct uri){.scheme = "https", .user = "user", .password = "pw",
                       .host = "example.org", .port = 8080, .path = "/a/b",
                       .query = "q=1", .fragment = "frag"});
    check("https://user@example.org/",
          (struct uri){.scheme = "https", .user = "user",
                       .host = "example.org", .path = "/"});
    check("mailto:someone",
          (struct uri){.scheme = "mailto", .path = "someone"});

    /* OSC 7: the working directory for new terminals and tabs */
    check("file:///home/me",
          (struct uri){.scheme = "file", .host = "", .path = "/home/me"});
    check("file://host/with%20space/%C3%A9",
          (struct uri){.scheme = "file", .host = "host",
                       .path = "/with space/\xc3\xa9"});
    check("file://host/is?this#a-path",
          (struct uri){.scheme = "file", .host = "host",
                       .path = "/is?this#a-path"});

    /* Broken percent encoding is kept as it is */
    check("file://host/100%", (struct uri){
            .scheme = "file", .host = "host", .path = "/100%"});
    check("file://host/%zz", (struct uri){
            .scheme = "file", .host = "host", .path = "/%zz"});

    check_invalid("");
    check_invalid("no-scheme");
    check_invalid("://host/");
    check_invalid("https://host-without-path");
    check_invalid("https://:pw@host/");
    check_invalid("https://user:@host/");
    check_invalid("https://host:/");
    check_invalid("https://host:80a/");
    check_invalid("https://host/?");
    check_invalid("https://host/#");

    CHECK(hostname_is_localhost(""));
    CHECK(hostname_is_localhost("localhost"));
    CHECK(!hostname_is_localhost(NULL));
    CHECK(!hostname_is_localhost("not-this-host.invalid"));

    return EXIT_SUCCESS;
}
