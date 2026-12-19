#include <ut_kernel.h>
struct poll_table_struct;
static inline void poll_wait(struct file *f, wait_queue_head_t *w, struct poll_table_struct *p)
{ (void)f; (void)w; (void)p; }
