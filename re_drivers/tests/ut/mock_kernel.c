// SPDX-License-Identifier: GPL-2.0-only
/* Host-side kernel mock used by the MiTEE and SC8581 unit/SIL tests. */
#include <ut_kernel.h>
#include <stdarg.h>

unsigned long jiffies = 1000;
struct task_struct *ut_current;
const uuid_t uuid_null = { { 0 } };
void *system_wq;
void *system_percpu_wq;
int ut_verbose;
int ut_alloc_fail_next;
int ut_alloc_live_count;

/* ---------- logging ---------- */
void ut_log(const char *level, const char *fmt, ...)
{
	va_list ap;

	if (!ut_verbose)
		return;
	fprintf(stderr, "[%s] ", level);
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
}

/* ---------- allocator with leak/failure accounting ---------- */
static void *ut_alloc(size_t size, bool zero)
{
	void *p;

	if (ut_alloc_fail_next > 0) {
		ut_alloc_fail_next--;
		return NULL;
	}
	if (!size)
		size = 1;
	p = zero ? calloc(1, size) : malloc(size);
	if (p)
		ut_alloc_live_count++;
	return p;
}

void *ut_kmalloc(size_t size, gfp_t gfp) { (void)gfp; return ut_alloc(size, false); }
void *kzalloc(size_t size, gfp_t gfp) { (void)gfp; return ut_alloc(size, true); }
void *kmalloc(size_t size, gfp_t gfp) { (void)gfp; return ut_alloc(size, false); }
void *kcalloc(size_t n, size_t size, gfp_t gfp)
{
	(void)gfp;
	if (n && size > SIZE_MAX / n)
		return NULL;
	return ut_alloc(n * size, true);
}
void *kmalloc_array(size_t n, size_t size, gfp_t gfp)
{
	(void)gfp;
	if (n && size > SIZE_MAX / n)
		return NULL;
	return ut_alloc(n * size, false);
}
void kfree(const void *p)
{
	if (!p)
		return;
	ut_alloc_live_count--;
	free((void *)p);
}
void *devm_kzalloc(struct device *dev, size_t size, gfp_t gfp)
{ (void)dev; (void)gfp; return ut_alloc(size, true); }
void *devm_kmalloc(struct device *dev, size_t size, gfp_t gfp)
{ (void)dev; (void)gfp; return ut_alloc(size, false); }
void *dma_alloc_coherent(struct device *dev, size_t size, dma_addr_t *handle, gfp_t gfp)
{ (void)dev; (void)gfp; void *p = ut_alloc(size, true); if (handle) *handle = (dma_addr_t)(uintptr_t)p; return p; }
void dma_free_coherent(struct device *dev, size_t size, void *cpu, dma_addr_t handle)
{ (void)dev; (void)size; (void)handle; kfree(cpu); }
void *vmalloc(unsigned long size) { return ut_alloc((size_t)size, true); }
void *vmalloc_user(unsigned long size) { return ut_alloc((size_t)size, true); }
void vfree(const void *p) { kfree(p); }
void *memremap(phys_addr_t offset, size_t size, unsigned long flags)
{ (void)size; (void)flags; return (void *)(uintptr_t)offset; }
void memunmap(void *addr) { (void)addr; }
void *alloc_pages_exact(size_t size, gfp_t gfp) { (void)gfp; return ut_alloc(size, true); }
void free_pages_exact(void *virt, size_t size) { (void)size; kfree(virt); }
struct page *vmalloc_to_page(const void *addr)
{ return (struct page *)(uintptr_t)((uintptr_t)addr & ~(PAGE_SIZE - 1)); }
int pin_user_pages_fast(unsigned long start, int nr_pages, unsigned int flags,
			struct page **pages)
{ int i; (void)flags; for (i = 0; i < nr_pages; i++) pages[i] = (struct page *)(uintptr_t)(start + i * PAGE_SIZE); return nr_pages; }
void unpin_user_pages(struct page **pages, int nr_pages) { (void)pages; (void)nr_pages; }
int remap_pfn_range(struct vm_area_struct *vma, unsigned long addr,
		    unsigned long pfn, unsigned long size, pgprot_t prot)
{ (void)vma; (void)addr; (void)pfn; (void)size; (void)prot; return 0; }

