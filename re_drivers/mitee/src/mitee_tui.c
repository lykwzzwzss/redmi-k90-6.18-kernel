// SPDX-License-Identifier: GPL-2.0-only
/*
 * MiTEE TUI character devices /dev/mitee-tui and /dev/mitee-tui-supp
 * (SPEC §8).  The vendor command path depends on a firmware RPC 0x5a
 * callback and on transporting a tee_shm pointer in params[2].c.  Neither
 * the callback registration nor that pointer/token translation can be
 * verified offline, so U45/U46 remain BLOCKED for a full implementation.
 *
 * Safe degradation: mitee_tui_init() does not create /dev/mitee-tui or
 * /dev/mitee-tui-supp and does not call SMC connect/signal.  The disabled
 * ioctl code below is kept only as the future implementation sketch; no
 * firmware event can reach it.  Core RPC 0x5a also returns NOT_SUPPORTED.
 */
#include "mitee.h"
#include <linux/poll.h>
#include <linux/anon_inodes.h>
#include <linux/vmalloc.h>
#include <linux/file.h>
#include <linux/fs.h>

#define TUI_MAGIC_MASK		0xff00
#define TUI_MAGIC		0x7400
#define TUI_IOC_CMD		0x7401
#define TUI_IOC_RECV_CMD	0x7402
#define TUI_IOC_SEND_RSP	0x7403
#define TUI_IOC_FREE		0x7404
#define TUI_IOC_SIGNAL		0x7405
#define TUI_IOC_REG_CB		0x7406
#define TUI_IOC_SHM_ALLOC	0x7407
#define TUI_IOC_SHM_FREE	0x7408

struct mitee_tui_shm {
	char name[16];
	int fd;
	int id;
	void *vaddr;
	size_t size;
	u32 flags;
	refcount_t refs;
};

struct mitee_tui {
	struct class *cls;
	struct class *supp_cls;
	dev_t devt;
	dev_t supp_devt;
	struct cdev cdev;
	struct cdev supp_cdev;
	struct device *dev;
	struct device *supp_dev;
	struct idr shm_idr;
	struct mutex lock;
	struct wait_queue_head event_wq;
	struct completion user_comp;
	u8 rsp[0x28];
	u32 rsp_id;
	bool rsp_valid;
	u32 user_cmd;
	u32 token;
	atomic_t event_active;
	atomic_t fileopened;
};

static struct mitee_tui *g_tui;

static int tui_shm_mmap(struct file *file, struct vm_area_struct *vma);
static int tui_shm_release(struct inode *inode, struct file *file);

static const struct file_operations tui_shm_fops = {
	.owner = THIS_MODULE,
	.mmap = tui_shm_mmap,
	.release = tui_shm_release,
};

static void tui_shm_put(struct mitee_tui_shm *shm)
{
	if (refcount_dec_and_test(&shm->refs)) {
		if (shm->vaddr)
			vfree(shm->vaddr);
		kfree(shm);
	}
}

static struct mitee_tui_shm *tui_shm_alloc(u64 size, u32 flags)
{
	struct mitee_tui *tui = g_tui;
	struct mitee_tui_shm *shm;
	void *va;
	int id;
	u64 alloc_size;

	if (!(flags & 1) || !size)
		return ERR_PTR(-EINVAL);
	if (size > SIZE_MAX - PAGE_SIZE)
		return ERR_PTR(-ENOMEM);
	alloc_size = PAGE_ALIGN(size);
	shm = kzalloc(sizeof(*shm), GFP_KERNEL);
	if (!shm)
		return ERR_PTR(-ENOMEM);
	va = vmalloc_user(alloc_size);
	if (!va) {
		kfree(shm);
		return ERR_PTR(-ENOMEM);
	}
	shm->vaddr = va;
	shm->size = alloc_size;
	shm->flags = flags | 2;
	shm->fd = -1;
	shm->id = -1;
	mutex_lock(&tui->lock);
	id = idr_alloc(&tui->shm_idr, shm, 1, 0, GFP_KERNEL);
	if (id >= 0) {
		shm->id = id;
		refcount_set(&shm->refs, 1);
	}
	mutex_unlock(&tui->lock);
	if (id < 0) {
		vfree(va);
		kfree(shm);
		return ERR_PTR(id);
	}
	return shm;
}

