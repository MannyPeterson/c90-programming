/*
 * port.h - portability layer.
 *
 * Provides the fixed-width integer types (the only C99 feature this code
 * base allows), a C90 compile-time assertion, and hard checks for the
 * platform assumptions the code relies on. Every other header includes
 * this one first.
 *
 * Strict C90. On a toolchain with no <stdint.h>, define PORT_NO_STDINT_H
 * and the exact-width types are derived from <limits.h> instead.
 */
#ifndef PORT_H
#define PORT_H

#include <limits.h>
#include <stddef.h>

/* Fixed-width integer types */
#if !defined(PORT_NO_STDINT_H)

  #include <stdint.h>

  /* INT64_MAX is tested only to learn whether int64_t exists; the
   * <stdint.h> limit macros are never used as values. */
  #if defined(INT64_MAX)
    #define PORT_HAVE_INT64 1
  #endif /* if defined(INT64_MAX) */

#else /* derive the types from <limits.h> */

  #if (SCHAR_MAX == 127) && (SCHAR_MIN == (-127 - 1))
    typedef signed char   int8_t;
    typedef unsigned char uint8_t;
  #else /* if (SCHAR_MAX == 127) && (SCHAR_MIN == (-127 - 1)) */
    #error "port.h: no two's complement 8-bit type"
  #endif /* if (SCHAR_MAX == 127) && (SCHAR_MIN == (-127 - 1)) */

  #if (SHRT_MAX == 32767) && (SHRT_MIN == (-32767 - 1))
    typedef short          int16_t;
    typedef unsigned short uint16_t;
  #else /* if (SHRT_MAX == 32767) && (SHRT_MIN == (-32767 - 1)) */
    #error "port.h: no two's complement 16-bit type"
  #endif /* if (SHRT_MAX == 32767) && (SHRT_MIN == (-32767 - 1)) */

  #if (INT_MAX == 2147483647) && (INT_MIN == (-2147483647 - 1))
    typedef int           int32_t;
    typedef unsigned int  uint32_t;
  #elif (LONG_MAX == 2147483647L) && (LONG_MIN == (-2147483647L - 1L))
    typedef long          int32_t;
    typedef unsigned long uint32_t;
  #else /* if (INT_MAX == 2147483647) && (INT_MIN == (-2147483647 - 1)) */
    #error "port.h: no two's complement 32-bit type"
  #endif /* if (INT_MAX == 2147483647) && (INT_MIN == (-2147483647 - 1)) */

  /* C90 has no long long: a 64-bit type exists only where long is 64
   * bits. */
  #if ((LONG_MAX >> 31) >> 31) == 1L
    typedef long          int64_t;
    typedef unsigned long uint64_t;
    #define PORT_HAVE_INT64 1
  #endif /* if ((LONG_MAX >> 31) >> 31) == 1L */

#endif /* PORT_NO_STDINT_H */

/* Limits for the fixed-width types. Only the types themselves are
 * allowed from <stdint.h>, so its INT32_MAX-style macros (and SIZE_MAX)
 * are not used; these work on both the <stdint.h> and derived paths.
 * They are expressions, not #if-usable constants. */
#define PORT_INT8_MAX     ((int8_t) 127)
#define PORT_INT8_MIN     ((int8_t) (-127 - 1))
#define PORT_UINT8_MAX    ((uint8_t) 255u)
#define PORT_INT16_MAX    ((int16_t) 32767)
#define PORT_INT16_MIN    ((int16_t) (-32767 - 1))
#define PORT_UINT16_MAX   ((uint16_t) 65535u)
#define PORT_INT32_MAX    ((int32_t) 2147483647L)
#define PORT_INT32_MIN    ((int32_t) (-2147483647L - 1L))
#define PORT_UINT32_MAX   ((uint32_t) 4294967295UL)
#if defined(PORT_HAVE_INT64)
  #define PORT_UINT64_MAX ((uint64_t) 0u - (uint64_t) 1u)
  #define PORT_INT64_MAX  ((int64_t) (PORT_UINT64_MAX >> 1))
  #define PORT_INT64_MIN  (-PORT_INT64_MAX - (int64_t) 1)
#endif /* if defined(PORT_HAVE_INT64) */
#define PORT_SIZE_MAX     ((size_t) -1)

/* Compile-time assertion (C90 has no _Static_assert).
 * Use at file scope only: PORT_STATIC_ASSERT(name, condition);
 * A false condition declares an array of size -1, which must fail. */
#define PORT_STATIC_ASSERT(name, cond) \
        typedef char port_static_assert_ ## name[(cond) ? 1 : -1]

/* Platform assumptions. Each one is implementation-defined in C90
 * (MISRA C Dir 1.1: document and check them). Remove a check only when
 * the code no longer depends on it. */
#if CHAR_BIT != 8
  #error "port.h: this code assumes 8-bit bytes"
#endif /* if CHAR_BIT != 8 */

#if (-1 & 3) != 3
  #error "port.h: this code assumes two's complement integers"
#endif /* if (-1 & 3) != 3 */

/* 16-bit int targets (AVR, MSP430, 8051, some DSPs) are legal C90. The
 * infrastructure templates assume 32-bit int; a module that has been
 * reviewed for 16-bit int (promotion of uint16_t to unsigned int, size_t
 * possibly 16 bits, int arithmetic limited to 32767) may build there with
 * -DPORT_ALLOW_16BIT_INT. See references/portability.md section 2. */
#if (INT_MAX < 2147483647) && !defined(PORT_ALLOW_16BIT_INT)
  #error "port.h: int is narrower than 32 bits (see PORT_ALLOW_16BIT_INT)"
#endif /* if (INT_MAX < 2147483647) && !defined(PORT_ALLOW_16BIT_INT) */

PORT_STATIC_ASSERT (int32_is_4_bytes, sizeof(int32_t) == 4u);
PORT_STATIC_ASSERT (uint32_is_4_bytes, sizeof(uint32_t) == 4u);

/* Number of elements in a true array (never a pointer; CERT ARR01-C rec.). */
#define PORT_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

#endif /* PORT_H */
