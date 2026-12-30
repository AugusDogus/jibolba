// Included before every file of Aurora that draws (extern/CMakeLists.txt). Split screen can need 6.7 MB of vertices and 5.6 MB of indices.
// Aurora has room for 5 and 2 and ends the program without a word when that is not enough. Keep its 8 MiB for arrays now that banks and skins
// can be subdivided. Allow 8 MiB for texture uploads so a painted 1024-square texture and its smaller levels fit together.
// Each level that does not fit gets a separate buffer. Aurora normally keeps 320 MiB of staging buffers.
// Two pictures are on their way at a time, so three buffers are enough, 120 MiB in all.
// The names below belong to its constants, which get another value and leave their old one to a second name. A new Aurora with other names does not compile, or fails here.
#pragma once
#define VertexBufferSize VertexBufferSize = 8 << 20; inline constexpr uint64_t AurorasVertexBufferSize
#define IndexBufferSize IndexBufferSize = 8 << 20; inline constexpr uint64_t AurorasIndexBufferSize
#define UniformBufferSize UniformBufferSize = 8 << 20; inline constexpr uint64_t AurorasUniformBufferSize
#define TextureUploadSize TextureUploadSize = 8 << 20; inline constexpr uint64_t AurorasTextureUploadSize
#include AURORA_RESOURCES
#undef VertexBufferSize
#undef IndexBufferSize
#undef UniformBufferSize
#undef TextureUploadSize
#define StagingBufferCount StagingBufferCount = 3; inline constexpr size_t AurorasStagingBufferCount
#include AURORA_FRAME
#undef StagingBufferCount
static_assert(aurora::gfx::AurorasVertexBufferSize < 8 << 20 && aurora::gfx::AurorasIndexBufferSize < 8 << 20 && aurora::gfx::AurorasUniformBufferSize > 8 << 20
    && aurora::gfx::StorageBufferSize == 8 << 20 && aurora::gfx::AurorasTextureUploadSize > 8 << 20);
static_assert(aurora::gfx::detail::StagingBufferSize == 40 << 20 && aurora::gfx::detail::AurorasStagingBufferCount == 5 && aurora::gfx::detail::StagingBufferCount > aurora::gfx::detail::FrameSlotCount);
