#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/minmax.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/uaccess.h>

#define DEVICE_NAME  "sbpipe"
#define DEVICE_COUNT 2
#define ATOMIC_SIZE  64

static unsigned int capacity = 4096;
module_param(capacity, uint, 0444);
MODULE_PARM_DESC(capacity, "Ring buffer capacity in bytes");

struct sbpipe_device {
	struct cdev cdev;
	dev_t devt;
	char *buffer;
	size_t read_pos;
	size_t write_pos;
	size_t used;
	struct mutex lock;
};

static struct sbpipe_device sbdev[DEVICE_COUNT];
static struct class *sbclass;
static dev_t first_devt;

static int sbpipe_open(struct inode *inode, struct file *filp)
{
	struct sbpipe_device *dev;

	dev = container_of(inode->i_cdev, struct sbpipe_device, cdev);
	filp->private_data = dev;
	return stream_open(inode, filp);
}

static ssize_t sbpipe_read(struct file *filp, char __user *buf,
			   size_t count, loff_t *ppos)
{
	struct sbpipe_device *dev = filp->private_data;
	size_t n, first;
	ssize_t ret = 0;

	mutex_lock(&dev->lock);

	n = min(count, dev->used);
	if (n == 0)
		goto out_unlock;

	/* Read up to the end, then continue at the start. */
	first = min(n, (size_t)capacity - dev->read_pos);
	if (copy_to_user(buf, dev->buffer + dev->read_pos, first) ||
	    (n > first && copy_to_user(buf + first, dev->buffer, n - first))) {
		ret = -EFAULT;
		goto out_unlock;
	}

	dev->read_pos = (dev->read_pos + n) % capacity;
	dev->used -= n;
	ret = n;

out_unlock:
	mutex_unlock(&dev->lock);
	return ret;
}

static ssize_t sbpipe_write(struct file *filp, const char __user *buf,
			    size_t count, loff_t *ppos)
{
	struct sbpipe_device *dev = filp->private_data;
	size_t n, first;
	char *data;
	ssize_t ret;

	if (count == 0)
		return 0;

	mutex_lock(&dev->lock);

	n = min(count, (size_t)capacity - dev->used);
	if (n == 0 || (count <= ATOMIC_SIZE && n < count)) {
		ret = -EAGAIN;
		goto out_unlock;
	}

	/* Copy from user space before changing the ring buffer. */
	data = memdup_user(buf, n);
	if (IS_ERR(data)) {
		ret = PTR_ERR(data);
		goto out_unlock;
	}

	first = min(n, (size_t)capacity - dev->write_pos);
	memcpy(dev->buffer + dev->write_pos, data, first);
	if (n > first)
		memcpy(dev->buffer, data + first, n - first);

	dev->write_pos = (dev->write_pos + n) % capacity;
	dev->used += n;
	kfree(data);
	ret = n;

out_unlock:
	mutex_unlock(&dev->lock);
	return ret;
}

static const struct file_operations sbpipe_fops = {
	.owner = THIS_MODULE,
	.open  = sbpipe_open,
	.read  = sbpipe_read,
	.write = sbpipe_write,
};

static int __init sbpipe_init(void)
{
	struct sbpipe_device *dev;
	struct device *device;
	int ret, i;

	if (capacity < ATOMIC_SIZE)
		return -EINVAL;

	ret = alloc_chrdev_region(&first_devt, 0, DEVICE_COUNT, DEVICE_NAME);
	if (ret < 0)
		return ret;

	sbclass = class_create(THIS_MODULE, DEVICE_NAME);
	if (IS_ERR(sbclass)) {
		ret = PTR_ERR(sbclass);
		goto err_region;
	}

	for (i = 0; i < DEVICE_COUNT; i++) {
		dev = &sbdev[i];
		dev->devt = first_devt + i;
		dev->buffer = kmalloc(capacity, GFP_KERNEL);
		if (!dev->buffer) {
			ret = -ENOMEM;
			goto err_devices;
		}

		mutex_init(&dev->lock);
		cdev_init(&dev->cdev, &sbpipe_fops);
		dev->cdev.owner = THIS_MODULE;

		ret = cdev_add(&dev->cdev, dev->devt, 1);
		if (ret < 0)
			goto err_buffer;

		device = device_create(sbclass, NULL, dev->devt, NULL,
				       DEVICE_NAME "%d", i);
		if (IS_ERR(device)) {
			ret = PTR_ERR(device);
			cdev_del(&dev->cdev);
			goto err_buffer;
		}
	}

	pr_info("sbpipe: registered two devices, capacity=%u\n", capacity);
	return 0;

err_buffer:
	kfree(sbdev[i].buffer);
err_devices:
	while (i > 0) {
		i--;
		device_destroy(sbclass, sbdev[i].devt);
		cdev_del(&sbdev[i].cdev);
		kfree(sbdev[i].buffer);
	}
	class_destroy(sbclass);
err_region:
	unregister_chrdev_region(first_devt, DEVICE_COUNT);
	return ret;
}

static void __exit sbpipe_exit(void)
{
	int i;

	for (i = DEVICE_COUNT - 1; i >= 0; i--) {
		device_destroy(sbclass, sbdev[i].devt);
		cdev_del(&sbdev[i].cdev);
		kfree(sbdev[i].buffer);
	}

	class_destroy(sbclass);
	unregister_chrdev_region(first_devt, DEVICE_COUNT);
}

module_init(sbpipe_init);
module_exit(sbpipe_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Two character devices with independent ring buffers");