/* ---------- scatterlist ---------- */
int sg_alloc_table_from_pages_segment(struct sg_table *sgt, struct page **pages,
				      unsigned int n_pages, unsigned int offset,
				      unsigned long size, unsigned int max_segment,
				      gfp_t gfp)
{
	unsigned int i; (void)offset; (void)size; (void)max_segment; (void)gfp;
	sgt->sgl = kcalloc(n_pages, sizeof(*sgt->sgl), GFP_KERNEL);
	if (!sgt->sgl)
		return -ENOMEM;
	sgt->nents = n_pages;
	sgt->orig_nents = n_pages;
	for (i = 0; i < n_pages; i++) {
		sgt->sgl[i].page = pages[i];
		sgt->sgl[i].offset = 0;
		sgt->sgl[i].length = PAGE_SIZE;
	}
	return 0;
}
void sg_free_table(struct sg_table *sgt)
{ kfree(sgt->sgl); sgt->sgl = NULL; sgt->nents = 0; }

/* ---------- gen_pool ---------- */
struct gen_pool *gen_pool_create(int min_alloc_order, int nid)
{ struct gen_pool *p = kzalloc(sizeof(*p), GFP_KERNEL); (void)min_alloc_order; (void)nid; return p; }
int gen_pool_add_virt(struct gen_pool *pool, unsigned long virt, phys_addr_t phys,
		      size_t size, int nid)
{ (void)nid; pool->base_va = virt; pool->base_pa = phys; pool->size = size; pool->used = 0; return 0; }
unsigned long gen_pool_alloc(struct gen_pool *pool, size_t size)
{
	size_t rounded = ALIGN(size, 8);

	if (!pool || !pool->size || rounded > pool->size - pool->used)
		return 0;
	unsigned long addr = pool->base_va + pool->used;
	pool->used += rounded;
	pool->alloc_count++;
	return addr;
}
void gen_pool_free(struct gen_pool *pool, unsigned long addr, size_t size)
{
	size_t rounded = ALIGN(size, 8);
	(void)addr;
	if (!pool)
		return;
	pool->used = pool->used > rounded ? pool->used - rounded : 0;
	if (pool->alloc_count > 0)
		pool->alloc_count--;
}
void gen_pool_destroy(struct gen_pool *pool) { kfree(pool); }

/* ---------- fake device tree property table ---------- */
struct ut_dt_prop {
	char name[32];
	int kind; /* 0=scalar, 1=array, 2=bool, 3=gpio */
	u32 val;
	u32 arr[4];
	int n;
	int gpio;
};
static struct ut_dt_prop ut_props[32];
static int ut_nprops;
static struct property ut_prop_result;

static struct ut_dt_prop *ut_find_prop(const char *name)
{
	int i;
	for (i = 0; i < ut_nprops; i++)
		if (!strcmp(ut_props[i].name, name))
			return &ut_props[i];
	return NULL;
}

static struct ut_dt_prop *ut_add_prop(const char *name, int kind)
{
	struct ut_dt_prop *p = ut_find_prop(name);
	if (!p) {
		if (ut_nprops >= ARRAY_SIZE(ut_props))
			return NULL;
		p = &ut_props[ut_nprops++];
		memset(p, 0, sizeof(*p));
		strncpy(p->name, name, sizeof(p->name) - 1);
	}
	p->kind = kind;
	return p;
}
void ut_dt_reset(void) { ut_nprops = 0; }
void ut_dt_set_u32(const char *name, u32 val) { struct ut_dt_prop *p = ut_add_prop(name, 0); if (p) p->val = val; }
void ut_dt_set_u32_array(const char *name, const u32 *vals, int n)
{ struct ut_dt_prop *p = ut_add_prop(name, 1); int i; if (!p) return; if (n > 4) n = 4; for (i = 0; i < n; i++) p->arr[i] = vals[i]; p->n = n; }
void ut_dt_set_bool(const char *name) { (void)ut_add_prop(name, 2); }
void ut_dt_set_gpio(const char *name, int gpio) { struct ut_dt_prop *p = ut_add_prop(name, 3); if (p) p->gpio = gpio; }

