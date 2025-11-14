#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/utsname.h>
#include <linux/sched.h>
#include <linux/sysinfo.h>
#include <linux/atomic.h>
#include <linux/jiffies.h>
#include <linux/mm.h>
#include <linux/device.h>
#include <linux/version.h>
#include <linux/mutex.h>

#define KFETCH_NUM_INFO 6

#define KFETCH_RELEASE   (1 << 0)
#define KFETCH_NUM_CPUS  (1 << 1)
#define KFETCH_CPU_MODEL (1 << 2)
#define KFETCH_MEM       (1 << 3)
#define KFETCH_UPTIME    (1 << 4)
#define KFETCH_NUM_PROCS (1 << 5)

#define KFETCH_FULL_INFO ((1 << KFETCH_NUM_INFO) - 1)

static DEFINE_MUTEX(kfetch_lock);

enum {
    CDEV_NOT_USED,
    CDEV_EXCLUSIVE_OPEN,
};

static int kfetch_major;
static int kfetch_info_mask = KFETCH_FULL_INFO;
static atomic_t already_open = ATOMIC_INIT(CDEV_NOT_USED);
static struct class *kfetch_class;

static int kfetch_open(struct inode *, struct file *);
static int kfetch_release(struct inode *, struct file *);
static ssize_t kfetch_read(struct file *, char __user *, size_t, loff_t *);
static ssize_t kfetch_write(struct file *, const char __user *, size_t, loff_t *);

static const struct file_operations kfetch_ops = {
    .owner   = THIS_MODULE,
    .read    = kfetch_read,
    .write   = kfetch_write,
    .open    = kfetch_open,
    .release = kfetch_release,
};

static int __init kfetch_init(void)
{
    kfetch_major = register_chrdev(0, "kfetch", &kfetch_ops);
    if (kfetch_major < 0) {
        pr_alert("kfetch: Failed to register character device\n");
        return kfetch_major;
    }

    //kfetch_class = class_create(THIS_MODULE, "kfetch");
    kfetch_class = class_create("kfetch");
    if (IS_ERR(kfetch_class)) {
        unregister_chrdev(kfetch_major, "kfetch");
        pr_alert("kfetch: Failed to create class\n");
        return PTR_ERR(kfetch_class);
    }

    if (device_create(kfetch_class, NULL, MKDEV(kfetch_major, 0), NULL, "kfetch") == NULL) {
        class_destroy(kfetch_class);
        unregister_chrdev(kfetch_major, "kfetch");
        pr_alert("kfetch: Failed to create device\n");
        return -1;
    }

    pr_info("kfetch: Module loaded with major number %d\n", kfetch_major);
    return 0;
}

static void __exit kfetch_exit(void)
{
    device_destroy(kfetch_class, MKDEV(kfetch_major, 0));
    class_destroy(kfetch_class);
    unregister_chrdev(kfetch_major, "kfetch");
    pr_info("kfetch: Module unloaded\n");
}

static int kfetch_open(struct inode *inode, struct file *file)
{
    if (atomic_cmpxchg(&already_open, CDEV_NOT_USED, CDEV_EXCLUSIVE_OPEN)) {
        pr_alert("kfetch: Device is busy\n");
        return -EBUSY;
    }
    pr_info("kfetch: Device opened\n");
    return 0;
}

static int kfetch_release(struct inode *inode, struct file *file)
{
    atomic_set(&already_open, CDEV_NOT_USED);
    pr_info("kfetch: Device released\n");
    return 0;
}

static ssize_t kfetch_read(struct file *filp, char __user *buffer, size_t length, loff_t *offset)
{
    //pr_info("kfetch: Read request of %zu bytes at offset %lld\n", length, *offset);
    char *local_buf;
    size_t buf_len = 0;
    struct sysinfo si;
    unsigned long uptime;
    struct task_struct *task;
    int num_procs = 0;
    struct new_utsname *uts = utsname();

    si_meminfo(&si);
    uptime = jiffies_to_msecs(get_jiffies_64()) / 1000;
    for_each_process(task)
        num_procs++;

    local_buf = kzalloc(4096, GFP_KERNEL);
    if (!local_buf)
        return -ENOMEM;

    mutex_lock(&kfetch_lock);
    pr_info("kfetch: Current info mask is 0x%x\n", kfetch_info_mask);
    buf_len += snprintf(local_buf + buf_len, 4096 - buf_len,
                        "        .-.        \n"
                        "       (.. |       \n"
                        "       <>  |       \n"
                        "      / --- \\      \n"
                        "     ( |   | )     \n"
                        "   |\\_)__(_//|   \n"
                        "  <__)------(__>   \n\n");

    buf_len += snprintf(local_buf + buf_len, 4096 - buf_len, "Machine: %s\n", uts->nodename);
    buf_len += snprintf(local_buf + buf_len, 4096 - buf_len, "--------------------\n");

    if (kfetch_info_mask & KFETCH_RELEASE) {
        buf_len += snprintf(local_buf + buf_len, 4096 - buf_len, "Kernel: %s\n", uts->release);
    }
    if (kfetch_info_mask & KFETCH_CPU_MODEL) {
        buf_len += snprintf(local_buf + buf_len, 4096 - buf_len, "CPU: %s\n", boot_cpu_data.x86_model_id);
    }
    if (kfetch_info_mask & KFETCH_NUM_CPUS) {
        buf_len += snprintf(local_buf + buf_len, 4096 - buf_len, "CPUs: %u / %u\n",
                            num_online_cpus(), num_possible_cpus());
    }
    if (kfetch_info_mask & KFETCH_MEM) {
        buf_len += snprintf(local_buf + buf_len, 4096 - buf_len, "Mem: %lu MB / %lu MB\n",
                            si.freeram * si.mem_unit / (1024 * 1024),
                            si.totalram * si.mem_unit / (1024 * 1024));
    }
    if (kfetch_info_mask & KFETCH_NUM_PROCS) {
        buf_len += snprintf(local_buf + buf_len, 4096 - buf_len, "Procs: %d\n", num_procs);
    }
    if (kfetch_info_mask & KFETCH_UPTIME) {
        buf_len += snprintf(local_buf + buf_len, 4096 - buf_len, "Uptime: %lu mins\n", uptime / 60);
    }

    

    if (*offset >= buf_len) {
        kfree(local_buf);
        return 0;
    }

    if (length > buf_len - *offset)
        length = buf_len - *offset;

    if (copy_to_user(buffer, local_buf + *offset, length)) {
        kfree(local_buf);
        return -EFAULT;
    }
    mutex_unlock(&kfetch_lock);
    *offset += length;
    kfree(local_buf);
    return length;
}

static ssize_t kfetch_write(struct file *filp, const char __user *buffer, size_t length, loff_t *offset)
{
    int mask_info;

    if (length != sizeof(int)) {
        pr_alert("kfetch: Invalid input length\n");
        return -EINVAL;
    }

    if (copy_from_user(&mask_info, buffer, length)) {
        pr_alert("kfetch: Failed to copy data from user\n");
        return -EFAULT;
    }

    mutex_lock(&kfetch_lock);
    kfetch_info_mask = mask_info & KFETCH_FULL_INFO;
    pr_info("kfetch: Set information mask to 0x%x\n", kfetch_info_mask);
    mutex_unlock(&kfetch_lock);

    pr_info("kfetch: Updated information mask to 0x%x\n", kfetch_info_mask);
    return length;
}

module_init(kfetch_init);
module_exit(kfetch_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Tsao");
MODULE_DESCRIPTION("kfetch Kernel Module for Kernel 6.1");

