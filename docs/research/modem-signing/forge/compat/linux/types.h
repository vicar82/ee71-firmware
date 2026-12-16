#ifndef _LINUX_TYPES_STUB_H
#define _LINUX_TYPES_STUB_H
#include <stdint.h>
#include <sys/types.h>
typedef uint8_t  u8;  typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t   s8;  typedef int16_t  s16; typedef int32_t  s32; typedef int64_t  s64;
typedef uint8_t  __u8; typedef uint16_t __u16; typedef uint32_t __u32; typedef uint64_t __u64;
typedef int8_t   __s8; typedef int16_t __s16; typedef int32_t __s32; typedef int64_t __s64;
typedef long long loff_t;
#ifndef __bitwise__
#define __bitwise__
#endif
#endif
typedef u32 __le32; typedef u64 __le64; typedef u16 __le16; typedef u8 __le8;
typedef u32 __be32; typedef u64 __be64; typedef u16 __be16;
typedef u32 __sum16; typedef u64 __sum64; typedef u32 __wsum;
typedef long long __kernel_loff_t;
typedef long long __kernel_off_t;
