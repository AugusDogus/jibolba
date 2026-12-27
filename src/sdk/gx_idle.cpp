// Functions of GX that concern the console's graphics chip itself.
extern "C" {
// Tokens, by which the game knows how far the chip has drawn. It sets one at the end of each picture and asks until it reads that of the picture before.
// Aurora reads the commands long before the chip has drawn them and lets the program wait where it must, so each question may give the next token.
static unsigned short sTokens[2];
void GXSetDrawSync(unsigned short token)
{
    sTokens[0] = sTokens[1];
    sTokens[1] = token;
}
unsigned short GXReadDrawSync()
{
    unsigned short token = sTokens[0];
    sTokens[0] = sTokens[1];
    return token;
}

// These have nothing to do: Aurora has no FIFO that can overflow or hang, and no counters.
int GXGetOverflowCount() { return 0; }
void GXResetOverflowCount() {}
void GXAbortFrame() {}
void GXSetGPMetric(int, int) {}
void GXReadXfRasMetric(unsigned* waitIn, unsigned* waitOut, unsigned* busy, unsigned* clocks) { *waitIn = *waitOut = *busy = *clocks = 0; }
void GXSetDrawSyncCallback(void (*)(short)) {}      // the game asks GXReadDrawSync instead; what the callback keeps is for the report of a hang only
}
