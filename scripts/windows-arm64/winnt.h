// Windows ARM64 builds only: package-windows.ps1 puts this folder first in INCLUDE.
//
// Blood compiles fetched packages such as `ui` with inline assembly off. The ARM64 <winnt.h>
// includes clang's <intrin.h>, whose __nop() is written as `__asm__ volatile("nop");`. Read that
// header once with the statement spelled as clang's builtin, which emits the same instruction.
// Any other inline assembly is still refused. Delete this when Blood builds `ui` without it.
#pragma once
#define __asm__ __builtin_arm_nop()
#define volatile(text)
#include <intrin.h>
#undef volatile
#undef __asm__
#include_next <winnt.h>
