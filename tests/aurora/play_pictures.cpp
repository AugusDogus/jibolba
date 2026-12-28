// play_pictures RECORD OUT [--size WxH] [--rounds N] [--folder DIR] [--show]
// Draws pictures that the reference recorded (tests/aurora/record_pictures.sh) with the Aurora of this build, without a window: OUT/s%05d.ppm for each, and the time.
//   --rounds N   afterwards draws the last picture N times without reading it, for the time
//
// The record, little-endian: "TGR1", address and size of the console's memory, number of pictures. Each picture: retrace, bytes of commands, number of pointers, number of
// pages; the commands as Aurora takes them; the places in the commands of 64-bit big-endian pointers, given as offsets into the memory; the pages (number, 4096 bytes) that
// changed since the picture before. It holds data of the game and never goes into a repository.
#include "sdk/gx_main.h"
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <algorithm>
#include <unistd.h>
#include <unordered_map>
#include <vector>

static FILE* sIn;
static void Read(void* to, size_t n)
{
    if (fread(to, 1, n, sIn) != n) { printf("the record ends too early\n"); exit(1); }
}
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static double CpuNow() { timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

int main(int argc, char** argv)
{
    gx_main::Settings settings;
    settings.msaa = 1;
    settings.look = gx_main::OriginalLook();
    settings.look.resolution = 0;
    settings.headless = settings.screen_copies = true;
    settings.pipelines = gx_main::Settings::kWait;    // the recorded commands clear by copies
    int rounds = 0;
    if (argc < 3) { printf("play_pictures RECORD OUT [--size WxH] [--rounds N] [--folder DIR] [--show]\n"); return 2; }
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--size") && i + 1 < argc) sscanf(argv[++i], "%ux%u", &settings.width, &settings.height);
        else if (!strcmp(argv[i], "--rounds") && i + 1 < argc) rounds = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--folder") && i + 1 < argc) settings.folder = argv[++i];
        else if (!strcmp(argv[i], "--no-copies")) settings.screen_copies = false;
        else if (!strcmp(argv[i], "--show")) settings.verbose = true;
        else { printf("unknown option %s\n", argv[i]); return 2; }
    }
    uint32_t head[4];
    if (!(sIn = fopen(argv[1], "rb"))) { printf("%s cannot be opened\n", argv[1]); return 1; }
    Read(head, sizeof head);
    if (head[0] != 0x31524754) { printf("%s is no record of pictures\n", argv[1]); return 1; }
    std::vector<uint8_t> memory(head[2]), commands;
    if (!gx_main::Start(settings)) return 1;

    int faults = 0;
    for (uint32_t left = head[3]; left; left--) {
        uint32_t h[4];
        Read(h, sizeof h);
        commands.resize(h[1]);
        Read(commands.data(), h[1]);
        std::vector<uint32_t> pointers(h[2]);
        Read(pointers.data(), h[2] * 4);
        for (uint32_t n = h[3]; n; n--) {
            uint32_t page;
            Read(&page, 4);
            if (page >= memory.size() / 4096) { printf("the record is damaged\n"); return 1; }
            Read(&memory[size_t(page) * 4096], 4096);
        }
        // The reference gives a vertex array the size that the draws so far have needed and loads it again when it grows. The game itself will give the whole size at once.
        std::unordered_map<uint64_t, uint32_t> sizes;
        for (int pass = 0; pass < 2; pass++) for (uint32_t at : pointers) {
            if (at < 3 || at + 13 > commands.size() || commands[at - 3] != 0x50 || commands[at - 2] || commands[at - 1] < 0x10 || commands[at - 1] > 0x1b) continue;
            uint64_t p;
            uint32_t n;
            memcpy(&p, &commands[at], 8);
            memcpy(&n, &commands[at + 8], 4);
            uint32_t& size = sizes[p];
            size = std::max(size, __builtin_bswap32(n));
            n = __builtin_bswap32(size);
            memcpy(&commands[at + 8], &n, 4);
        }
        for (uint32_t at : pointers) {
            uint64_t p;
            if (at + 8 > commands.size()) { printf("the record is damaged\n"); return 1; }
            memcpy(&p, &commands[at], 8);
            p = __builtin_bswap64(__builtin_bswap64(p) + (uint64_t)memory.data());
            memcpy(&commands[at], &p, 8);
        }
        double start = Now();
        gx_main::Picture picture;
        if (!gx_main::BeginPicture()) { printf("no picture was begun\n"); return 1; }
        gx_main::Commands(commands.data(), commands.size());
        if (!gx_main::EndPictureAndRead(&picture)) { printf("picture %u could not be read\n", h[0]); faults++; continue; }
        gx_main::Counters c = gx_main::LastPicture();
        printf("picture %u: %ux%u, %.1f ms with reading; draws %u + %u joined, KB: vertices %u, indices %u, uniforms %u, arrays %u, textures %u; pipelines made so far %u\n", h[0], picture.width,
            picture.height, Now() - start, c.draws, c.merged_draws, c.vertex_bytes / 1024, c.index_bytes / 1024, c.uniform_bytes / 1024, c.storage_bytes / 1024, c.texture_bytes / 1024, c.pipelines_made);
        char name[1024];
        snprintf(name, sizeof name, "%s/s%05u.ppm", argv[2], h[0]);
        FILE* out = fopen(name, "wb");
        if (!out) { printf("%s cannot be written\n", name); return 1; }
        fprintf(out, "P6\n%u %u\n255\n", picture.width, picture.height);
        for (size_t i = 0; i < picture.rgba.size(); i += 4) fwrite(&picture.rgba[i], 1, 3, out);
        fclose(out);
    }
    if (rounds > 0) {
        double start = Now(), cpu = CpuNow(), hand = 0;
        for (int i = 0; i < rounds; i++) {
            if (!gx_main::BeginPicture()) { i--; continue; }
            double t = Now();
            gx_main::Commands(commands.data(), commands.size());
            gx_main::EndPicture();
            hand += Now() - t;
        }
        gx_main::WaitUntilDrawn();
        printf("%d times the last picture: %.2f ms each, of it %.2f ms between the first command and the end of the picture; %.2f ms processor time of all threads\n", rounds, (Now() - start) / rounds, hand / rounds, (CpuNow() - cpu) / rounds);
    }
    gx_main::Stop();
    fflush(stdout);
    _exit(faults != 0);
}
