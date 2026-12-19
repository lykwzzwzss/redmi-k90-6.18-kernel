/* SPDX-License-Identifier: GPL-2.0-only */
/* Host-side kernel API shim for the MiTEE/MiPPS offline unit tests. */
#ifndef UT_KERNEL_H
#define UT_KERNEL_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <errno.h>
#include <limits.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/ioctl.h>

#ifdef UT_REAL_MUTEX
#include <pthread.h>
#endif

#ifndef ENOTSUPP
#define ENOTSUPP 524
#endif
#ifndef ERESTARTSYS
#define ERESTARTSYS 512
#endif
#ifndef EPROBE_DEFER
#define EPROBE_DEFER 517
#endif

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef uint16_t __le16;
typedef uint32_t __le32;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;
typedef uint16_t umode_t;
typedef uint64_t phys_addr_t;
typedef uint64_t dma_addr_t;
typedef unsigned int gfp_t;
typedef unsigned long dev_t;
typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef unsigned long pgprot_t;
typedef unsigned int __poll_t;
#define EPOLLIN 0x0001
#define EPOLLRDNORM 0x0040
#define EPOLLERR 0x0008

#define le32_to_cpu(x) ((u32)(x))
#define cpu_to_le32(x) ((__le32)(x))

struct device;
struct file;
struct inode;
struct vm_area_struct;
struct file_operations;
struct task_struct;
struct page;
struct user_namespace;
struct poll_table_struct;

#ifndef U64_MAX
#define U64_MAX (~(u64)0)
#endif
#ifndef U16_MAX
#define U16_MAX ((u16)0xffff)
#endif
#define __user
#define __iomem
#define __packed __attribute__((packed))
#define __aligned(x) __attribute__((aligned(x)))
#define __maybe_unused __attribute__((unused))
#define __init
#define __exit
#define __must_check
#define __force
#define noinline __attribute__((noinline))

#ifndef static_assert
#define static_assert(expr, ...) _Static_assert(expr, #expr)
#endif
#define BUILD_BUG_ON(x) ((void)sizeof(char[1 - 2 * !!(x)]))

#define PAGE_SHIFT 12
#define PAGE_SIZE 4096UL
#define PAGE_MASK (~(PAGE_SIZE - 1))
#define PAGE_ALIGN(x) (((x) + PAGE_SIZE - 1) & PAGE_MASK)
#define PAGE_ALIGNED(x) (((x) & (PAGE_SIZE - 1)) == 0)
#define SZ_2M (2UL * 1024 * 1024)
#define SZ_4M (4UL * 1024 * 1024)
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define container_of(ptr, type, member) \
	((type *)((char *)(ptr) - offsetof(type, member)))
#define BIT(nr) (1UL << (nr))
#define BIT_ULL(nr) (1ULL << (nr))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define max_t(t, a, b) ((t)(a) > (t)(b) ? (t)(a) : (t)(b))
#define clamp(x, lo, hi) min(max((x), (lo)), (hi))
#define round_up(x, y) ((((x) + (y) - 1) / (y)) * (y))
#define round_down(x, y) (((x) / (y)) * (y))
#define DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))
#define ALIGN(x, a) (((x) + (a) - 1) & ~((a) - 1))
#define struct_size(p, member, count) \
	(offsetof(typeof(*(p)), member) + sizeof((p)->member[0]) * (count))

#define likely(x) (x)
#define unlikely(x) (x)
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define smp_wmb() do { } while (0)
#define smp_rmb() do { } while (0)
#define barrier() do { } while (0)

#define IS_ERR_VALUE(x) ((unsigned long)(void *)(x) >= (unsigned long)-4095)
#define IS_ERR(x) IS_ERR_VALUE((unsigned long)(x))
#define IS_ERR_OR_NULL(x) (!(x) || IS_ERR(x))
#define ERR_PTR(e) ((void *)(long)(e))
#define PTR_ERR(p) ((long)(p))
#define ERR_CAST(p) ((void *)(p))

#define HZ 1000
#define msecs_to_jiffies(x) ((unsigned long)(x))
#define time_before(a, b) ((long)((a) - (b)) < 0)
#define time_after_eq(a, b) ((long)((a) - (b)) >= 0)
extern unsigned long jiffies;
#define __swab16(x) __builtin_bswap16((u16)(x))

struct list_head { struct list_head *next, *prev; };
#define LIST_HEAD_INIT(name) { &(name), &(name) }
#define LIST_HEAD(name) struct list_head name = LIST_HEAD_INIT(name)
static inline void INIT_LIST_HEAD(struct list_head *list)
{ list->next = list; list->prev = list; }
static inline void __list_add(struct list_head *n, struct list_head *prev,
			      struct list_head *next)
{ next->prev = n; n->next = next; n->prev = prev; prev->next = n; }
static inline void list_add(struct list_head *n, struct list_head *h)
{ __list_add(n, h, h->next); }
static inline void list_add_tail(struct list_head *n, struct list_head *h)
{ __list_add(n, h->prev, h); }
static inline void __list_del(struct list_head *prev, struct list_head *next)
{ next->prev = prev; prev->next = next; }
static inline void list_del(struct list_head *entry)
{ __list_del(entry->prev, entry->next); }
static inline void list_del_init(struct list_head *entry)
{ __list_del(entry->prev, entry->next); INIT_LIST_HEAD(entry); }
static inline int list_empty(const struct list_head *head)
{ return head->next == head; }
#define list_entry(ptr, type, member) container_of(ptr, type, member)
#define list_first_entry(head, type, member) \
	list_entry((head)->next, type, member)
