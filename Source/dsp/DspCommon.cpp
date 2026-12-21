#include "DspCommon.h"

#if defined(__SSE__) || defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__)
 #include <xmmintrin.h>
 #define PHYSIKA_X86 1
#endif

namespace physika
{
ScopedFlushDenormals::ScopedFlushDenormals() noexcept
{
   #if PHYSIKA_X86
    previous = (intptr_t) _mm_getcsr();
    _mm_setcsr ((unsigned) previous | 0x8040u); // FTZ | DAZ
   #elif defined(__aarch64__)
    uint64_t fpcr;
    asm volatile ("mrs %0, fpcr" : "=r"(fpcr));
    previous = (intptr_t) fpcr;
    asm volatile ("msr fpcr, %0" :: "r"(fpcr | (1ull << 24)));
   #endif
}

ScopedFlushDenormals::~ScopedFlushDenormals() noexcept
{
   #if PHYSIKA_X86
    _mm_setcsr ((unsigned) previous);
   #elif defined(__aarch64__)
    uint64_t fpcr = (uint64_t) previous;
    asm volatile ("msr fpcr, %0" :: "r"(fpcr));
   #endif
}
} // namespace physika
