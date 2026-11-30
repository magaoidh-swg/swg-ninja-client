# DXVK 3.2 (vendored)

`d3d9.dll` is the 64-bit Direct3D 9 library of DXVK, a Direct3D 8 / 9 / 10 / 11 implementation on Vulkan by
Philip Rebohle and contributors (https://github.com/doitsujin/dxvk). It is the Vulkan renderer of the 64-bit
client: the graphics plugin loads it from `dxvk\d3d9.dll` beside `SwgClient_r.exe` (see
[docs/renderer.md](../../docs/renderer.md)).

| | |
|---|---|
| Version | 3.2 |
| Source | https://github.com/doitsujin/dxvk/releases/tag/v3.2 |
| Release archive | `dxvk-3.2.tar.gz`, SHA-256 `17449ed21602377971289eb2984750699825ac1bac3bbfa2426b2bba0f355692` |
| File | `x64/d3d9.dll` of that archive, unmodified, SHA-256 `d96bbb820d63b6a6eda58631136f16165776b2d2d6271da3f519825b27130b9d` |
| Licence | zlib/libpng, in [LICENSE](LICENSE) (the `LICENSE` file of the DXVK repository at tag `v3.2`) |

Only this one file of the release is used. The 32-bit files and the other libraries of the release
(`d3d11.dll`, `dxgi.dll` and so on) are not needed and are not included.

The x64 build copies `d3d9.dll` and the licence into `bin\dxvk` of the build directory (as `d3d9.dll` and
`LICENSE.txt`), and `scripts\build\Package.ps1 -Arch x64` puts them into the package.

To update DXVK: download the release archive from the URL above (with the new version), check its SHA-256
against the one GitHub shows for the release, replace `d3d9.dll` with the archive's `x64/d3d9.dll` and
`LICENSE` with the repository's `LICENSE` at the same tag, and update the table above.
