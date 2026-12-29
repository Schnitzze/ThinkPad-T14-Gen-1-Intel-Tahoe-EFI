//
//  LiveTextFix: lets Live Text (Vision text recognition) use the Intel GPU again on macOS 26.
//
//  Apple's MPS shader sources declare four conversion helpers with __asm("air.convert...") labels. The current Metal
//  compiler rejects them ("illegal string literal in 'asm'"), so about 600 kernels fail to compile on every text
//  recognition, are never cached, and are tried again each time. This corrects those lines in the memory copy of the
//  dyld shared cache as pages are validated. Nothing on disk changes and only these exact lines match.
//  Boot arg: -ltfoff (disable). Load before SharedCacheWire.
//
#include <Headers/plugin_start.hpp>
#include <Headers/kern_api.hpp>
#include <Headers/kern_util.hpp>
#include <Headers/kern_user.hpp>
#include <IOKit/IORegistryEntry.h>
#include <sys/vnode.h>
#include "patch.hpp"

static const char *bootargOff[] {"-ltfoff"};
static mach_vm_address_t orgValidate {0};

static void wrapValidate(vnode_t vp, memory_object_t pager, memory_object_offset_t offset, const void *data,
                         int *validated, int *tainted, int *nx) {
	char path[PATH_MAX];
	int len = PATH_MAX;
	const bool ours = data != nullptr && vn_getpath(vp, path, &len) == 0 && UserPatcher::matchSharedCachePath(path);
	uint8_t *page = static_cast<uint8_t *>(const_cast<void *>(data));
	// A page checked again while it holds the correction gets Apple's text back for the check.
	if (ours) LTF::patchPage(page, true);
	FunctionCast(wrapValidate, orgValidate)(vp, pager, offset, data, validated, tainted, nx);
	if (ours && validated != nullptr && *validated && !(tainted != nullptr && *tainted))
		LTF::patchPage(page);
}

static void onPatcherLoad(void *, KernelPatcher &patcher) {
	KernelPatcher::RouteRequest route("_cs_validate_page", wrapValidate, orgValidate);
	const bool ok = patcher.routeMultipleLong(KernelPatcher::KernelID, &route, 1);
	patcher.clearError();
	IORegistryEntry::getRegistryRoot()->setProperty("LiveTextFix", ok ? "active" : "not routed");
	if (!ok) SYSLOG("ltf", "failed to route page validation");
}

static void pluginStart() { lilu.onPatcherLoadForce(onPatcherLoad); }

PluginConfiguration ADDPR(config) {
	xStringify(PRODUCT_NAME), parseModuleVersion(xStringify(MODULE_VERSION)), LiluAPI::AllowNormal,
	bootargOff, arrsize(bootargOff), nullptr, 0, nullptr, 0,
	KernelVersion::Tahoe, KernelVersion::Tahoe, pluginStart
};
