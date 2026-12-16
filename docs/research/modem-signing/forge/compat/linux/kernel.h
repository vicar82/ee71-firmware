#ifndef _LINUX_KERNEL_STUB_H
#define _LINUX_KERNEL_STUB_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <assert.h>
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define min_t(t,a,b) ((t)(a)<(t)(b)?(t)(a):(t)(b))
#define max_t(t,a,b) ((t)(a)>(t)(b)?(t)(a):(t)(b))
#define DIV_ROUND_UP(n,d) (((n)+(d)-1)/(d))
#define ALIGN(x,a) (((x)+(a)-1)&~((a)-1))
#define ARRAY_SIZE(x) (sizeof(x)/sizeof((x)[0]))
#define likely(x) __builtin_expect(!!(x),1)
#define unlikely(x) __builtin_expect(!!(x),0)
#define __force
#define __maybe_unused __attribute__((unused))
#define container_of(ptr,type,member) ({ const typeof(((type*)0)->member)*__mp=(ptr); (type*)((char*)__mp - offsetof(type,member)); })
#endif
#ifndef __always_inline
#define __always_inline inline __attribute__((always_inline))
#endif
#define pure __attribute__((pure))
#ifndef EUCLEAN
#define EUCLEAN 117
#endif
#ifndef O_LARGEFILE
#define O_LARGEFILE 0
#endif
