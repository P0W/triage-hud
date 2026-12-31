#!/bin/sh
# Linux development only: BLOOD_CC wrapper so the external `ui` package finds wgpu-native.
# Install it as <wgpu prefix>/bin/hud-cc; Blood only trusts <prefix>/include when the compiler
# lives in <prefix>/bin.
prefix="$(dirname "$(dirname "$(readlink -f "$0")")")"
exec "${CLANG:-clang-19}" -DUI_LINUX_HAS_WGPU=1 -isystem "$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" "$@"