#define list_next_entry(pos, member) \
	list_entry((pos)->member.next, typeof(*(pos)), member)
#define list_for_each_entry(pos, head, member) \
	for (pos = list_first_entry(head, typeof(*pos), member); \
	     &pos->member != (head); pos = list_next_entry(pos, member))
#define list_for_each_entry_safe(pos, n, head, member) \
	for (pos = list_first_entry(head, typeof(*pos), member), \
	     n = list_next_entry(pos, member); \
	     &pos->member != (head); \
	     pos = n, n = list_next_entry(n, member))

#ifdef UT_REAL_MUTEX
struct mutex { pthread_mutex_t lock; };
#define DEFINE_MUTEX(name) struct mutex name = { .lock = PTHREAD_MUTEX_INITIALIZER }
static inline void mutex_init(struct mutex *m) { pthread_mutex_init(&m->lock, NULL); }
static inline void mutex_lock(struct mutex *m) { pthread_mutex_lock(&m->lock); }
static inline void mutex_unlock(struct mutex *m) { pthread_mutex_unlock(&m->lock); }
#else
struct mutex { int locked; };
#define DEFINE_MUTEX(name) struct mutex name = { 0 }
static inline void mutex_init(struct mutex *m) { m->locked = 0; }
static inline void mutex_lock(struct mutex *m) { m->locked = 1; }
static inline void mutex_unlock(struct mutex *m) { m->locked = 0; }
#endif
#ifdef UT_REAL_MUTEX
typedef struct spinlock { pthread_mutex_t lock; } spinlock_t;
static inline void spin_lock_init(spinlock_t *l) { pthread_mutex_init(&l->lock, NULL); }
#define spin_lock_irqsave(l, flags) do { \
	(flags) = 0; \
	pthread_mutex_lock(&(l)->lock); \
} while (0)
#define spin_unlock_irqrestore(l, flags) do { \
	(void)(flags); \
	pthread_mutex_unlock(&(l)->lock); \
} while (0)
#else
typedef struct spinlock { int locked; } spinlock_t;
static inline void spin_lock_init(spinlock_t *l) { l->locked = 0; }
#define spin_lock_irqsave(l, flags) do { (void)(l); (flags) = 0; } while (0)
#define spin_unlock_irqrestore(l, flags) do { (void)(l); (void)(flags); } while (0)
#endif

#ifdef UT_REAL_MUTEX
struct rw_semaphore { pthread_rwlock_t lock; };
#define DECLARE_RWSEM(name) struct rw_semaphore name = { .lock = PTHREAD_RWLOCK_INITIALIZER }
static inline void init_rwsem(struct rw_semaphore *r) { pthread_rwlock_init(&r->lock, NULL); }
static inline void down_read(struct rw_semaphore *r) { pthread_rwlock_rdlock(&r->lock); }
static inline void up_read(struct rw_semaphore *r) { pthread_rwlock_unlock(&r->lock); }
static inline void down_write(struct rw_semaphore *r) { pthread_rwlock_wrlock(&r->lock); }
static inline void up_write(struct rw_semaphore *r) { pthread_rwlock_unlock(&r->lock); }
#else
struct rw_semaphore { int dummy; };
#define DECLARE_RWSEM(name) struct rw_semaphore name = { 0 }
static inline void init_rwsem(struct rw_semaphore *r) { r->dummy = 0; }
static inline void down_read(struct rw_semaphore *r) { (void)r; }
static inline void up_read(struct rw_semaphore *r) { (void)r; }
static inline void down_write(struct rw_semaphore *r) { (void)r; }
static inline void up_write(struct rw_semaphore *r) { (void)r; }
#endif

