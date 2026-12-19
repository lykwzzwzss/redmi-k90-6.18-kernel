/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Clean-room legacy TEE UAPI header used by the SIL ABI lock test.
 *
 * The 11 structures and 9 ioctl commands below are the ones proven from the
 * vendor mitee_dlkm.ko and vendor HAL binaries (mitee/SPEC.md §4.3/§4.4,
 * HAL_CROSSCHECK.md).  They are ABI-identical to the legacy subset of
 * Linux 6.18 include/uapi/linux/tee.h used by mitee/src/mitee.h.
 */
#ifndef MITEE_UAPI_H
#define MITEE_UAPI_H

#include <stdint.h>
#include <sys/ioctl.h>

#define TEE_IOC_MAGIC	0xa4
#define TEE_IOC_BASE	0
#define TEE_IOCTL_UUID_LEN	16

struct tee_ioctl_version_data {
	uint32_t impl_id;
	uint32_t impl_caps;
	uint32_t gen_caps;
};

struct tee_ioctl_shm_alloc_data {
	uint64_t size;
	uint32_t flags;
	int32_t id;
};

struct tee_ioctl_buf_data {
	uint64_t buf_ptr;
	uint64_t buf_len;
};

struct tee_ioctl_param {
	uint64_t attr;
	uint64_t a;
	uint64_t b;
	uint64_t c;
};

struct tee_ioctl_open_session_arg {
	uint8_t uuid[TEE_IOCTL_UUID_LEN];
	uint8_t clnt_uuid[TEE_IOCTL_UUID_LEN];
	uint32_t clnt_login;
	uint32_t cancel_id;
	uint32_t session;
	uint32_t ret;
	uint32_t ret_origin;
	uint32_t num_params;
	struct tee_ioctl_param params[];
};

struct tee_ioctl_invoke_arg {
	uint32_t func;
	uint32_t session;
	uint32_t cancel_id;
	uint32_t ret;
	uint32_t ret_origin;
	uint32_t num_params;
	struct tee_ioctl_param params[];
};

struct tee_ioctl_cancel_arg {
	uint32_t cancel_id;
	uint32_t session;
};

struct tee_ioctl_close_session_arg {
	uint32_t session;
};

struct tee_iocl_supp_recv_arg {
	uint32_t func;
	uint32_t num_params;
	struct tee_ioctl_param params[];
};

struct tee_iocl_supp_send_arg {
	uint32_t ret;
	uint32_t num_params;
	struct tee_ioctl_param params[];
};

struct tee_ioctl_shm_register_data {
	uint64_t addr;
	uint64_t length;
	uint32_t flags;
	int32_t id;
};

#define TEE_IOC_VERSION		_IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 0, \
				     struct tee_ioctl_version_data)
#define TEE_IOC_SHM_ALLOC	_IOWR(TEE_IOC_MAGIC, TEE_IOC_BASE + 1, \
				      struct tee_ioctl_shm_alloc_data)
#define TEE_IOC_OPEN_SESSION	_IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 2, \
				     struct tee_ioctl_buf_data)
#define TEE_IOC_INVOKE		_IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 3, \
				     struct tee_ioctl_buf_data)
#define TEE_IOC_CANCEL		_IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 4, \
				     struct tee_ioctl_cancel_arg)
#define TEE_IOC_CLOSE_SESSION	_IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 5, \
				     struct tee_ioctl_close_session_arg)
#define TEE_IOC_SUPPL_RECV	_IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 6, \
				     struct tee_ioctl_buf_data)
#define TEE_IOC_SUPPL_SEND	_IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 7, \
				     struct tee_ioctl_buf_data)
#define TEE_IOC_SHM_REGISTER	_IOWR(TEE_IOC_MAGIC, TEE_IOC_BASE + 9, \
				      struct tee_ioctl_shm_register_data)

#endif /* MITEE_UAPI_H */
