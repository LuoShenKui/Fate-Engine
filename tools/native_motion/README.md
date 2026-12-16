# Native Walk retarget acceptance input

- Motion source: [Mesh2Motion CC0 assets](https://mesh2motion.org/) and the project's [CC0 license](https://github.com/Mesh2Motion/mesh2motion-app/blob/main/LICENSE-CC0.MD). The [published Walk GLB](https://app.mesh2motion.org/assets/human/animations/walk.glb) is pinned by its bytes in the tool; fork licenses are not used as authority.
- Model source: [Pixiv Sendagaya Shino, CC0](https://vroid.pixiv.help/hc/en-us/articles/360013482714-Sendagaya-Shino). Use the same pinned source as the existing character acceptance tests.
- The script converts 22 rotation tracks, preserves the clip timing, maps rest-space bases and adjusts the relative humanoid heading. Translation is intentionally not transferred: original Jolt movement owns root displacement. The output is a testable retargeted Walk, not sign-off for planted feet, style, or authored idle/jump animations. Assets and derived data are kept out of this repository.

The converter accepts the official GLB inputs, a local shared meshoptimizer decoder library and a new output path. For Linux, build the decoder from the existing pinned bgfx checkout:

    c++ -std=c++17 -O2 -fPIC -shared /path/to/bgfx/3rdparty/meshoptimizer/src/{vertexcodec,vertexfilter}.cpp -o /tmp/libfate-meshopt.so
    python3 tools/native_motion/retarget_mesh2motion_walk.py /asset/walk.glb /asset/Shino.vrm /tmp/libfate-meshopt.so /asset/shino-walk.json

In the opt-in Vulkan character suite set FATE_NATIVE_TEST_SHINO_VRM and FATE_NATIVE_TEST_SHINO_WALK to the local files. The default test suite continues to use the small original diagnostics without downloading anything.
