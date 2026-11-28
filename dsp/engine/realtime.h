// PX_NONBLOCKING marks a function as real-time safe for RealtimeSanitizer.
//
// In the CI job built with -fsanitize=realtime and -DPX_RTSAN, it expands to
// Clang's [[clang::nonblocking]], and RTSan then aborts the test run if
// anything called from inside that function allocates, locks or makes a
// blocking system call (session rule 3). Everywhere else it is empty, so
// MSVC, GCC and ordinary Clang builds are unaffected.
#pragma once

#if defined(PX_RTSAN) && defined(__clang__) && __clang_major__ >= 20
  #define PX_NONBLOCKING [[clang::nonblocking]]
#else
  #define PX_NONBLOCKING
#endif
