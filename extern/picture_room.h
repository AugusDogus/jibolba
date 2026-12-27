// Included before every file of Aurora that draws (extern/CMakeLists.txt): other sizes of the buffers for the data of one picture. D_KrashKourse has 5.2 MB of vertices and 5.3 MB of
// indices in a very wide one; Aurora has room for 5 and 2 and ends the program without a word when that is not enough. Uniforms are at most 3.7 MB, arrays 1.7, and textures
// that find no room get buffers of their own, but Aurora keeps 24, 8 and 24. All this together it has five times in the memory that the graphics card reads: 320 MB,
// too much for a phone. Two pictures are on their way at a time, so three are enough: 96 MB.
// The names below belong to its constants, which get another value and leave their old one to a second name. A new Aurora with other names does not compile, or fails here.
#pragma once
#define VertexBufferSize VertexBufferSize = 8 << 20; inline constexpr uint64_t AurorasVertexBufferSize
#define IndexBufferSize IndexBufferSize = 8 << 20; inline constexpr uint64_t AurorasIndexBufferSize
#define UniformBufferSize UniformBufferSize = 8 << 20; inline constexpr uint64_t AurorasUniformBufferSize
#define StorageBufferSize StorageBufferSize = 4 << 20; inline constexpr uint64_t AurorasStorageBufferSize
#define TextureUploadSize TextureUploadSize = 4 << 20; inline constexpr uint64_t AurorasTextureUploadSize
#include AURORA_RESOURCES
#undef VertexBufferSize
#undef IndexBufferSize
#undef UniformBufferSize
#undef StorageBufferSize
#undef TextureUploadSize
#define StagingBufferCount StagingBufferCount = 3; inline constexpr size_t AurorasStagingBufferCount
#include AURORA_FRAME
#undef StagingBufferCount
static_assert(aurora::gfx::AurorasVertexBufferSize < 8 << 20 && aurora::gfx::AurorasIndexBufferSize < 8 << 20 && aurora::gfx::AurorasUniformBufferSize > 8 << 20
    && aurora::gfx::AurorasStorageBufferSize > 4 << 20 && aurora::gfx::AurorasTextureUploadSize > 4 << 20);
static_assert(aurora::gfx::detail::StagingBufferSize == 32 << 20 && aurora::gfx::detail::AurorasStagingBufferCount == 5 && aurora::gfx::detail::StagingBufferCount > aurora::gfx::detail::FrameSlotCount);
