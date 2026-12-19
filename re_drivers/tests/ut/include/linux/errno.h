/* SPDX-License-Identifier: GPL-2.0-only */
/* Keep glibc's <errno.h> working: glibc includes <linux/errno.h> for the
 * numeric errno definitions, so forward to the host's asm-generic copies. */
#ifndef UT_LINUX_ERRNO_H
#define UT_LINUX_ERRNO_H
#include <asm-generic/errno-base.h>
#include <asm-generic/errno.h>
#include <ut_kernel.h>
#endif
