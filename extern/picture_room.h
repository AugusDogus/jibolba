// Included before every file of Aurora that draws (extern/CMakeLists.txt): larger buffers for the data of one picture. D_KrashKourse draws 59,000 times in one, with 4.1 MB of
// vertices and 3.5 MB of indices. Aurora has room for 5 and 2 and ends the program without a word when that is not enough. The names below belong to its constants,
// which get another value and leave their old one to a second name. A new Aurora with other names does not compile, or fails here.
#pragma once
#define VertexBufferSize VertexBufferSize = 8 << 20; inline constexpr uint64_t AurorasVertexBufferSize
#define IndexBufferSize IndexBufferSize = 8 << 20; inline constexpr uint64_t AurorasIndexBufferSize
#include AURORA_RESOURCES
#undef VertexBufferSize
#undef IndexBufferSize
static_assert(aurora::gfx::VertexBufferSize == 8 << 20 && aurora::gfx::AurorasVertexBufferSize < 8 << 20 && aurora::gfx::IndexBufferSize == 8 << 20 && aurora::gfx::AurorasIndexBufferSize < 8 << 20);
