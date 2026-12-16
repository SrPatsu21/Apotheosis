#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

/**
 * Process-local handle for an asset, handed out by the AssetStore.
 *
 * It is NOT stable across processes and must never be sent over the network.
 * The network uses the canonical asset id string
 * ("namespace/version/asset-name"); each side interns it into its own handle.
 */
using AssetHandle = uint32_t;

constexpr AssetHandle INVALID_ASSET_HANDLE = 0xFFFFFFFFu;

/**
 * Identifies one submesh of one asset. Used as the key of everything that is
 * built per submesh (BLAS, collision parts, ...), on both client and server.
 */
struct SubMeshKey
{
    AssetHandle asset = INVALID_ASSET_HANDLE;
    uint32_t submeshIndex = 0;

    bool operator==(const SubMeshKey&) const = default;

    uint64_t packed() const
    {
        return (static_cast<uint64_t>(asset) << 32) | submeshIndex;
    }
};

struct SubMeshKeyHasher
{
    size_t operator()(const SubMeshKey& key) const noexcept
    {
        return std::hash<uint64_t>()(key.packed());
    }
};