struct property *of_find_property(const struct device_node *np, const char *name, int *lenp)
{ struct ut_dt_prop *p = ut_find_prop(name); (void)np; if (!p) return NULL; ut_prop_result.name = p->name; ut_prop_result.len = p->kind == 1 ? (int)(sizeof(u32) * p->n) : 4; if (lenp) *lenp = ut_prop_result.len; return &ut_prop_result; }
bool of_property_read_bool(const struct device_node *np, const char *name) { (void)np; return ut_find_prop(name) != NULL; }
int of_property_read_u32(const struct device_node *np, const char *name, u32 *out)
{ struct ut_dt_prop *p = ut_find_prop(name); (void)np; if (!p) return -ENOENT; if (p->kind == 1) { if (!p->n) return -ENODATA; *out = p->arr[0]; return 0; } *out = p->val; return 0; }
int of_property_read_u32_array(const struct device_node *np, const char *name, u32 *out, size_t n)
{ struct ut_dt_prop *p = ut_find_prop(name); size_t i; (void)np; if (!p || p->kind != 1) return -ENOENT; if ((size_t)p->n < n) return -EOVERFLOW; for (i = 0; i < n; i++) out[i] = p->arr[i]; return 0; }
int of_get_named_gpio(struct device_node *np, const char *name, int index)
{ struct ut_dt_prop *p = ut_find_prop(name); (void)np; (void)index; if (!p || p->kind != 3) return -ENOENT; return p->gpio; }
struct device_node *of_parse_phandle(const struct device_node *np, const char *name, int index)
{ (void)np; (void)name; (void)index; return NULL; }
int of_address_to_resource(struct device_node *np, int index, struct resource *res)
{ (void)np; (void)index; (void)res; return -ENODEV; }
struct device_node *of_find_compatible_node(struct device_node *from, const char *type, const char *compatible)
{ (void)from; (void)type; (void)compatible; return NULL; }
void of_node_put(struct device_node *np) { (void)np; }

/* ---------- GPIO mock ---------- */
struct ut_gpio_event ut_gpio_dir_events[256];
int ut_gpio_dir_count;
int ut_gpio_request_count;
static struct gpio_desc ut_gpio_descs[256];

struct gpio_desc *gpio_to_desc(unsigned int gpio)
{ if (gpio >= 256) return NULL; ut_gpio_descs[gpio].gpio = (int)gpio; return &ut_gpio_descs[gpio]; }
int gpiod_direction_output_raw(struct gpio_desc *desc, int value)
{
	if (!desc) return -EINVAL;
	if (ut_gpio_dir_count < (int)ARRAY_SIZE(ut_gpio_dir_events)) {
		ut_gpio_dir_events[ut_gpio_dir_count].gpio = desc->gpio;
		ut_gpio_dir_events[ut_gpio_dir_count].val = value;
	}
	ut_gpio_dir_count++;
	return 0;
}
int gpiod_to_irq(const struct gpio_desc *desc) { if (!desc) return -EINVAL; return 300 + desc->gpio; }
int devm_gpio_request_one(struct device *dev, unsigned int gpio, unsigned long flags, const char *label)
{ (void)dev; (void)gpio; (void)flags; (void)label; ut_gpio_request_count++; return 0; }

/* ---------- I2C chip simulator ---------- */
u8 ut_i2c_regs[256];
int ut_i2c_read_count;
int ut_i2c_write_count;
int ut_i2c_fail_all_reads;
int ut_i2c_fail_all_writes;
int ut_i2c_fail_ctrl1_reads;
int ut_i2c_fail_ctrl1_writes;
int ut_i2c_ctrl1_write_attempts;
u8 ut_i2c_fail_reg;
int ut_i2c_fail_reg_reads;
int ut_i2c_fail_reg_writes;

int i2c_smbus_read_byte_data(const struct i2c_client *client, u8 command)
{
	(void)client;
	if (ut_i2c_fail_all_reads > 0) { ut_i2c_fail_all_reads--; return -EIO; }
	if (command == 0x0b && ut_i2c_fail_ctrl1_reads > 0) { ut_i2c_fail_ctrl1_reads--; return -EIO; }
	if (command == ut_i2c_fail_reg && ut_i2c_fail_reg_reads > 0) { ut_i2c_fail_reg_reads--; return -EIO; }
	ut_i2c_read_count++;
	return ut_i2c_regs[command];
}
int i2c_smbus_write_byte_data(const struct i2c_client *client, u8 command, u8 value)
{
	(void)client;
	if (command == 0x0b)
		ut_i2c_ctrl1_write_attempts++;
	if (ut_i2c_fail_all_writes > 0) { ut_i2c_fail_all_writes--; return -EIO; }
	if (command == 0x0b && ut_i2c_fail_ctrl1_writes > 0) { ut_i2c_fail_ctrl1_writes--; return -EIO; }
	if (command == ut_i2c_fail_reg && ut_i2c_fail_reg_writes > 0) { ut_i2c_fail_reg_writes--; return -EIO; }
	ut_i2c_regs[command] = value;
	ut_i2c_write_count++;
	return 0;
}
int i2c_smbus_read_word_data(const struct i2c_client *client, u8 command)
{
	(void)client;
	return ut_i2c_regs[command] | (ut_i2c_regs[(u8)(command + 1)] << 8);
}
int i2c_register_driver(struct i2c_driver *drv) { (void)drv; return 0; }
void i2c_del_driver(struct i2c_driver *drv) { (void)drv; }