static struct mitee_tui_shm *tui_shm_get(int id)
{
	struct mitee_tui *tui = g_tui;
	struct mitee_tui_shm *shm;

	mutex_lock(&tui->lock);
	shm = idr_find(&tui->shm_idr, id);
	if (shm)
		refcount_inc(&shm->refs);
	mutex_unlock(&tui->lock);
	return shm;
}

static int tui_shm_mmap(struct file *file, struct vm_area_struct *vma)
{
	struct mitee_tui_shm *shm = file->private_data;
	unsigned long long pages, off;

	if (!shm || !(shm->flags & 2))
		return -EINVAL;
	pages = (vma->vm_end - vma->vm_start) >> PAGE_SHIFT;
	off = (unsigned long long)vma->vm_pgoff + pages;
	if (off > (shm->size >> PAGE_SHIFT))
		return -EINVAL;
	return remap_vmalloc_range(vma, shm->vaddr, vma->vm_pgoff);
}

static int tui_shm_release(struct inode *inode, struct file *file)
{
	tui_shm_put(file->private_data);
	return 0;
}

static int tui_open(struct inode *inode, struct file *file)
{
	struct mitee_tui *tui = g_tui;

	atomic_inc(&tui->fileopened);
	return 0;
}

static int tui_release(struct inode *inode, struct file *file)
{
	struct mitee_tui *tui = g_tui;

	atomic_dec(&tui->fileopened);
	return 0;
}

static __poll_t tui_poll(struct file *file, struct poll_table_struct *wait)
{
	struct mitee_tui *tui = g_tui;
	__poll_t mask = 0;

	poll_wait(file, &tui->event_wq, wait);
	if (atomic_xchg(&tui->event_active, 0))
		mask |= EPOLLIN | EPOLLRDNORM;
	return mask;
}

static long tui_ioctl_shm_alloc(struct mitee_tui *tui, unsigned long arg)
{
	struct {
		char name[16];
		u64 size;
		u32 flags;
		s32 id;
		s32 fd;
		u32 pad;
	} in;
	struct mitee_tui_shm *shm;
	struct file *file;
	int fd, id;
	long rc = 0;

	if (copy_from_user(&in, (void __user *)arg, sizeof(in)))
		return -EFAULT;
	if (in.flags != 0)
		return -EINVAL;
	shm = tui_shm_alloc(in.size, 1);
	if (IS_ERR(shm))
		return PTR_ERR(shm);
	/* name must be non-empty; force NUL termination in the anon name. */
	if (!in.name[0] || !memchr(in.name, 0, sizeof(in.name))) {
		rc = -EINVAL;
		goto err_put;
	}
	memcpy(shm->name, in.name, sizeof(shm->name));
	shm->name[sizeof(shm->name) - 1] = 0;

	fd = get_unused_fd_flags(O_RDWR);
	if (fd < 0) {
		rc = fd;
		goto err_put;
	}
	refcount_inc(&shm->refs);
	file = anon_inode_getfile(shm->name, &tui_shm_fops, shm, O_RDWR);
	if (IS_ERR(file)) {
		refcount_dec(&shm->refs);
		put_unused_fd(fd);
		rc = PTR_ERR(file);
		goto err_put;
	}
	shm->fd = fd;
	in.flags = 1;
	in.id = shm->id;
	in.fd = fd;
	if (copy_to_user((void __user *)arg, &in, sizeof(in))) {
		rc = -EFAULT;
		fput(file);
		put_unused_fd(fd);
		shm->fd = -1;
		goto err_put;
	}
	fd_install(fd, file);
	return 0;

err_put:
	mutex_lock(&tui->lock);
	id = shm->id;
	if (id >= 0)
		idr_remove(&tui->shm_idr, id);
	mutex_unlock(&tui->lock);
	tui_shm_put(shm);
	return rc;
}

