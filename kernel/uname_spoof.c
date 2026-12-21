// SPDX-License-Identifier: GPL-2.0
/*
 * uname spoof.
 *
 * Runtime control through /proc/uname_spoof (root only):
 *   echo off            > /proc/uname_spoof   # real values
 *   echo 3              > /proc/uname_spoof   # preset by number
 *   echo 5.10           > /proc/uname_spoof   # preset by name
 *   echo "custom 5.4.1-foo" > /proc/uname_spoof
 *   echo "version #1 SMP Foo" > /proc/uname_spoof
 *   cat /proc/uname_spoof                      # list presets + current
 *
 * Boot default: build with -DUNAME_SPOOF_DEFAULT=<preset number> (0 = off).
 * Hooked from the newuname syscall (see scripts/apply-uname-spoof.py).
 */
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/uaccess.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/ctype.h>
#include <linux/utsname.h>
#include <linux/sched.h>
#include <linux/cred.h>

#ifndef UNAME_SPOOF_DEFAULT
#define UNAME_SPOOF_DEFAULT 0
#endif

struct uname_preset {
	const char *name;
	const char *release;
	const char *version;
};

static const struct uname_preset presets[] = {
	{ "4.19", "4.19.325-perf",
	  "#1 SMP PREEMPT Tue Jan 14 10:21:09 UTC 2025" },
	{ "5.4",  "5.4.289-android12-9-00001-g5a1b2c3d4e5f",
	  "#1 SMP PREEMPT Wed Feb 12 08:15:42 UTC 2025" },
	{ "5.10", "5.10.226-android13-4-00001-g7c8d9e0f1a2b",
	  "#1 SMP PREEMPT Mon Mar 10 11:02:27 UTC 2025" },
	{ "6.1",  "6.1.115-android14-11-00001-g9a8b7c6d5e4f",
	  "#1 SMP PREEMPT Fri May 23 13:30:55 UTC 2025" },
	{ "6.6",  "6.6.66-android15-8-00001-g1f2e3d4c5b6a",
	  "#1 SMP PREEMPT Tue Jun 10 07:12:03 UTC 2025" },
	/* the CI rewrites this one with the real commit hash and build date */
	{ "6.18", "6.18.68-android17-8-g000000000000",
	  "#1 SMP PREEMPT Sat Dec 20 12:00:00 UTC 2026" },
};
#define NPRESETS ARRAY_SIZE(presets)

static DEFINE_SPINLOCK(uname_lock);
static int cur_preset = UNAME_SPOOF_DEFAULT;	/* 0 off, 1..N preset, -1 custom */
static char cust_release[__NEW_UTS_LEN + 1];
static char cust_version[__NEW_UTS_LEN + 1];

void uname_spoof_apply(struct new_utsname *u)
{
	unsigned long flags;

#ifndef CONFIG_FAKE_UNAME_NONE
	/*
	 * Android's BPF loader processes keep the release chosen by
	 * CONFIG_FAKE_UNAME_* in kernel/sys.c: telling them 6.18 would make
	 * them load programs a 4.14 kernel cannot run.
	 */
	if (current_uid().val == 0 &&
	    (!strncmp(current->comm, "bpfloader", 9) ||
	     !strncmp(current->comm, "netbpfload", 10) ||
	     !strncmp(current->comm, "netd", 4) ||
	     !strncmp(current->comm, "uprobestats", 11)))
		return;
#endif

	spin_lock_irqsave(&uname_lock, flags);
	if (cur_preset >= 1 && cur_preset <= (int)NPRESETS) {
		strlcpy(u->release, presets[cur_preset - 1].release,
			sizeof(u->release));
		strlcpy(u->version, presets[cur_preset - 1].version,
			sizeof(u->version));
	} else if (cur_preset == -1) {
		if (cust_release[0])
			strlcpy(u->release, cust_release, sizeof(u->release));
		if (cust_version[0])
			strlcpy(u->version, cust_version, sizeof(u->version));
	}
	spin_unlock_irqrestore(&uname_lock, flags);
}

static bool valid_str(const char *s)
{
	if (!*s || strlen(s) > __NEW_UTS_LEN)
		return false;
	/* allow UTF-8 (bytes >= 0x80), reject control chars */
	for (; *s; s++)
		if ((unsigned char)*s < 0x20 || *s == 0x7f)
			return false;
	return true;
}

static int uname_show(struct seq_file *m, void *v)
{
	unsigned long flags;
	int i, cur;

	spin_lock_irqsave(&uname_lock, flags);
	cur = cur_preset;
	spin_unlock_irqrestore(&uname_lock, flags);

	seq_printf(m, "current: %s\n",
		   cur == 0 ? "off" : cur == -1 ? "custom" : presets[cur - 1].name);
	seq_puts(m, "0) off\n");
	for (i = 0; i < (int)NPRESETS; i++)
		seq_printf(m, "%d) %s  %s\n", i + 1, presets[i].name,
			   presets[i].release);
	seq_puts(m, "custom <release> | version <string>\n");
	return 0;
}

static int uname_open(struct inode *inode, struct file *file)
{
	return single_open(file, uname_show, NULL);
}

static ssize_t uname_write(struct file *file, const char __user *ubuf,
			    size_t len, loff_t *off)
{
	char buf[2 * __NEW_UTS_LEN];
	char *s;
	unsigned long flags;
	int n, i, val = -2;

	if (!len || len >= sizeof(buf))
		return -EINVAL;
	if (copy_from_user(buf, ubuf, len))
		return -EFAULT;
	buf[len] = '\0';
	s = strim(buf);

	if (!strncmp(s, "custom ", 7)) {
		s = strim(s + 7);
		if (!valid_str(s))
			return -EINVAL;
		spin_lock_irqsave(&uname_lock, flags);
		strlcpy(cust_release, s, sizeof(cust_release));
		cur_preset = -1;
		spin_unlock_irqrestore(&uname_lock, flags);
		return len;
	}
	if (!strncmp(s, "version ", 8)) {
		s = strim(s + 8);
		if (!valid_str(s))
			return -EINVAL;
		spin_lock_irqsave(&uname_lock, flags);
		strlcpy(cust_version, s, sizeof(cust_version));
		cur_preset = -1;
		spin_unlock_irqrestore(&uname_lock, flags);
		return len;
	}

	if (!strcmp(s, "off")) {
		val = 0;
	} else if (!kstrtoint(s, 10, &n)) {
		if (n >= 0 && n <= (int)NPRESETS)
			val = n;
	} else {
		for (i = 0; i < (int)NPRESETS; i++)
			if (!strcmp(s, presets[i].name))
				val = i + 1;
	}
	if (val == -2)
		return -EINVAL;

	spin_lock_irqsave(&uname_lock, flags);
	cur_preset = val;
	spin_unlock_irqrestore(&uname_lock, flags);
	return len;
}

static const struct file_operations uname_fops = {
	.owner   = THIS_MODULE,
	.open    = uname_open,
	.read    = seq_read,
	.write   = uname_write,
	.llseek  = seq_lseek,
	.release = single_release,
};

static int __init uname_spoof_init(void)
{
	proc_create("uname_spoof", 0600, NULL, &uname_fops);
	return 0;
}
late_initcall(uname_spoof_init);
