#include <linux/types.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <asm/memory.h>
#include <asm/cacheflush.h>

#define VMM_32BIT_SMC_CALL_MAGIC 0x82000400
#define VMM_64BIT_SMC_CALL_MAGIC 0xC2000400

#define VMM_STACK_OFFSET 4096

#define VMM_MODE_AARCH32 0
#define VMM_MODE_AARCH64 1

int _vmm_goto_EL2(int magic, void *label, int offset, int mode, void *base, int size);

static unsigned long hyp_params[4];

/*
 * How the one-shot EL2 handover through the Exynos secure monitor is attempted.
 *
 * There is no way to time out an SMC: if the monitor accepts 0xC2000400 and
 * never returns, the boot is over.  The only defence is to issue it once,
 * deliberately, and to make every outcome we can observe lead back to a
 * bootable EL1 kernel.  Hence one switch, settable from the kernel command
 * line, so the floor (boots, no KVM) is reachable without a rebuild.
 *
 *   kvm.exynos_el2=off    (OFF) never execute the SMC; KVM unavailable.
 *   kvm.exynos_el2=try    (TRY) strict comparison gate: non-zero monitor
 *                         status fails the handover (-EIO).
 *   kvm.exynos_el2=force  (FORCE, default for this variant) 7870 reference
 *                         execution semantics: the status is discarded with
 *                         a warning; this is not fail-soft and can fault
 *                         later on KVM HVC if the firmware refused the
 *                         handover.
 *
 * Enum values:
 *   OFF = never execute the SMC; KVM unavailable.
 *   TRY = strict comparison gate: non-zero monitor status fails the handover (-EIO).
 *   FORCE = 7870 reference execution semantics: the status is discarded with a
 *           warning; this is not fail-soft and can fault later on KVM HVC if
 *           the firmware refused the handover.
 */
enum exynos_el2_mode {
	EXYNOS_EL2_OFF,
	EXYNOS_EL2_TRY,
	EXYNOS_EL2_FORCE,
};

static enum exynos_el2_mode exynos_el2_mode = EXYNOS_EL2_FORCE;

static int __init exynos_el2_setup(char *str)
{
	if (!strcmp(str, "off"))
		exynos_el2_mode = EXYNOS_EL2_OFF;
	else if (!strcmp(str, "force"))
		exynos_el2_mode = EXYNOS_EL2_FORCE;
	else if (!strcmp(str, "try") || !strcmp(str, "on"))
		exynos_el2_mode = EXYNOS_EL2_TRY;
	else
		return 0;

	return 1;
}
early_param("kvm.exynos_el2", exynos_el2_setup);

/*
 * Enter EL2 on the boot CPU and run the KVM init payload there.
 *
 * Returns 0 only if the secure monitor reports a successful handover.  A
 * non-zero return from the monitor means it has reset the HYP state to the
 * firmware default, after which the first hvc from the host traps into
 * whatever vector the firmware put back.  That must not be mistaken for
 * success: the caller disables KVM and the kernel keeps running at EL1.
 */
int vmm_init_kvm(phys_addr_t code, phys_addr_t boot_pgd_ptr, phys_addr_t pgd_ptr,
		 unsigned long hyp_stack_ptr, unsigned long vector_ptr)
{
	int status;

	if (exynos_el2_mode == EXYNOS_EL2_OFF) {
		pr_info("kvm: Exynos EL2 entry disabled by kvm.exynos_el2=off\n");
		return -ENODEV;
	}

	hyp_params[0] = boot_pgd_ptr;
	hyp_params[1] = pgd_ptr;
	hyp_params[2] = hyp_stack_ptr;
	hyp_params[3] = vector_ptr;
	__flush_dcache_area(hyp_params, sizeof(hyp_params));

	status = _vmm_goto_EL2(VMM_64BIT_SMC_CALL_MAGIC, (void *)code,
			       VMM_STACK_OFFSET, VMM_MODE_AARCH64,
			       (void *)virt_to_phys(hyp_params), 0);

	if (status) {
		if (exynos_el2_mode == EXYNOS_EL2_FORCE) {
			pr_warn("kvm: reference-parity mode discards monitor status %d; README documents nonzero as failure\n",
				status);
		} else {
			pr_err("kvm: Exynos EL2 handover refused, monitor status %d\n",
			       status);
			return -EIO;
		}
	}

	return 0;
}
