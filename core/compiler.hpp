#pragma once

// NomadOS 跨工具链属性原语：当前支持 GNU / Clang（含 Arm Compiler 6 armclang），预留 IAR 扩展点。
#if defined(__GNUC__) || defined(__clang__)
#define NOMADOS_WEAK              [[gnu::weak]]
#define NOMADOS_USED_SECTION(sec) [[gnu::used, gnu::section(sec)]]
#elif defined(__ICCARM__)
#define NOMADOS_ATTR_STR(x)       #x
#define NOMADOS_PRAGMA(x)         _Pragma(NOMADOS_ATTR_STR(x))
#define NOMADOS_WEAK              __weak
#define NOMADOS_USED_SECTION(sec) __root NOMADOS_PRAGMA(location=sec)
#else
#error "Unsupported compiler for NomadOS attributes"
#endif
