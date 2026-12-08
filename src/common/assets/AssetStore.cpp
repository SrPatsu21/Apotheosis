#include "common/assets/AssetStore.hpp"

#include <stdexcept>
#include <string_view>

namespace
{
    // Namespace and asset name: lowercase ASCII, digits and underscore.
    bool isNameChar(char c)
    {
        return (c >= 'a' && c <= 'z') ||
               (c >= '0' && c <= '9') ||
               c == '_';
    }

    bool isAlnum(char c)
    {
        return (c >= 'a' && c <= 'z') ||
               (c >= 'A' && c <= 'Z') ||
               (c >= '0' && c <= '9');
    }

    // Version: ASCII letters, digits, '.' and '_' (for example "1.0.0_m1").
    bool isVersionChar(char c)
    {
        return isAlnum(c) || c == '.' || c == '_';
    }

    bool isValidName(std::string_view s)
    {
        if (s.empty())
            return false;

        for (char c : s)
            if (!isNameChar(c))
                return false;

        return true;
    }

    bool isValidVersion(std::string_view s)
    {
        // Must start with an alphanumeric character, which also rejects "." and "..".
        if (s.empty() || !isAlnum(s.front()))
            return false;

        for (char c : s)
            if (!isVersionChar(c))
                return false;

        return true;
    }
}

AssetStore::AssetStore(
    std::filesystem::path root
) :
    root(std::move(root))
{
}

bool AssetStore::isValidAssetId(
    const std::string& assetId
)
{
    const size_t firstSlash = assetId.find('/');

    if (firstSlash == std::string::npos)
        return false;

    const size_t secondSlash = assetId.find('/', firstSlash + 1);

    if (secondSlash == std::string::npos)
        return false;

    // A third slash means more than three segments (or a trailing slash).
    if (assetId.find('/', secondSlash + 1) != std::string::npos)
        return false;

    const std::string_view id(assetId);

    return
        isValidName(id.substr(0, firstSlash)) &&
        isValidVersion(id.substr(firstSlash + 1, secondSlash - firstSlash - 1)) &&
        isValidName(id.substr(secondSlash + 1));
}

AssetHandle AssetStore::resolve(
    const std::string& assetId
)
{
    // Already interned ids were validated the first time.
    auto it = handles.find(assetId);

    if (it != handles.end())
        return it->second;

    if (!isValidAssetId(assetId))
    {
        throw std::invalid_argument(
            "AssetStore: invalid asset id '" + assetId +
            "' (expected <namespace>/<version>/<asset-name>)"
        );
    }

    const std::filesystem::path modelPath = root / assetId / MODEL_FILE_NAME;

    if (!std::filesystem::exists(modelPath))
    {
        throw std::runtime_error(
            "AssetStore: model file not found: " + modelPath.string()
        );
    }

    const AssetHandle handle = static_cast<AssetHandle>(ids.size());

    ids.push_back(assetId);
    handles.emplace(assetId, handle);

    return handle;
}

const std::string& AssetStore::idOf(
    AssetHandle handle
) const
{
    return ids.at(handle);
}

std::filesystem::path AssetStore::directoryOf(
    AssetHandle handle
) const
{
    return root / idOf(handle);
}

std::filesystem::path AssetStore::modelPathOf(
    AssetHandle handle
) const
{
    return directoryOf(handle) / MODEL_FILE_NAME;
}