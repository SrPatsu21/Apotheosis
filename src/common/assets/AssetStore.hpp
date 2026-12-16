#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/assets/AssetIdentity.hpp"

/**
 * Resolves asset ids to handles and to local paths.
 *
 * Canonical asset id: "<namespace>/<version>/<asset-name>", for example
 * "default/1.0.0_m1/floor". Exactly three segments, no leading or trailing
 * slash. The id is also the path below the assets root:
 *
 *   <root>/<namespace>/<version>/<asset-name>/model.gltf
 *
 * Only canonical ids are accepted, so one asset can never end up with two
 * handles. Ids may come from the network (server manifest), so they are
 * validated against path traversal before they touch the file system.
 *
 * Not thread-safe.
 */
class AssetStore
{
public:

    /// Fixed model file name inside every asset folder.
    static constexpr const char* MODEL_FILE_NAME = "model.gltf";

    explicit AssetStore(
        std::filesystem::path root = "assets"
    );

    /// Validates the id, checks that the model file exists and interns it.
    /// Throws std::invalid_argument (bad id) or std::runtime_error (missing file).
    AssetHandle resolve(
        const std::string& assetId
    );

    /// Canonical id of a handle. Throws std::out_of_range for an unknown handle.
    const std::string& idOf(
        AssetHandle handle
    ) const;

    /// <root>/<id>
    std::filesystem::path directoryOf(
        AssetHandle handle
    ) const;

    /// <root>/<id>/model.gltf
    std::filesystem::path modelPathOf(
        AssetHandle handle
    ) const;

    /// Pure syntax check, no file system access.
    static bool isValidAssetId(
        const std::string& assetId
    );

private:

    std::filesystem::path root;

    std::vector<std::string> ids;
    std::unordered_map<std::string, AssetHandle> handles;
};