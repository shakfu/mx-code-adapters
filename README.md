# mx-code-adapters

Language editors for Max/MSP, built on [mx-code](https://github.com/shakfu/mx-code).
Each adapter is developed and tested here, then copied into its host repo.

| Adapter | Host | Object | Needs from `source/thirdparty/` |
|-|-|-|-|
| `py_code` | py | [py] | `tree-sitter-python`, `nlohmann` |
| `joy_code` | joy-max | [joy], [joy~], [dsp_graph~] | `tree-sitter-joy`, `tree-sitter-joydsp` |
| `csnd_code` | csound_tilde | [csound~] | `tree-sitter-csound` |
| `ck_code` | chuck-max | [chuck~] | `tree-sitter-chuck` |

## Build

Submodules: `source/max-sdk-base` and `source/thirdparty/mx-code`, as in each host.
mx-code builds against this repo's Max SDK, not its own.

```sh
make setup                   # submodules, symlink into Max's Packages
make test                    # adapters and their tests
make test MXCODE_DIR=../mx-code  # against another mx-code checkout
```

`py_code` starts its language server with `lsp/process_posix.cpp` or
`lsp/process_win.cpp`; `-DPYC_LSP=OFF` builds it without one.

## Copying an adapter into its host

A host uses the same layout (`source/projects/`, `source/thirdparty/`), and an
adapter's paths are relative to it. Copy the adapter folder and the
`source/thirdparty/` folders the table lists. Then, in the host:

```cmake
add_subdirectory(source/thirdparty/mx-code) # after MAX_SDK_BASE is set
```

The host's loop over `source/projects/*` then builds the adapter.
