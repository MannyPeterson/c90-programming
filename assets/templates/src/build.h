/*
 * build.h - build mode selection.
 *
 * Exactly two modes exist: BUILD_DEBUG and BUILD_RELEASE. Pick one by
 * editing the default below, or by passing -DBUILD_DEBUG or
 * -DBUILD_RELEASE on the compiler command line. Never test NDEBUG or a
 * compiler-specific macro to decide the mode.
 */
#ifndef BUILD_H
#define BUILD_H

#if defined(BUILD_DEBUG) && defined(BUILD_RELEASE)
  #error "build.h: BUILD_DEBUG and BUILD_RELEASE are both defined"
#endif /* if defined(BUILD_DEBUG) && defined(BUILD_RELEASE) */

#if !defined(BUILD_DEBUG) && !defined(BUILD_RELEASE)
  #define BUILD_DEBUG 1 /* default mode: change to BUILD_RELEASE to ship */
#endif /* if !defined(BUILD_DEBUG) && !defined(BUILD_RELEASE) */

#endif /* BUILD_H */