static long tui_ioctl_shm_free(struct mitee_tui *tui, unsigned long arg)
{
	struct {
		char name[16];
		u64 size;
		u32 flags;
		s32 id;
		s32 fd;
		u32 pad;
	} in;
	struct mitee_tui_shm *shm;

	if (copy_from_user(&in, (void __user *)arg, sizeof(in)))
		return -EFAULT;
	if (in.flags != 0)
		return -EINVAL;
	mutex_lock(&tui->lock);
	shm = idr_find(&tui->shm_idr, in.id);
	if (shm)
		idr_remove(&tui->shm_idr, in.id);
	mutex_unlock(&tui->lock);
	if (!shm)
		return -EINVAL;
	tui_shm_put(shm);
	return 0;
}

static long tui_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct mitee_tui *tui = g_tui;
	long ret = 0;

	if ((cmd & TUI_MAGIC_MASK) != TUI_MAGIC)
		return -EINVAL;
	dev_info(tui->dev, "%s: mitee-tui module: ioctl 0x%x +++",
		 "tui_ioctl", cmd);
	switch (cmd) {
	case TUI_IOC_CMD:
		ret = 0;
		break;
	case TUI_IOC_RECV_CMD:
		if (copy_to_user((void __user *)arg, &tui->user_cmd, 4))
			ret = -EFAULT;
		break;
	case TUI_IOC_SEND_RSP: {
		struct {
			u64 buf;
			u64 len;
		} rsp;

		if (copy_from_user(&rsp, (void __user *)arg, sizeof(rsp))) {
			ret = -EFAULT;
			break;
		}
		if (rsp.len > sizeof(tui->rsp)) {
			ret = -EFAULT;
			break;
		}
		mutex_lock(&tui->lock);
		memset(tui->rsp, 0, sizeof(tui->rsp));
		if (rsp.len &&
		    copy_from_user(tui->rsp, (void __user *)rsp.buf, rsp.len)) {
			mutex_unlock(&tui->lock);
			ret = -EFAULT;
			break;
		}
		if (rsp.len >= 4)
			memcpy(&tui->rsp_id, tui->rsp, 4);
		tui->rsp_valid = true;
		complete(&tui->user_comp);
		mutex_unlock(&tui->lock);
		break;
	}
	case TUI_IOC_FREE:
		ret = 0;
		break;
	case TUI_IOC_SIGNAL: {
		int rc;

		if ((s32)tui->token < 0 || tui->token + 1U < 2)
			tui->token = mitee_smc_notify_connect(0, 0x0a0b0c0d);
		dev_info(tui->dev, "%s: mitee_tui check connect token: %x",
			 "tui_ioctl", tui->token);
		rc = mitee_smc_notify_signal(0, tui->token, 0x0c);
		if (rc)
			dev_err(tui->dev, "notify signal failed!, ret = %d", rc);
		ret = 0;
		break;
	}
	case TUI_IOC_REG_CB:
		/* UNVERIFIED U45: firmware RPC 0x5a dispatch is not wired up.
		 * Do not pretend the callback was registered: the vendor ioctl
		 * returns 0 but never delivers events in this clean-room build.
		 */
		dev_warn_ratelimited(tui->dev,
				     "%s: TUI RPC callback registration unsupported",
				     "tui_ioctl");
		ret = -EOPNOTSUPP;
		break;
	case TUI_IOC_SHM_ALLOC:
		ret = tui_ioctl_shm_alloc(tui, arg);
		break;
	case TUI_IOC_SHM_FREE:
		ret = tui_ioctl_shm_free(tui, arg);
		break;
	default:
		dev_err(tui->dev, "Unknown ioctl (%u)!", cmd);
		ret = -ENOTTY;
		break;
	}
	dev_info(tui->dev, "%s: mitee-tui module: ioctl 0x%x ret=%ld +++",
		 "tui_ioctl", cmd, ret);
	return ret;
}

