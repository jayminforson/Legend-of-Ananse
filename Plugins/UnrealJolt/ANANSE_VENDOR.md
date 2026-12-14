# UnrealJolt in Legend of Ananse (spike)

Vendored copies, MIT licensed. The licences are kept: `LICENSE`, and `Source/ThirdParty/UnrealJoltLibrary/JoltPhysics/LICENSE`.

- UnrealJolt: https://github.com/Yadhu-S/UnrealJolt, commit fcfaae3ab98c2dfccbe9b15870d0030fe7fdbada
- Jolt Physics: https://github.com/jrouwe/JoltPhysics, commit e77f175595e64cb44218cc9d9d56fc365ad0e36a (v5.6.0)

Only Jolt's library sources and CMake build are kept. Its Assets, Docs, Samples, tests and viewer are left out; the build doesn't use them (TARGET_* options are OFF).

## Changes for UE 5.7.4 on macOS
All of them are in `Source/ThirdParty/UnrealJoltLibrary/UnrealJoltLibrary.Build.cs`:
- cmake paths are quoted, so a project path with spaces works.
- Jolt is built static (libJolt.a), which is what the link step expects. It was set up as a shared library before.
- The CMAKE_BUILD_TYPE is set, because Unix Makefiles is a single-configuration generator.
- Jolt is built for the host architecture (x86_64 on Intel Macs). It was hard-coded to arm64 before.
- The macOS deployment target is 14.0. Jolt's Metal compute code needs 13.0 or newer.
- Asserts are on and the profiler is off in Debug/Release, matching the module's defines. A mismatch aborts at start-up in RegisterTypes.

## Building
The build needs `cmake` on PATH. A free one: `python3 -m venv ~/.venvs/ananse-cmake && ~/.venvs/ananse-cmake/bin/pip install cmake`. Then run Build.sh with `PATH="$HOME/.venvs/ananse-cmake/bin:$PATH"`.

## Ananse changes (feature/jolt-props)
- `UJoltSubsystem::RemoveDynamicBody(AActor*)`: takes a body added with AddDynamicBody back out (shards despawn, settled props stop simulating).
- `UJoltSettings`: the debug renderer is off by default (it drew every body as wireframe in game). `Config/DefaultJolt.ini` sets the same.