/* ---------- notifier chains ---------- */
int blocking_notifier_chain_register(struct blocking_notifier_head *nh,
				    struct notifier_block *nb)
{ struct notifier_block **pp = &nh->head; while (*pp) pp = &(*pp)->next; nb->next = NULL; *pp = nb; return 0; }
int blocking_notifier_chain_unregister(struct blocking_notifier_head *nh,
				      struct notifier_block *nb)
{ struct notifier_block **pp = &nh->head; while (*pp && *pp != nb) pp = &(*pp)->next; if (*pp) *pp = nb->next; return 0; }
int blocking_notifier_call_chain(struct blocking_notifier_head *nh, unsigned long val, void *v)
{ struct notifier_block *nb = nh->head; int ret = NOTIFY_DONE; while (nb) { ret = nb->notifier_call(nb, val, v); if (ret & NOTIFY_STOP_MASK) break; nb = nb->next; } return ret; }

/* ---------- workqueue / irq / keepalive stubs ---------- */
bool schedule_delayed_work(struct delayed_work *dwork, unsigned long delay) { dwork->delay = delay; dwork->pending = true; return true; }
bool queue_delayed_work_on(int cpu, void *wq, struct delayed_work *dwork, unsigned long delay)
{ (void)cpu; (void)wq; dwork->delay = delay; dwork->pending = true; return true; }
bool cancel_delayed_work(struct delayed_work *dwork) { bool was = dwork->pending; dwork->pending = false; return was; }
bool cancel_delayed_work_sync(struct delayed_work *dwork) { bool was = dwork->pending; dwork->pending = false; return was; }
bool cancel_work_sync(struct work_struct *work)
{ bool was = work ? work->pending : false; if (work) work->pending = false; return was; }
bool queue_work_on(int cpu, void *wq, struct work_struct *work)
{ (void)cpu; (void)wq; if (!work) return false; work->pending = true; return true; }
int request_threaded_irq(unsigned int irq, irq_handler_t handler, irq_handler_t thread_fn, unsigned long flags, const char *name, void *dev_id) { (void)irq; (void)handler; (void)thread_fn; (void)flags; (void)name; (void)dev_id; return 0; }
void free_irq(unsigned int irq, void *dev_id) { (void)irq; (void)dev_id; }
int irq_set_irq_wake(unsigned int irq, unsigned int on) { (void)irq; (void)on; return 0; }
void pm_wakeup_dev_event(struct device *dev, unsigned int ms, bool wakeup) { (void)dev; (void)ms; (void)wakeup; }
int device_set_wakeup_capable(struct device *dev, bool capable) { (void)dev; (void)capable; return 0; }
int device_wakeup_enable(struct device *dev) { (void)dev; return 0; }
void msleep(unsigned int msecs) { (void)msecs; }
int msleep_interruptible(unsigned int msecs) { (void)msecs; return 0; }
void usleep_range(unsigned long min, unsigned long max) { (void)min; (void)max; }
void ktime_get_real_ts64(struct timespec64 *ts) { ts->tv_sec = 0; ts->tv_nsec = 0; }

static struct task_struct ut_fake_task;
static bool ut_kthread_stop;
int ut_kthread_create_count;
int kthread_should_stop(void) { return ut_kthread_stop; }
void kthread_stop(struct task_struct *k) { (void)k; ut_kthread_stop = true; }
struct task_struct *ut_kthread_create(int (*fn)(void *), void *data, const char *name)
{ (void)fn; (void)data; (void)name; ut_kthread_create_count++; ut_kthread_stop = false; return &ut_fake_task; }

