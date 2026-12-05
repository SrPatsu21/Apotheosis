# Assets and Licenses

The [LICENSE](../LICENSE) covers the Software (code, shaders, build scripts and
documentation). It does NOT automatically cover assets such as 3D models
(.glb), textures (.ktx2), audio, fonts and other non-code content.

## Rule

Every asset may have a different license. The license of each asset must be
followed, including attribution, redistribution and commercial-use conditions.

## Layout

```text
assets/<namespace>/<version>/<asset-name>
```

### Namespace

| Namespace | Meaning |
| --- | --- |
| `default` | Official version of the game |
| `<name>_mod` | A mod |
| `server_<name>` | A server that differs from the official version |

### Version

- Either the game version alone (`1.2.3`) or the game version plus the model
  version, as `<game version>_<model version>` (for example `1.2.3_m12`).
- Several versions live side by side. A new version is created only when an
  asset changes.

### Asset name

- Lowercase ASCII, snake_case, no spaces.
- Unique inside its version folder.

### Identity

An asset is identified by `namespace + version + asset-name`, which is also its
path. Two assets cannot share the same path. The content hash only checks that
the file is intact; it is not the identity.

## Who sets the license

| Namespace | License of the assets |
| --- | --- |
| `default` | Set by the project maintainers, stated in the license file of the folder |
| `<name>_mod` | Set by the mod author |
| `server_<name>` | Set by the server operator |

The Apotheosis Community License does not apply to assets automatically.

## License file of each folder

Every `assets/<namespace>/<version>/` folder must contain a file named
`ASSETS_LICENSES.md` that lists each asset with:

| Field | Description |
| --- | --- |
| Asset name | The asset name inside the folder |
| Author | Who made it |
| Source | Link to where it was obtained |
| License | Name and version (for example CC0, CC BY 4.0) |
| Attribution | Exact text required, if any |
| Commercial use | Allowed or not |
| Redistribution / modification | Allowed or not |

## Distribution

The server never sends asset files. It only sends a manifest (namespace,
version, asset name and hash). The client downloads anything it is missing from
its built-in sources, or from a source that the server provides for that
server's own namespace, and checks the hash. Because of this:

- Only assets whose license allows redistribution may be listed in a download
  source.
- Server and mod operators are responsible for the licenses of the assets they
  point to.

## Compatibility

Assets whose license forbids commercial use, redistribution or modification
(for example CC BY-NC or CC BY-ND) must not be included in the `default`
namespace or in the public repository, because the project and the products
built on it may be commercial.

## Assets made by the project

Assets created by the project maintainers are licensed under
[to be defined, for example CC BY-SA 4.0 or the Apotheosis Community License],
unless a different license is stated in the license file of the folder.
