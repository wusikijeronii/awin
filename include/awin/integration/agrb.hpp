#ifndef APP_AWIN_VULKAN_H
#define APP_AWIN_VULKAN_H

#include <agrb/device.hpp>
#include "../awin.hpp"

namespace awin::integration
{
    class AWIN_CLASS_EXPORT create_context final : public agrb::device_present_ctx
    {
    public:
        create_context(class window &window) : _window(window) {}

        [[nodiscard]] AWIN_EXPORT virtual vk::Result create_surface(vk::Instance &instance, vk::SurfaceKHR &surface,
                                                                    vk::DispatchLoaderDynamic &loader) override;

        AWIN_EXPORT virtual void assign_instance_extensions(const acul::set<acul::string> &ext,
                                                            acul::vector<const char *> &dst) override;

    private:
        class window &_window;
    };
} // namespace awin::integration

#endif