static const struct file_operations tui_fops = {
	.owner = THIS_MODULE,
	.poll = tui_poll,
	.unlocked_ioctl = tui_ioctl,
	.compat_ioctl = tui_ioctl,
	.open = tui_open,
	.release = tui_release,
};

static __maybe_unused struct mitee_tui *tui_state_alloc(void)
{
	struct mitee_tui *tui;

	tui = kzalloc(sizeof(*tui), GFP_KERNEL);
	if (!tui)
		return NULL;
	mutex_init(&tui->lock);
	idr_init(&tui->shm_idr);
	init_waitqueue_head(&tui->event_wq);
	init_completion(&tui->user_comp);
	atomic_set(&tui->event_active, 0);
	atomic_set(&tui->fileopened, 0);
	tui->token = 0xffffffffU;
	return tui;
}

static __maybe_unused int tui_register_one(struct mitee_tui *tui, bool supp)
{
	struct class **cls = supp ? &tui->supp_cls : &tui->cls;
	struct cdev *cdev = supp ? &tui->supp_cdev : &tui->cdev;
	struct device **dev = supp ? &tui->supp_dev : &tui->dev;
	dev_t *devt = supp ? &tui->supp_devt : &tui->devt;
	const char *name = supp ? "mitee-tui-supp" : "mitee-tui";
	int rc;

	rc = alloc_chrdev_region(devt, 0, 1, name);
	if (rc)
		return rc;
	*cls = class_create(supp ? "tui_supp_cls" : "tui_cls");
	if (IS_ERR(*cls)) {
		rc = PTR_ERR(*cls);
		*cls = NULL;
		goto err_region;
	}
	cdev_init(cdev, &tui_fops);
	cdev->owner = THIS_MODULE;
	rc = cdev_add(cdev, *devt, 1);
	if (rc)
		goto err_class;
	*dev = device_create(*cls, NULL, *devt, NULL, "%s", name);
	if (IS_ERR(*dev)) {
		rc = PTR_ERR(*dev);
		*dev = NULL;
		cdev_del(cdev);
		goto err_class;
	}
	return 0;
err_class:
	class_destroy(*cls);
	*cls = NULL;
err_region:
	unregister_chrdev_region(*devt, 1);
	return rc;
}

static void tui_unregister_one(struct mitee_tui *tui, bool supp)
{
	struct class *cls = supp ? tui->supp_cls : tui->cls;
	struct cdev *cdev = supp ? &tui->supp_cdev : &tui->cdev;
	struct device *dev = supp ? tui->supp_dev : tui->dev;
	dev_t devt = supp ? tui->supp_devt : tui->devt;

	if (dev)
		device_destroy(cls, devt);
	if (cdev->ops)
		cdev_del(cdev);
	if (cls)
		class_destroy(cls);
	unregister_chrdev_region(devt, 1);
}

int mitee_tui_init(void)
{
	pr_warn_once("mitee_dlkm: TUI devices disabled: firmware RPC 0x5a path is not verified\n");
	return -EOPNOTSUPP;
}

void mitee_tui_exit(void)
{
	struct mitee_tui *tui = g_tui;
	struct mitee_tui_shm *shm;
	int id;

	if (!tui)
		return;
	tui_unregister_one(tui, true);
	tui_unregister_one(tui, false);
	mutex_lock(&tui->lock);
	idr_for_each_entry(&tui->shm_idr, shm, id) {
		idr_remove(&tui->shm_idr, id);
		tui_shm_put(shm);
	}
	mutex_unlock(&tui->lock);
	idr_destroy(&tui->shm_idr);
	g_tui = NULL;
	kfree(tui);
}

bool mitee_tui_respond(u32 id, const void *buf, size_t len)
{
	struct mitee_tui *tui = g_tui;

	if (!tui || !buf || len > sizeof(tui->rsp))
		return false;
	mutex_lock(&tui->lock);
	memset(tui->rsp, 0, sizeof(tui->rsp));
	memcpy(tui->rsp, buf, len);
	tui->rsp_id = id;
	tui->rsp_valid = true;
	complete(&tui->user_comp);
	mutex_unlock(&tui->lock);
	return true;
}
