// For a build without a decoder (JIBOLBA_MOVIES=OFF).
#include "decoder.h"
#include <stdio.h>

MovieDecoderMaker MovieDecoder__Find()
{
    fprintf(stderr, "This program was built without a decoder for the movies of the game. They are left out.\n");
    return 0;
}
