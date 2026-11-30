#include "VulkanProbe.h"

#ifdef __ANDROID__
#include <dlfcn.h>
#include <vulkan/vulkan.h>
#endif

namespace blendcraft {

VulkanProbeResult VulkanProbe::probe() {
    VulkanProbeResult out;
#ifdef __ANDROID__
    void* lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return out;

    auto pCreateInst = reinterpret_cast<PFN_vkCreateInstance>(dlsym(lib, "vkCreateInstance"));
    auto pDestroyInst = reinterpret_cast<PFN_vkDestroyInstance>(dlsym(lib, "vkDestroyInstance"));
    auto pEnumPhys = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(dlsym(lib, "vkEnumeratePhysicalDevices"));
    auto pGetProps = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(dlsym(lib, "vkGetPhysicalDeviceProperties"));

    if (pCreateInst && pDestroyInst && pEnumPhys && pGetProps) {
        VkApplicationInfo appInfo{};
        appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        appInfo.pApplicationName = "BlendCraft";
        appInfo.apiVersion = VK_API_VERSION_1_1;

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &appInfo;

        VkInstance inst = VK_NULL_HANDLE;
        if (pCreateInst(&createInfo, nullptr, &inst) == VK_SUCCESS && inst != VK_NULL_HANDLE) {
            uint32_t count = 0;
            if (pEnumPhys(inst, &count, nullptr) == VK_SUCCESS && count > 0) {
                VkPhysicalDevice dev = VK_NULL_HANDLE;
                uint32_t one = 1;
                if (pEnumPhys(inst, &one, &dev) == VK_SUCCESS && dev != VK_NULL_HANDLE) {
                    VkPhysicalDeviceProperties props{};
                    pGetProps(dev, &props);
                    out.supported = true;
                    out.apiVersion = props.apiVersion;
                    out.deviceName = props.deviceName;
                }
            }
            pDestroyInst(inst, nullptr);
        }
    }
    dlclose(lib);
#endif
    return out;
}

} // namespace blendcraft
