# Third-party dependencies

These files are vendored (copied into this project) so the build does not need
a package manager or network access.

| Library | Version (git tag) | Files here | License | Source |
|---|---|---|---|---|
| cpp-httplib | v0.67.0 (`CPPHTTPLIB_VERSION "0.67.0"`) | `httplib.h`, `LICENSE.cpp-httplib` | MIT | https://github.com/yhirose/cpp-httplib |
| nlohmann/json | v3.12.0 (`NLOHMANN_JSON_VERSION_*` = 3.12.0) | `nlohmann/json.hpp`, `nlohmann/LICENSE.MIT` | MIT | https://github.com/nlohmann/json |

The web font is not part of the C++ build. It lives with the frontend, in
`frontend/assets/fonts/`:

| Font | Version | Files here | License | Source |
|---|---|---|---|---|
| DM Sans (Latin, variable weight) | 5.3.0 (npm `@fontsource-variable/dm-sans` 5.3.0) | `frontend/assets/fonts/dm-sans-latin-wght-normal.woff2`, `frontend/assets/fonts/LICENSE-DM-Sans.txt` | SIL Open Font License 1.1 | https://www.npmjs.com/package/@fontsource-variable/dm-sans |

## How the files were obtained

1. The newest stable release tag of each repository was listed with
   `git ls-remote --tags --refs` against the official GitHub repository.
2. The single-header file was downloaded from the official repository at that
   tag, for example
   `https://raw.githubusercontent.com/nlohmann/json/v3.12.0/single_include/nlohmann/json.hpp`.
3. The version number written inside each file was checked against the tag.

## SHA-256 checksums

```
3ec770608b295d12bf7bb6cca47f4b8249f6e15261e2587ba0b288f4bfc397ce  httplib.h
aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63  nlohmann/json.hpp
```

Frontend font checksum:

```
9fea608a947e67020c33cad9a6fe3d60c54119dfb8cff87768a8117a15ed7543  frontend/assets/fonts/dm-sans-latin-wght-normal.woff2
```

To verify the files again on another machine:

```
shasum -a 256 third_party/httplib.h third_party/nlohmann/json.hpp
```

## Network use

Building this project does not use the network. Only the one-time download
step above needed network access.
