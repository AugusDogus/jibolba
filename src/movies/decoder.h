#pragma once
// What turns the packets of a movie into pictures and sound, for src/sdk/bink.cpp. It sees no file, no clock and nothing of the game, so another one can take its
// place, and a system without one still runs the game.
#include <memory>
#include <stddef.h>
#include <vector>

struct MovieFormat {
    char signature[4];              // the first bytes of the file: "BIK" and the revision of the format
    int width, height;
    unsigned flags;                 // of the file's head, as they are
    int soundRate, soundChannels;   // of the first track; 0 without sound
    bool soundIsDct;                // else the track has the older transform (RDFT)
};
struct MoviePicture {
    const unsigned char* planes[3]; // brightness in full size, blue and red difference in half of it. Valid until the next call; 0: there is no picture yet
    int pitches[3];
};

class MovieDecoder {
public:
    virtual ~MovieDecoder() {}
    // Both return false for damaged data. All packets have to come, in their order.
    virtual bool DecodePicture(const unsigned char* packet, size_t size, bool isKey, MoviePicture* picture) = 0;
    virtual bool DecodeSound(const unsigned char* packet, size_t size, std::vector<float>* samples) = 0;     // appends them, the channels in turn, 1 is full scale
};

typedef std::unique_ptr<MovieDecoder> (*MovieDecoderMaker)(const MovieFormat& format);      // makes 0 if it does not know the format

// The decoder that the program was built with (decoder_*.cpp), or 0 if there is none; then the reason is on stderr.
MovieDecoderMaker MovieDecoder__Find();
