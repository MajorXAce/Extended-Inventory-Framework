# Extended Inventory Framework source

This archive builds standalone EIF. To add slots to your own mod, start with the public V1 SDK and its example. The headers here reproduce the provider build.

## Rebuild

Use Python 3.13, Visual Studio 18 Build Tools with MSVC 14.51.36231 and Windows SDK 10.0.28000.0. Open an x64 Visual Studio developer command prompt in the extracted source directory and run the following command with a new output directory.

```bat
py -3.13 -B rebuild.py out/standalone-build
```

The script checks the build inputs and compares the resulting DLL with the released binary. See LICENSE, LICENSE-SCOPE.md and NOTICE.md for license and attribution details.

Expected SHA-256 for `eif-standalone.dll`

`20ec3a26f0423079effb7f881edee9fa78b746b5fdb544491d3f304e31ba6b06`

## For mod authors

See the [public V1 SDK guide](sdk/README.md) and its three-slot example.