/* ---------- debugfs / seq_file ---------- */
static struct dentry ut_dummy_dentry;
struct dentry *debugfs_create_dir(const char *name, struct dentry *parent) { (void)name; (void)parent; return &ut_dummy_dentry; }
struct dentry *debugfs_create_file(const char *name, umode_t mode, struct dentry *parent, void *data, const struct file_operations *fops)
{ (void)name; (void)mode; (void)parent; (void)data; (void)fops; return &ut_dummy_dentry; }
void debugfs_remove_recursive(struct dentry *dentry) { (void)dentry; }
int seq_printf(struct seq_file *m, const char *fmt, ...) { (void)m; (void)fmt; return 0; }
void seq_putc(struct seq_file *m, char c) { (void)m; (void)c; }
ssize_t seq_read(struct file *file, char __user *buf, size_t size, loff_t *ppos)
{ (void)file; (void)buf; (void)size; (void)ppos; return 0; }
loff_t seq_lseek(struct file *file, loff_t offset, int whence) { (void)file; (void)whence; return offset; }
int single_open(struct file *file, int (*show)(struct seq_file *, void *), void *data)
{ (void)file; (void)show; (void)data; return 0; }
int single_release(struct inode *inode, struct file *file) { (void)inode; (void)file; return 0; }

/* ---------- misc kernel helpers ---------- */
long compat_ptr_ioctl(struct file *file, unsigned int cmd, unsigned long arg) { (void)file; (void)cmd; (void)arg; return -ENOTTY; }
int cdev_add(struct cdev *p, dev_t dev, unsigned count) { (void)p; (void)dev; (void)count; return 0; }
void cdev_del(struct cdev *p) { (void)p; }
void cdev_init(struct cdev *cdev, const struct file_operations *fops) { cdev->ops = fops; }
int alloc_chrdev_region(dev_t *dev, unsigned baseminor, unsigned count, const char *name)
{ (void)baseminor; (void)count; (void)name; *dev = 1; return 0; }
void unregister_chrdev_region(dev_t from, unsigned count) { (void)from; (void)count; }
static struct class ut_tee_class;
struct class *class_create(const char *name) { (void)name; return &ut_tee_class; }
void class_destroy(struct class *cls) { (void)cls; }
static struct device ut_tee_dev;
struct device *device_create_with_groups(struct class *class, struct device *parent,
					 dev_t devt, void *drvdata,
					 const struct attribute_group **groups,
					 const char *fmt, ...)
{ (void)class; (void)parent; (void)devt; (void)drvdata; (void)groups; (void)fmt; return &ut_tee_dev; }
void device_destroy(struct class *class, dev_t devt) { (void)class; (void)devt; }
int sysfs_emit(char *buf, const char *fmt, ...)
{ va_list ap; int ret; va_start(ap, fmt); ret = vsnprintf(buf, PAGE_SIZE, fmt, ap); va_end(ap); return ret; }
static int ut_next_fd = 100;
int anon_inode_getfd(const char *name, const struct file_operations *fops, void *priv, int flags)
{ (void)name; (void)fops; (void)priv; (void)flags; return ut_next_fd++; }
static struct file ut_anon_file;
struct file *anon_inode_getfile(const char *name,
				const struct file_operations *fops,
				void *priv, int flags)
{ (void)name; (void)fops; (void)flags; ut_anon_file.private_data = priv; return &ut_anon_file; }
int remap_vmalloc_range(struct vm_area_struct *vma, void *addr,
			unsigned long pgoff)
{ (void)vma; (void)addr; (void)pgoff; return 0; }
int get_unused_fd_flags(unsigned flags) { (void)flags; return ut_next_fd++; }
void fd_install(unsigned int fd, struct file *file) { (void)fd; (void)file; }
void put_unused_fd(unsigned int fd) { (void)fd; }
void fput(struct file *file) { (void)file; }
struct file *get_task_exe_file(struct task_struct *task) { (void)task; return NULL; }
char *d_path(const struct path *path, char *buf, int buflen) { (void)path; (void)buf; (void)buflen; return ERR_PTR(-ENOENT); }
unsigned long copy_from_user(void *to, const void __user *from, unsigned long n)
{ memcpy(to, from, n); return 0; }
unsigned long copy_to_user(void __user *to, const void *from, unsigned long n)
{ memcpy(to, from, n); return 0; }
long (*ut_wait_completion_hook)(struct completion *c, unsigned long timeout);
int (*ut_wait_event_hook)(wait_queue_head_t *wq);
void sha1_init(struct sha1_ctx *ctx) { ctx->dummy = 0; }
void sha1_update(struct sha1_ctx *ctx, const u8 *data, size_t len) { (void)ctx; (void)data; (void)len; }
void sha1_final(struct sha1_ctx *ctx, u8 *out) { (void)ctx; memset(out, 0, SHA1_DIGEST_SIZE); }
int platform_driver_register(struct platform_driver *drv) { (void)drv; return 0; }
void platform_driver_unregister(struct platform_driver *drv) { (void)drv; }
