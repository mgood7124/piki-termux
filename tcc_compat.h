#ifdef __TINYC__
#define __builtin_object_size(ptr, type) 0
#define __builtin_dynamic_object_size(ptr, type) 0
#define __builtin___memcpy_chk(dest, src, n, bos) memcpy(dest, src, n)
#define __builtin___memmove_chk(dest, src, n, bos) memmove(dest, src, n)
#define __builtin___memset_chk(dest, c, n, bos) memset(dest, c, n)
#define __builtin___strcpy_chk(dest, src, bos) strcpy(dest, src)
#define __builtin___strncpy_chk(dest, src, n, bos) strncpy(dest, src, n)
#define __builtin___strcat_chk(dest, src, bos) strcat(dest, src)
#define __builtin___strncat_chk(dest, src, n, bos) strncat(dest, src, n)
#define __builtin___sprintf_chk(dest, flag, bos, fmt, ...) sprintf(dest, fmt, ##__VA_ARGS__)
#define __builtin___snprintf_chk(dest, size, flag, bos, fmt, ...) snprintf(dest, size, fmt, ##__VA_ARGS__)
#define __builtin___vsprintf_chk(dest, flag, bos, fmt, ap) vsprintf(dest, fmt, ap)
#define __builtin___vsnprintf_chk(dest, size, flag, bos, fmt, ap) vsnprintf(dest, size, fmt, ap)
#endif
