/*
 * Copyright (c) 2015 Samsung Electronics Co., Ltd.
 *		http://www.samsung.com/
 *
 * EXYNOS - CPU Hotplug support
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
*/

#ifndef __EXYNOS_CPU_HOTPLUG_H
#define __EXYNOS_CPU_HOTPLUG_H __FILE__

#ifdef CONFIG_EXYNOS_CPU_HOTPLUG
struct kobject *exynos_cpu_hotplug_kobj(void);
bool exynos_cpu_hotplug_enabled(void);
bool exynos_hotplug_in_progress(void);
#else
static inline struct kobject *exynos_cpu_hotplug_kobj(void) { return NULL; }
static inline bool exynos_cpu_hotplug_enabled(void) { return false; }
static inline bool exynos_hotplug_in_progress(void) { return false; }
#endif

#endif /* __EXYNOS_CPU_HOTPLUG_H */

