# Lua 5.4.8 (vendored source)

- Upstream: https://www.lua.org/ftp/lua-5.4.8.tar.gz
- SHA-256 of the upstream tarball: `4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae`
- License: MIT (see `LICENSE` and the notice at the end of `src/lua.h`).
- Files under `src/` are an unmodified copy of the upstream `src/` directory.
- Only the core runtime and the selected safe libraries (base, string, table,
  math, utf8) are compiled and opened. The `io`, `os`, `package`, `debug`,
  `coroutine` and standalone `lua`/`luac` programs are intentionally not built
  into the add-on.

Lua is used as an embedded, sandboxed configuration language. The add-on does
not expose filesystem, process, memory, FFI or game-engine bindings to scripts.
