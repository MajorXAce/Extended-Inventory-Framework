# Extended Inventory Framework source

**Want to add weapon slots with your own mod?** Start with the [modding guide](sdk/README.md) and its example. You don't need to build EIF.

The rest of this repository builds standalone EIF.

## Rebuild

Use Python 3.13, Visual Studio 18 Build Tools with MSVC 14.51.36231 and Windows SDK 10.0.28000.0. Open an x64 Visual Studio developer command prompt in the extracted source directory and run the following command with a new output directory.

```bat
py -3.13 -B rebuild.py out/standalone-build
```

The script checks the build inputs and compares the resulting DLL with the released binary. See LICENSE, LICENSE-SCOPE.md and NOTICE.md for license and attribution details.

Expected SHA-256 for `eif-standalone.dll`

`20ec3a26f0423079effb7f881edee9fa78b746b5fdb544491d3f304e31ba6b06`
