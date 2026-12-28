/*
 * libFuzzer target for the VT parser, grid, sixels and selections; see
 * scripts/fuzz.sh
 */
#include "vt-harness.h"

int LLVMFuzzerInitialize(int *argc, char ***argv);
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int
LLVMFuzzerInitialize(int *argc, char ***argv)
{
    harness_init();
    return 0;
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    harness_play(data, size);
    return 0;
}
