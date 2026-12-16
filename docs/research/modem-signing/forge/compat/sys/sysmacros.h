#ifndef _SYS_SYSMACROS_STUB_H
#define _SYS_SYSMACROS_STUB_H
#define major(x) ((int)((((x) >> 8) & 0xfff) | (((x) >> 32) & ~0xfff)))
#define minor(x) ((int)(((x) & 0xff) | (((x) >> 12) & ~0xff)))
#define makedev(ma,mi) ((dev_t)(((ma) << 8) | ((mi) & 0xff) | (((ma) & ~0xfff) << 32) | (((mi) & ~0xff) << 12)))
#endif
