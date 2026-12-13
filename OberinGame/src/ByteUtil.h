#ifndef _BYTEUTIL
#define _BYTEUTIL

// anub this file is bare-minimum to support byte swapping routines for codewarrior
// CW provides Endian.h however CarbonLib nor any CW libs don't implement any of these
// this code is copy pasted from CFByteOrder.h as a stopgap solution in case a mach-o target
// is added in the future. a PEF target built from CW should just return the supplied arg

// Todo: This was removed, we need to determine if it is needed.
// #if defined(__MWERKS__) && defined(__POWERPC__)

#ifdef __cplusplus
extern "C" {
#endif

#define CF_INLINE static inline

CF_INLINE uint16_t CFSwapInt16(uint16_t arg)
{
#if defined(__i386__) && defined(__GNUC__)
    __asm__("xchgb %b0, %h0" : "+q"(arg));
    return arg;
#elif defined(__ppc__) && defined(__GNUC__)
    uint16_t result;
    __asm__("lhbrx %0,0,%1" : "=r"(result) : "r"(&arg), "m"(arg));
    return result;
#else
    uint16_t result;
    result = ((arg << 8) & 0xFF00) | ((arg >> 8) & 0xFF);
    return result;
#endif
}

CF_INLINE uint32_t CFSwapInt32(uint32_t arg)
{
#if defined(__i386__) && defined(__GNUC__)
    __asm__("bswap %0" : "+r"(arg));
    return arg;
#elif defined(__ppc__) && defined(__GNUC__)
    uint32_t result;
    __asm__("lwbrx %0,0,%1" : "=r"(result) : "r"(&arg), "m"(arg));
    return result;
#else
    uint32_t result;
    result = ((arg & 0xFF) << 24) | ((arg & 0xFF00) << 8) | ((arg >> 8) & 0xFF00) | ((arg >> 24) & 0xFF);
    return result;
#endif
}

CF_INLINE uint16_t CFSwapInt16BigToHost(uint16_t arg)
{
#if defined(__BIG_ENDIAN__)
    return arg;
#else
    return CFSwapInt16(arg);
#endif
}

CF_INLINE UInt32 CFSwapInt32BigToHost(UInt32 arg)
{
#if defined(__BIG_ENDIAN__)
    return arg;
#else
    return CFSwapInt32(arg);
#endif
}

CF_INLINE uint16_t CFSwapInt16HostToBig(uint16_t arg)
{
#if defined(__BIG_ENDIAN__)
    return arg;
#else
    return CFSwapInt16(arg);
#endif
}

CF_INLINE uint32_t CFSwapInt32HostToBig(uint32_t arg)
{
#if defined(__BIG_ENDIAN__)
    return arg;
#else
    return CFSwapInt32(arg);
#endif
}

// #endif

#ifdef __cplusplus
}
#endif

#endif //_BYTEUTIL