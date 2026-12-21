# Windows Candidate 0.2 build provenance

## Retained build evidence

- Compile container: rtnc-win-compile.
- Configured image ID:
  08e402fd42c567026353f7df60fb4f1b29930e6fb4963cb12cf1c6c31d167f63
- Configure image ID:
  c90cc0c15e4577e793dc65b1dd15de72aa0248f60c979c1bffeaf17c9ba552ad
- Build type: Release.
- GUI, wallet and tests enabled.
- Toolchain: depends/x86_64-w64-mingw32/toolchain.cmake.
- Build command: cmake --build build-windows -j2.

## Binary comparisons

Retained compile-container binaries matched the shared-folder
packaging inputs byte for byte.

SHA256:
- rtnc-cli.exe:
  70b4d002706f9ec68fbcf0e8cd7049ee9da26b82391aecd2485ceaf69f3030f3
- rtncd.exe:
  b94643d33b29935bd94646fd032031d197554ea10d59b444eb80fb6533b8a678
- Candidate 0.2 installer:
  8d27ebc9848485b65e7633e7037dcc561baf241a67486bcd51dc1d84b3e1ed4f

## Source comparison

Compared 1,962 tracked src files against published commit:
6f1f9e3ec3d755e3993ed8933fdb3263804819a6

1,961 matched. The sole difference was clientversion.cpp:
the Git archive export-subst placeholder was replaced by:
bdc46ff846b0e13833366db04971dd432cd8a73a

That recorded source commit is an ancestor of the published commit.
The launcher source also matched the shared-folder compilation input.

## Limits

This is retrospective provenance evidence, not a reproducible-build
verification. The comparison covered tracked src files, not the full
build inputs, dependencies, generated files or untracked additions.
The retained container has no .git directory.
This check did not extract and compare binaries inside the installer.
