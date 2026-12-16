#ifndef _ASM_BYTEORDER_STUB_H
#define _ASM_BYTEORDER_STUB_H
#include <libkern/OSByteOrder.h>
#define __cpu_to_le16(x) OSSwapHostToLittleInt16(x)
#define __cpu_to_le32(x) OSSwapHostToLittleInt32(x)
#define __cpu_to_le64(x) OSSwapHostToLittleInt64(x)
#define __le16_to_cpu(x) OSSwapLittleToHostInt16(x)
#define __le32_to_cpu(x) OSSwapLittleToHostInt32(x)
#define __le64_to_cpu(x) OSSwapLittleToHostInt64(x)
#define __cpu_to_be16(x) OSSwapHostToBigInt16(x)
#define __cpu_to_be32(x) OSSwapHostToBigInt32(x)
#define __cpu_to_be64(x) OSSwapHostToBigInt64(x)
#define __be16_to_cpu(x) OSSwapBigToHostInt16(x)
#define __be32_to_cpu(x) OSSwapBigToHostInt32(x)
#define __be64_to_cpu(x) OSSwapBigToHostInt64(x)
#define cpu_to_le16 __cpu_to_le16
#define cpu_to_le32 __cpu_to_le32
#define cpu_to_le64 __cpu_to_le64
#define le16_to_cpu __le16_to_cpu
#define le32_to_cpu __le32_to_cpu
#define le64_to_cpu __le64_to_cpu
#define cpu_to_be16 __cpu_to_be16
#define cpu_to_be32 __cpu_to_be32
#define cpu_to_be64 __cpu_to_be64
#define be16_to_cpu __be16_to_cpu
#define be32_to_cpu __be32_to_cpu
#define be64_to_cpu __be64_to_cpu
#endif
