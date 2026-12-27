// Functions of GX that have nothing to do here: Aurora has no FIFO that can overflow or hang, and no counters of a graphics chip.
extern "C" {
int GXGetOverflowCount() { return 0; }
void GXResetOverflowCount() {}
void GXAbortFrame() {}
void GXSetGPMetric(int, int) {}
void GXReadXfRasMetric(unsigned* waitIn, unsigned* waitOut, unsigned* busy, unsigned* clocks) { *waitIn = *waitOut = *busy = *clocks = 0; }
void GXSetDrawSyncCallback(void (*)(short)) {}      // the game asks GXReadDrawSync instead; what the callback keeps is for the report of a hang only
}