typedef struct refcount { int refs; } refcount_t;
static inline void refcount_set(refcount_t *r, int v)
{ __atomic_store_n(&r->refs, v, __ATOMIC_RELAXED); }
static inline int refcount_read(const refcount_t *r)
{ return __atomic_load_n(&r->refs, __ATOMIC_RELAXED); }
static inline void refcount_inc(refcount_t *r)
{ __atomic_add_fetch(&r->refs, 1, __ATOMIC_RELAXED); }
static inline void refcount_dec(refcount_t *r)
{ __atomic_sub_fetch(&r->refs, 1, __ATOMIC_RELAXED); }
static inline bool refcount_dec_and_test(refcount_t *r)
{ return __atomic_sub_fetch(&r->refs, 1, __ATOMIC_ACQ_REL) == 0; }
static inline bool refcount_inc_not_zero(refcount_t *r)
{
	int v = __atomic_load_n(&r->refs, __ATOMIC_RELAXED);

	while (v) {
		if (__atomic_compare_exchange_n(&r->refs, &v, v + 1, 0,
						__ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
			return true;
	}
	return false;
}

typedef struct atomic { int counter; } atomic_t;
static inline void atomic_set(atomic_t *a, int v) { a->counter = v; }
static inline int atomic_read(const atomic_t *a) { return a->counter; }
static inline int atomic_inc_return(atomic_t *a) { return ++a->counter; }
static inline void atomic_inc(atomic_t *a) { a->counter++; }
static inline void atomic_dec(atomic_t *a) { a->counter--; }
static inline int atomic_xchg(atomic_t *a, int v)
{ int old = a->counter; a->counter = v; return old; }

#ifdef UT_REAL_MUTEX
struct completion {
	pthread_mutex_t lock;
	pthread_cond_t cond;
	bool done;
};
static inline void init_completion(struct completion *c)
{
	pthread_mutex_init(&c->lock, NULL);
	pthread_cond_init(&c->cond, NULL);
	c->done = false;
}
static inline void reinit_completion(struct completion *c)
{
	pthread_mutex_lock(&c->lock);
	c->done = false;
	pthread_mutex_unlock(&c->lock);
}
static inline void complete(struct completion *c)
{
	pthread_mutex_lock(&c->lock);
	c->done = true;
	pthread_cond_signal(&c->cond);
	pthread_mutex_unlock(&c->lock);
}
#else
struct completion { bool done; };
static inline void init_completion(struct completion *c) { c->done = false; }
static inline void reinit_completion(struct completion *c) { c->done = false; }
static inline void complete(struct completion *c) { c->done = true; }
#endif
extern long (*ut_wait_completion_hook)(struct completion *c,
				       unsigned long timeout);
static inline long wait_for_completion_interruptible_timeout(struct completion *c,
							     unsigned long timeout)
{
	bool done;

#ifdef UT_REAL_MUTEX
	pthread_mutex_lock(&c->lock);
	done = c->done;
	pthread_mutex_unlock(&c->lock);
#else
	done = c->done;
#endif
	if (done)
		return 1;
	if (ut_wait_completion_hook)
		return ut_wait_completion_hook(c, timeout);
	return 0;
}
static inline unsigned long wait_for_completion_timeout(struct completion *c,
							unsigned long timeout)
{
	bool done;

	(void)timeout;
#ifdef UT_REAL_MUTEX
	pthread_mutex_lock(&c->lock);
	done = c->done;
	pthread_mutex_unlock(&c->lock);
#else
	done = c->done;
#endif
	return done ? 1 : 0;
}
static inline void wait_for_completion(struct completion *c)
{
#ifdef UT_REAL_MUTEX
	pthread_mutex_lock(&c->lock);
	while (!c->done)
		pthread_cond_wait(&c->cond, &c->lock);
	pthread_mutex_unlock(&c->lock);
#else
	(void)c;
#endif
}
static inline int wait_for_completion_interruptible(struct completion *c)
{
	bool done;

#ifdef UT_REAL_MUTEX
	pthread_mutex_lock(&c->lock);
	done = c->done;
	pthread_mutex_unlock(&c->lock);
#else
	done = c->done;
#endif
	return done ? 0 : -ERESTARTSYS;
}

typedef struct wait_queue_head { int dummy; } wait_queue_head_t;
static inline void init_waitqueue_head(wait_queue_head_t *w) { (void)w; }
static inline void wake_up_interruptible(wait_queue_head_t *w) { (void)w; }
extern int (*ut_wait_event_hook)(wait_queue_head_t *wq);
#define wait_event_interruptible(wq, condition) \
	({ \
		int __ret = 0; \
		while (!(condition)) { \
			if (!ut_wait_event_hook) { \
				__ret = -ERESTARTSYS; \
				break; \
			} \
			__ret = ut_wait_event_hook(&(wq)); \
			if (__ret) \
				break; \
		} \
		__ret; \
	})

#define IDR_MAX 1024
struct idr { void *slots[IDR_MAX]; };
static inline void idr_init(struct idr *idr)
{ memset(idr, 0, sizeof(*idr)); }
static inline void idr_destroy(struct idr *idr) { (void)idr; }
static inline int idr_alloc(struct idr *idr, void *ptr, int start, int end,
			     gfp_t gfp)
{ int i; (void)end; (void)gfp;
  for (i = start; i < IDR_MAX; i++)
    if (!idr->slots[i]) { idr->slots[i] = ptr; return i; }
  return -ENOSPC; }
static inline void *idr_find(const struct idr *idr, int id)
{ if (id < 0 || id >= IDR_MAX) return NULL; return idr->slots[id]; }
static inline void *idr_remove(struct idr *idr, int id)
{ void *p = idr_find(idr, id); if (id >= 0 && id < IDR_MAX) idr->slots[id] = NULL; return p; }
#define idr_for_each_entry(idr, entry, id) \
	for ((id) = 0; (id) < IDR_MAX; (id)++) \
		if (((entry) = idr_find((idr), (id))) != NULL)

#define GFP_KERNEL 0
#define GFP_ATOMIC 0
#define __GFP_ZERO 0
#define RB_KERNEL 0
void *ut_kmalloc(size_t size, gfp_t gfp);
void *kzalloc(size_t size, gfp_t gfp);
void *kmalloc(size_t size, gfp_t gfp);
void *kcalloc(size_t n, size_t size, gfp_t gfp);
void kfree(const void *p);
void *kmalloc_array(size_t n, size_t size, gfp_t gfp);
void *devm_kzalloc(struct device *dev, size_t size, gfp_t gfp);
void *devm_kmalloc(struct device *dev, size_t size, gfp_t gfp);
void *dma_alloc_coherent(struct device *dev, size_t size, dma_addr_t *handle, gfp_t gfp);
void dma_free_coherent(struct device *dev, size_t size, void *cpu, dma_addr_t handle);
void *vmalloc(unsigned long size);
void *vmalloc_user(unsigned long size);
void vfree(const void *p);
void *memremap(phys_addr_t offset, size_t size, unsigned long flags);
void memunmap(void *addr);
#define MEMREMAP_WB 1
void *alloc_pages_exact(size_t size, gfp_t gfp);
void free_pages_exact(void *virt, size_t size);
#define virt_to_phys(x) ((phys_addr_t)(uintptr_t)(x))
struct page { unsigned long pfn; };
struct page *vmalloc_to_page(const void *addr);
#define page_to_phys(page) ((phys_addr_t)(uintptr_t)(page))
#define page_to_pfn(page) ((unsigned long)(uintptr_t)(page) >> PAGE_SHIFT)
int pin_user_pages_fast(unsigned long start, int nr_pages, unsigned int gup_flags,
			struct page **pages);
void unpin_user_pages(struct page **pages, int nr_pages);
#define FOLL_WRITE 1
int remap_pfn_range(struct vm_area_struct *vma, unsigned long addr,
		    unsigned long pfn, unsigned long size, pgprot_t prot);

/* Minimal scatterlist for the memparcel helpers (not exercised by core tests). */
struct scatterlist { struct page *page; unsigned int offset; unsigned int length; };
struct sg_table { struct scatterlist *sgl; unsigned int nents; unsigned int orig_nents; };
#define sg_page(sg) ((sg)->page)
int sg_alloc_table_from_pages_segment(struct sg_table *sgt, struct page **pages,
				      unsigned int n_pages, unsigned int offset,
				      unsigned long size, unsigned int max_segment,
				      gfp_t gfp);
void sg_free_table(struct sg_table *sgt);
#define for_each_sg(sgl, sg, nr, i) \
	for ((i) = 0, (sg) = (sgl); (i) < (nr); (i)++, (sg)++)

struct gen_pool {
	unsigned long base_va;
	phys_addr_t base_pa;
	size_t size;
	size_t used;
	int alloc_count;
};
struct gen_pool *gen_pool_create(int min_alloc_order, int nid);
int gen_pool_add_virt(struct gen_pool *pool, unsigned long virt, phys_addr_t phys,
		      size_t size, int nid);
unsigned long gen_pool_alloc(struct gen_pool *pool, size_t size);
void gen_pool_free(struct gen_pool *pool, unsigned long addr, size_t size);
void gen_pool_destroy(struct gen_pool *pool);

struct device_node { int dummy; };
struct property { const char *name; int len; };
struct resource { phys_addr_t start; phys_addr_t end; };
struct device_node *of_find_compatible_node(struct device_node *from,
					   const char *type, const char *compatible);
void of_node_put(struct device_node *np);
struct property *of_find_property(const struct device_node *np, const char *name, int *lenp);
bool of_property_read_bool(const struct device_node *np, const char *name);
int of_property_read_u32(const struct device_node *np, const char *name, u32 *out);
int of_property_read_u32_array(const struct device_node *np, const char *name,
			       u32 *out, size_t n);
int of_get_named_gpio(struct device_node *np, const char *name, int index);
struct device_node *of_parse_phandle(const struct device_node *np,
				     const char *name, int index);
int of_address_to_resource(struct device_node *np, int index, struct resource *res);

/* DT helper table used by the SC8581 tests. */
void ut_dt_reset(void);
void ut_dt_set_u32(const char *name, u32 val);
void ut_dt_set_u32_array(const char *name, const u32 *vals, int n);
void ut_dt_set_bool(const char *name);
void ut_dt_set_gpio(const char *name, int gpio);

struct device;
struct class;
struct attribute { const char *name; };
struct device_attribute { struct attribute attr; ssize_t (*show)(struct device *,
							     struct device_attribute *, char *); };
struct attribute_group { struct attribute **attrs; };
#define DEVICE_ATTR_RO(_name) \
	struct device_attribute dev_attr_##_name = { .show = _name##_show }
#define THIS_MODULE ((void *)0)
struct device {
	struct device_node *of_node;
	const char *init_name;
	void *driver_data;
};
struct class { int dummy; };
struct device_driver {
	const char *name;
	const struct of_device_id *of_match_table;
	const void *pm;
};
struct of_device_id { const char *compatible; void *data; };
struct platform_device { struct device dev; };
struct platform_driver {
	int (*probe)(struct platform_device *);
	void (*remove)(struct platform_device *);
	struct device_driver driver;
};
int platform_driver_register(struct platform_driver *drv);
void platform_driver_unregister(struct platform_driver *drv);
static inline void platform_set_drvdata(struct platform_device *pdev, void *data)
{ pdev->dev.driver_data = data; }
static inline void *platform_get_drvdata(const struct platform_device *pdev)
{ return pdev->dev.driver_data; }
#define dev_get_drvdata(dev) ((dev)->driver_data)
#define dev_set_drvdata(dev, data) ((dev)->driver_data = (data))

struct i2c_client {
	struct device dev;
	unsigned short addr;
};
struct i2c_device_id { char name[20]; unsigned long driver_data; };
struct i2c_driver {
	int (*probe)(struct i2c_client *);
	void (*remove)(struct i2c_client *);
	void (*shutdown)(struct i2c_client *);
	const struct i2c_device_id *id_table;
	struct device_driver driver;
};
int i2c_register_driver(struct i2c_driver *drv);
void i2c_del_driver(struct i2c_driver *drv);
#define i2c_add_driver(drv) i2c_register_driver(drv)
#define i2c_get_clientdata(client) dev_get_drvdata(&(client)->dev)
#define i2c_set_clientdata(client, data) dev_set_drvdata(&(client)->dev, data)
#define to_i2c_client(dev) container_of(dev, struct i2c_client, dev)
int i2c_smbus_read_byte_data(const struct i2c_client *client, u8 command);
int i2c_smbus_write_byte_data(const struct i2c_client *client, u8 command, u8 value);
int i2c_smbus_read_word_data(const struct i2c_client *client, u8 command);

struct dev_pm_ops {
	int (*suspend)(struct device *);
	int (*resume)(struct device *);
};

struct gpio_desc { int gpio; };
struct gpio_desc *gpio_to_desc(unsigned int gpio);
int gpiod_direction_output_raw(struct gpio_desc *desc, int value);
int gpiod_to_irq(const struct gpio_desc *desc);
int devm_gpio_request_one(struct device *dev, unsigned int gpio, unsigned long flags,
			  const char *label);

struct notifier_block {
	int (*notifier_call)(struct notifier_block *, unsigned long, void *);
	struct notifier_block *next;
	int priority;
};
#define NOTIFY_DONE 0x0000
#define NOTIFY_OK 0x0001
#define NOTIFY_STOP_MASK 0x8000
#define NOTIFY_STOP (NOTIFY_OK | NOTIFY_STOP_MASK)
struct blocking_notifier_head { struct notifier_block *head; };
#define BLOCKING_NOTIFIER_HEAD(name) struct blocking_notifier_head name = { 0 }
int blocking_notifier_chain_register(struct blocking_notifier_head *nh,
				    struct notifier_block *nb);
int blocking_notifier_chain_unregister(struct blocking_notifier_head *nh,
				      struct notifier_block *nb);
int blocking_notifier_call_chain(struct blocking_notifier_head *nh,
				unsigned long val, void *v);

struct work_struct { void (*func)(struct work_struct *); bool pending; };
struct delayed_work { struct work_struct work; unsigned long delay; bool pending; };
 #define INIT_DELAYED_WORK(_work, _func) do { (_work)->work.func = (_func); (_work)->pending = false; } while (0)
#define INIT_WORK(_work, _func) do { (_work)->func = (_func); (_work)->pending = false; } while (0)
#define WORK_CPU_UNBOUND 0
bool queue_work_on(int cpu, void *wq, struct work_struct *work);
static inline bool queue_work(void *wq, struct work_struct *work)
{ return queue_work_on(WORK_CPU_UNBOUND, wq, work); }
bool schedule_delayed_work(struct delayed_work *dwork, unsigned long delay);
bool queue_delayed_work_on(int cpu, void *wq, struct delayed_work *dwork,
			   unsigned long delay);
bool cancel_delayed_work(struct delayed_work *dwork);
bool cancel_delayed_work_sync(struct delayed_work *dwork);
bool cancel_work_sync(struct work_struct *work);
#define to_delayed_work(work) container_of(work, struct delayed_work, work)
extern void *system_wq;
extern void *system_percpu_wq;

enum irqreturn { IRQ_NONE = 0, IRQ_HANDLED = 1, IRQ_WAKE_THREAD = 2 };
typedef enum irqreturn irqreturn_t;
typedef irqreturn_t (*irq_handler_t)(int, void *);
#define IRQF_ONESHOT 0x2000
#define IRQF_TRIGGER_FALLING 0x2
int request_threaded_irq(unsigned int irq, irq_handler_t handler,
			 irq_handler_t thread_fn, unsigned long flags,
			 const char *name, void *dev_id);
void free_irq(unsigned int irq, void *dev_id);
int irq_set_irq_wake(unsigned int irq, unsigned int on);
void pm_wakeup_dev_event(struct device *dev, unsigned int ms, bool wakeup);
int device_set_wakeup_capable(struct device *dev, bool capable);
int device_wakeup_enable(struct device *dev);

struct seq_file { void *private; };
int seq_printf(struct seq_file *m, const char *fmt, ...);
void seq_putc(struct seq_file *m, char c);
ssize_t seq_read(struct file *file, char __user *buf, size_t size, loff_t *ppos);
loff_t seq_lseek(struct file *file, loff_t offset, int whence);
int single_open(struct file *file, int (*show)(struct seq_file *, void *), void *data);
int single_release(struct inode *inode, struct file *file);
struct dentry { int dummy; };
struct dentry *debugfs_create_dir(const char *name, struct dentry *parent);
void debugfs_remove_recursive(struct dentry *dentry);
struct file_operations;
struct dentry *debugfs_create_file(const char *name, umode_t mode, struct dentry *parent,
				   void *data, const struct file_operations *fops);

/* file / inode */
struct cdev { const struct file_operations *ops; void *owner; };
struct inode { struct cdev *i_cdev; void *i_private; };
struct path { void *dentry; void *mnt; };
struct file { void *private_data; struct path f_path; };
struct file_operations {
	void *owner;
	__poll_t (*poll)(struct file *, struct poll_table_struct *);
	long (*unlocked_ioctl)(struct file *, unsigned int, unsigned long);
	long (*compat_ioctl)(struct file *, unsigned int, unsigned long);
	int (*open)(struct inode *, struct file *);
	int (*release)(struct inode *, struct file *);
	int (*mmap)(struct file *, struct vm_area_struct *);
	ssize_t (*read)(struct file *, char __user *, size_t, loff_t *);
	loff_t (*llseek)(struct file *, loff_t, int);
};
struct vm_area_struct {
	unsigned long vm_start, vm_end;
	unsigned long vm_pgoff;
	unsigned long vm_flags;
	unsigned long vm_page_prot;
	struct vm_area_struct *vm_next;
};
long compat_ptr_ioctl(struct file *file, unsigned int cmd, unsigned long arg);
int cdev_add(struct cdev *p, dev_t dev, unsigned count);
void cdev_del(struct cdev *p);
void cdev_init(struct cdev *cdev, const struct file_operations *fops);
int alloc_chrdev_region(dev_t *dev, unsigned baseminor, unsigned count, const char *name);
void unregister_chrdev_region(dev_t from, unsigned count);
#define MKDEV(ma, mi) (((dev_t)(ma) << 20) | (dev_t)(mi))
#define MAJOR(dev) ((unsigned int)((dev) >> 20))
#define MINOR(dev) ((unsigned int)((dev) & 0xfffff))
struct class *class_create(const char *name);
void class_destroy(struct class *cls);
struct device *device_create_with_groups(struct class *class, struct device *parent,
					 dev_t devt, void *drvdata,
					 const struct attribute_group **groups,
						 const char *fmt, ...);
#define device_create(cls, parent, devt, drvdata, fmt, ...) \
	device_create_with_groups((cls), (parent), (devt), (drvdata), NULL, \
				  (fmt), ##__VA_ARGS__)
void device_destroy(struct class *class, dev_t devt);
#define dev_name(dev) "mock-device"
int sysfs_emit(char *buf, const char *fmt, ...);
int anon_inode_getfd(const char *name, const struct file_operations *fops,
		     void *priv, int flags);
int get_unused_fd_flags(unsigned flags);
void fd_install(unsigned int fd, struct file *file);
void put_unused_fd(unsigned int fd);
void fput(struct file *file);
struct file *get_task_exe_file(struct task_struct *task);
char *d_path(const struct path *path, char *buf, int buflen);
unsigned long copy_from_user(void *to, const void __user *from, unsigned long n);
unsigned long copy_to_user(void __user *to, const void *from, unsigned long n);
#define access_ok(addr, size) (1)

struct task_struct { int dummy; };
extern struct task_struct *ut_current;
#define current ut_current
struct user_namespace { int dummy; };
typedef struct kuid { uid_t val; } kuid_t;
typedef struct kgid { gid_t val; } kgid_t;
static inline kuid_t current_euid(void) { kuid_t k = { 0 }; return k; }
static inline struct user_namespace *current_user_ns(void) { return NULL; }
static inline kgid_t make_kgid(struct user_namespace *ns, gid_t gid)
{ kgid_t k = { gid }; (void)ns; return k; }
static inline bool gid_valid(kgid_t k) { (void)k; return true; }
static inline bool in_egroup_p(kgid_t k) { (void)k; return true; }

struct sha1_ctx { int dummy; };
#define SHA1_DIGEST_SIZE 20
void sha1_init(struct sha1_ctx *ctx);
void sha1_update(struct sha1_ctx *ctx, const u8 *data, size_t len);
void sha1_final(struct sha1_ctx *ctx, u8 *out);
typedef struct uuid { u8 b[16]; } uuid_t;
#define UUID_SIZE 16
#define UUID_INIT(a, b, c, d0, d1, d2, d3, d4, d5, d6, d7) \
	{ { ((a) >> 24) & 0xff, ((a) >> 16) & 0xff, (a) & 0xff, (b) >> 8, \
	    (b) & 0xff, (c) >> 8, (c) & 0xff, d0, d1, d2, d3, d4, d5, d6, d7 } }
extern const uuid_t uuid_null;
static inline void uuid_copy(uuid_t *dst, const uuid_t *src)
{ memcpy(dst, src, sizeof(*dst)); }

struct timespec64 { long long tv_sec; long long tv_nsec; };
void ktime_get_real_ts64(struct timespec64 *ts);

/* kthread / delay */
int kthread_should_stop(void);
void kthread_stop(struct task_struct *k);
extern int ut_kthread_create_count;
struct task_struct *ut_kthread_create(int (*fn)(void *), void *data, const char *name);
#define kthread_run(fn, data, name) ut_kthread_create(fn, data, name)
void msleep(unsigned int msecs);
int msleep_interruptible(unsigned int msecs);
void usleep_range(unsigned long min, unsigned long max);
#define cond_resched() do { } while (0)

/* logging */
void ut_log(const char *level, const char *fmt, ...);
#define _dev_err(dev, fmt, ...) do { (void)(dev); ut_log("dev_err", fmt, ##__VA_ARGS__); } while (0)
#define dev_err(dev, fmt, ...) do { (void)(dev); ut_log("dev_err", fmt, ##__VA_ARGS__); } while (0)
#define dev_warn(dev, fmt, ...) do { (void)(dev); ut_log("dev_warn", fmt, ##__VA_ARGS__); } while (0)
#define dev_info(dev, fmt, ...) do { (void)(dev); ut_log("dev_info", fmt, ##__VA_ARGS__); } while (0)
#define dev_dbg(dev, fmt, ...) do { (void)(dev); ut_log("dev_dbg", fmt, ##__VA_ARGS__); } while (0)
#define dev_warn_ratelimited(dev, fmt, ...) do { (void)(dev); ut_log("dev_warn", fmt, ##__VA_ARGS__); } while (0)
#define dev_err_ratelimited(dev, fmt, ...) do { (void)(dev); ut_log("dev_err", fmt, ##__VA_ARGS__); } while (0)
#define pr_err(fmt, ...) ut_log("pr_err", fmt, ##__VA_ARGS__)
#define pr_warn(fmt, ...) ut_log("pr_warn", fmt, ##__VA_ARGS__)
#define pr_info(fmt, ...) ut_log("pr_info", fmt, ##__VA_ARGS__)
#define pr_warn_once(fmt, ...) ut_log("pr_warn", fmt, ##__VA_ARGS__)
#define pr_info_once(fmt, ...) ut_log("pr_info", fmt, ##__VA_ARGS__)
#define pr_warn_ratelimited(fmt, ...) ut_log("pr_warn", fmt, ##__VA_ARGS__)
#define printk(fmt, ...) ut_log("printk", fmt, ##__VA_ARGS__)
#define WARN_ON(x) (0)
#define WARN(x, fmt, ...) (0)
#define BUG_ON(x) do { if (x) abort(); } while (0)
#define BUG() abort()

#define __MODULE__ 1
#define module_init(fn)
#define module_exit(fn)
#define module_param(name, type, perm)
#define MODULE_PARM_DESC(name, desc)
#define MODULE_LICENSE(x)
#define MODULE_DESCRIPTION(x)
#define MODULE_AUTHOR(x)
#define MODULE_DEVICE_TABLE(type, name)
#define EXPORT_SYMBOL_GPL(x)
#define EXPORT_SYMBOL(x)

struct file *anon_inode_getfile(const char *name,
				const struct file_operations *fops,
				void *priv, int flags);
int remap_vmalloc_range(struct vm_area_struct *vma, void *addr,
			unsigned long pgoff);

static inline ssize_t strscpy(char *dest, const char *src, size_t count)
{
	size_t len = strlen(src);

	if (count) {
		size_t n = len < count ? len : count - 1;

		memcpy(dest, src, n);
		dest[n] = '\0';
	}
	return len;
}

/* qcom SCM / Gunyah */
struct qcom_scm_vmperm { int vmid; int perm; };
int qcom_scm_assign_mem(phys_addr_t mem_addr, size_t mem_sz, u64 *src,
			const struct qcom_scm_vmperm *newvm, unsigned int dest_cnt);
typedef u16 gh_vmid_t;
typedef u32 gh_rm_msgid_t;
typedef u32 gh_virq_handle_t;
typedef u32 gh_label_t;
typedef u32 gh_memparcel_handle_t;
typedef u64 gh_capid_t;
enum gh_vm_names { GH_SELF_VM, GH_PRIMARY_VM, GH_TRUSTED_VM, GH_CPUSYS_VM,
		   GH_OEM_VM, GH_VM_MAX };
#define GH_VMID_INVAL U16_MAX
#define GH_RM_ACL_X BIT(0)
#define GH_RM_ACL_W BIT(1)
#define GH_RM_ACL_R BIT(2)
#define GH_RM_MEM_TYPE_NORMAL 0
#define GH_RM_MEM_TYPE_IO 1
#define GH_MSGQ_NONBLOCK BIT(32)
struct gh_acl_entry { u16 vmid; u8 perms; u8 reserved; } __packed;
struct gh_sgl_entry { u64 ipa_base; u64 size; } __packed;
struct gh_acl_desc { u32 n_acl_entries; struct gh_acl_entry acl_entries[]; } __packed;
struct gh_sgl_desc { u32 n_sgl_entries; u16 reserved; struct gh_sgl_entry sgl_entries[]; };
struct gh_mem_attr_desc;
struct gh_vm_status;
int ghd_rm_get_vmid(enum gh_vm_names vm_name, gh_vmid_t *vmid);
int ghd_rm_mem_share(u8 mem_type, u8 flags, gh_label_t label,
		     struct gh_acl_desc *acl_desc, struct gh_sgl_desc *sgl_desc,
		     struct gh_mem_attr_desc *mem_attr_desc,
		     gh_memparcel_handle_t *handle);
int ghd_rm_mem_reclaim(gh_memparcel_handle_t handle, u8 flags);
int gh_rm_register_notifier(struct notifier_block *nb);
int gh_rm_unregister_notifier(struct notifier_block *nb);
struct gh_vm_status *gh_rm_vm_get_status(gh_vmid_t vmid);
void *gh_msgq_register(int label);
int gh_msgq_unregister(void *msgq_client_desc);
int gh_msgq_send(void *msgq_client_desc, void *buff, size_t size, unsigned long flags);
int gh_msgq_recv(void *msgq_client_desc, void *buff, size_t buff_size,
		 size_t *recv_size, unsigned long flags);

/* TEE legacy UAPI subset used by mitee.h */
#define TEE_MAX_ARG_SIZE 4096
#define TEE_IOC_MAGIC 0xa4
#define TEE_IOC_BASE 0
#define TEE_IOCTL_UUID_LEN 16
#define TEE_GEN_CAP_GP (1 << 0)
#define TEE_GEN_CAP_PRIVILEGED (1 << 1)
#define TEE_GEN_CAP_REG_MEM (1 << 2)
#define TEE_GEN_CAP_MEMREF_NULL (1 << 3)
#define TEE_GEN_CAP_OBJREF (1 << 4)
#define TEE_IMPL_ID_OPTEE 1
#define TEE_IOCTL_LOGIN_PUBLIC 0
#define TEE_IOCTL_LOGIN_USER 1
#define TEE_IOCTL_LOGIN_GROUP 2
#define TEE_IOCTL_LOGIN_REE_KERNEL 0x80000000
#define TEE_MEMREF_NULL ((u64)(-1))
struct tee_ioctl_version_data { u32 impl_id; u32 impl_caps; u32 gen_caps; };
struct tee_ioctl_shm_alloc_data { u64 size; u32 flags; s32 id; };
struct tee_ioctl_buf_data { u64 buf_ptr; u64 buf_len; };
struct tee_ioctl_param { u64 attr; u64 a; u64 b; u64 c; };
struct tee_ioctl_open_session_arg {
	u8 uuid[TEE_IOCTL_UUID_LEN]; u8 clnt_uuid[TEE_IOCTL_UUID_LEN];
	u32 clnt_login; u32 cancel_id; u32 session; u32 ret;
	u32 ret_origin; u32 num_params; struct tee_ioctl_param params[];
};
struct tee_ioctl_invoke_arg {
	u32 func; u32 session; u32 cancel_id; u32 ret; u32 ret_origin;
	u32 num_params; struct tee_ioctl_param params[];
};
struct tee_ioctl_cancel_arg { u32 cancel_id; u32 session; };
struct tee_ioctl_close_session_arg { u32 session; };
struct tee_iocl_supp_recv_arg { u32 func; u32 num_params; struct tee_ioctl_param params[]; };
struct tee_iocl_supp_send_arg { u32 ret; u32 num_params; struct tee_ioctl_param params[]; };
struct tee_ioctl_shm_register_data { u64 addr; u64 length; u32 flags; s32 id; };
/* use sys/ioctl.h _IOR/_IOWR macros */
#define TEE_IOC_VERSION _IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 0, struct tee_ioctl_version_data)
#define TEE_IOC_SHM_ALLOC _IOWR(TEE_IOC_MAGIC, TEE_IOC_BASE + 1, struct tee_ioctl_shm_alloc_data)
#define TEE_IOC_OPEN_SESSION _IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 2, struct tee_ioctl_buf_data)
#define TEE_IOC_INVOKE _IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 3, struct tee_ioctl_buf_data)
#define TEE_IOC_CANCEL _IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 4, struct tee_ioctl_cancel_arg)
#define TEE_IOC_CLOSE_SESSION _IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 5, struct tee_ioctl_close_session_arg)
#define TEE_IOC_SUPPL_RECV _IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 6, struct tee_ioctl_buf_data)
#define TEE_IOC_SUPPL_SEND _IOR(TEE_IOC_MAGIC, TEE_IOC_BASE + 7, struct tee_ioctl_buf_data)
#define TEE_IOC_SHM_REGISTER _IOWR(TEE_IOC_MAGIC, TEE_IOC_BASE + 9, struct tee_ioctl_shm_register_data)

/* secure_buffer API (only needed if mitee_shm_rm.c is included) */
struct sg_table;
int hyp_assign_table(struct sg_table *table, u32 *source_vm_list,
		     int source_nelems, int *dest_vmids, int *dest_perms,
		     int dest_nelems);
#define PERM_READ 0x4
#define PERM_WRITE 0x2
#define PERM_EXEC 0x1

/* Mock state shared with the test programs. */
extern int ut_verbose;
extern int ut_alloc_fail_next;
extern int ut_alloc_live_count;
struct ut_gpio_event { int gpio; int val; };
extern struct ut_gpio_event ut_gpio_dir_events[256];
extern int ut_gpio_dir_count;
extern int ut_gpio_request_count;
extern u8 ut_i2c_regs[256];
extern int ut_i2c_read_count;
extern int ut_i2c_write_count;
extern int ut_i2c_fail_all_reads;
extern int ut_i2c_fail_all_writes;
extern int ut_i2c_fail_ctrl1_reads;
extern int ut_i2c_fail_ctrl1_writes;
extern int ut_i2c_ctrl1_write_attempts;
extern u8 ut_i2c_fail_reg;
extern int ut_i2c_fail_reg_reads;
extern int ut_i2c_fail_reg_writes;

#endif /* UT_KERNEL_H */
