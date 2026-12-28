#pragma once

#include <stdio.h>
#include <stdlib.h>

/* Unlike xassert(), also active in release builds */
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            fprintf(stderr, "%s:%d: %s: check failed: %s\n",            \
                    __FILE__, __LINE__, __func__, #cond);               \
            exit(EXIT_FAILURE);                                         \
        }                                                               \
    } while (0)
