# SETUP

## VScode Extensions

### Needed

- Dev Containers \
    <https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-containers>
- Draw.io Integration
    <https://marketplace.visualstudio.com/items?itemName=hediet.vscode-drawio>

### Excential

- C/C++ Extension Pack \
    <https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools-extension-pack>
- Better C++ Syntax \
    <https://marketplace.visualstudio.com/items?itemName=jeff-hykin.better-cpp-syntax>
- markdownlint \
    <https://marketplace.visualstudio.com/items?itemName=DavidAnson.vscode-markdownlint>
- Better Comments \
    <https://marketplace.visualstudio.com/items?itemName=aaron-bond.better-comments>
- Trailing Spaces \
    <https://marketplace.visualstudio.com/items?itemName=shardulm94.trailing-spaces>
- Doxygen
    <https://marketplace.visualstudio.com/items?itemName=bbenoist.Doxygen>

### Highly Recommend

- Change Case \
    <https://marketplace.visualstudio.com/items?itemName=FinnTenzor.change-case>
- Easy CodeSnap \
    <https://marketplace.visualstudio.com/items?itemName=ArthurLobo.easy-codesnap>
- GitLens — Git supercharged \
    <https://marketplace.visualstudio.com/items?itemName=eamodio.gitlens>
- Better Readability Extension Pack \
    <https://marketplace.visualstudio.com/items?itemName=pinage404.better-readability-extension-pack>
- file-icons \
    <https://marketplace.visualstudio.com/items?itemName=file-icons.file-icons>

### Theme (recommendation)

- C/C++ Theme
    <https://marketplace.visualstudio.com/items?itemName=Xen.ccpp-theme>
- Dracula At Night \
    <https://marketplace.visualstudio.com/items?itemName=bceskavich.theme-dracula-at-night>
- GitHub Theme(any dark) \
    <https://marketplace.visualstudio.com/items?itemName=GitHub.github-vscode-theme>

## Docker

## SSH password (Docker secret)

The root SSH password is not stored in `docker-compose.yml`. It is read from a
Docker secret file. Create the file once, replacing `your-password` with the
password you want:

- Linux

  ```shell
  mkdir -p secrets build
  printf '%s' 'your-password' > secrets/ssh_root_password.txt
  chmod 600 secrets/ssh_root_password.txt
  printf 'secrets/\nbuild/\n' >> .gitignore
  ```

- Windows

  ```shell
  New-Item -ItemType Directory -Force secrets, build | Out-Null
  Set-Content -NoNewline -Path secrets\ssh_root_password.txt -Value 'your-password'
  Add-Content -Path .gitignore -Value "secrets/", "build/"
  ```

If the secret file is missing, the container still starts, but SSH password
login is disabled.

### Init container

```shell
docker compose up -d
```

### Connect to the container

<https://youtu.be/8gUtN5j4QnY>

or you can access it by VS Code or SSH (`ssh root@localhost -p 2222`, using the
password from the secret file).

- Run script
  - Linux Debug

    ```shell
    ./scripts/build_linux.sh
    ```

  - Linux Release

    ```shell
    ./scripts/build_linux_release.sh
    ```

  - Windows Debug

    ```shell
    ./scripts/build_windows.sh
    ```

  - Windows Release

    ```shell
    ./scripts/build_windows_release.sh
    ```

  - Others scripts

    ```shell
    ./scripts/build_all_debug.sh
    ./scripts/build_all_release.sh
    ./scripts/build_all.sh
    ```

## Build output

Build trees are created under `BUILD_ROOT` (`/build` in the container), which is
mapped to `./build` on the host:

| Script                        | Folder                      |
| ----------------------------- | --------------------------- |
| `build_linux.sh`              | `build/build`                 |
| `build_linux_release.sh`      | `build/build-release`         |
| `build_windows.sh`            | `build/build-windows`         |
| `build_windows_release.sh`    | `build/build-windows-release` |

To build somewhere else, change the `./build:/build` volume in `docker-compose.yml`.

## Textures and Models

### Textures

Only acept __.ktx2__; download [here on GitHub](https://github.com/KhronosGroup/KTX-Software).

#### To compile

- BaseColor (sRGB):

    ```shell
    toktx --t2 --genmipmap --encode uastc --uastc_quality 2 --zcmp --assign_oetf srgb basecolorOut.ktx2 basecolorInput.png
    ```

- Normal map (linear):

    ```shell
    toktx --t2 --genmipmap --encode uastc --uastc_quality 2 --zcmp --normal_mode normalOut.ktx2 normalInput.png
    ```

- Metallic/Roughness (linear):

    ```shell
    toktx --t2 --genmipmap --encode uastc --uastc_quality 2 --zcmp mrOut.ktx2 mrInput.png
    ```

### Models

In Blender or any other graphics software tool you prefer, export as __.glb__. The code does not accept other formats.
