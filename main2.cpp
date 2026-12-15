#define VK_USE_PLATFORM_WAYLAND_KHR
#include <sys/mman.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

#include "xdg-shell-client-protocol.h"

import std;

struct app_state
{
  wl_display *display = nullptr;
  wl_registry *registry = nullptr;
  wl_compositor *compositor = nullptr;
  xdg_wm_base *wm_base = nullptr;
  wl_surface *surface = nullptr;
  xdg_surface *xdgsurface = nullptr;
  xdg_toplevel *toplevel = nullptr;

  VkInstance instance;
  VkSurfaceKHR vk_surface;
  VkPhysicalDevice physical_device;
  VkDevice device;
  VkSwapchainKHR swapchain;

  int w, h;
  bool configured;
  bool running = true;
};

/* --- XDG Shell Listeners --- */
static void xdg_wm_base_ping(void *data, xdg_wm_base *wm_base, uint32_t serial)
{
  xdg_wm_base_pong(wm_base, serial);
}
static const xdg_wm_base_listener wm_base_listener = {
    .ping = xdg_wm_base_ping,
};

static void xdg_surface_configure(void *data, xdg_surface *xdgsurface,
                                  uint32_t serial)
{
  app_state *state = static_cast<app_state *>(data);
  xdg_surface_ack_configure(xdgsurface, serial);
  state->configured = true;

  /* Create or recreate your VkSwapchainKHR here using state->width and
   * state->height */
}
static const xdg_surface_listener xdg_surface_listener = {
    .configure = xdg_surface_configure,
};

static void xdg_toplevel_configure(void *data, xdg_toplevel *toplevel,
                                   int32_t w, int32_t h, wl_array *states)
{
  app_state *state = static_cast<app_state *>(data);
  /* Width/height are 0 if the compositor lets the client decide */
  state->w = w > 0 ? w : 800;
  state->h = h > 0 ? h : 600;
}
static void xdg_toplevel_close(void *data, xdg_toplevel *toplevel)
{
  app_state *state = static_cast<app_state *>(data);
  state->running = false;
}
static const xdg_toplevel_listener xdg_toplevel_listener = {
    .configure = xdg_toplevel_configure,
    .close = xdg_toplevel_close,
};

/* --- Registry Listener --- */
static void registry_global(void *data, wl_registry *registry, uint32_t name,
                            const char *interface, uint32_t version)
{
  app_state *state = static_cast<app_state *>(data);
  if (std::strcmp(interface, wl_compositor_interface.name) == 0)
  {
    state->compositor = static_cast<wl_compositor *>(
        wl_registry_bind(registry, name, &wl_compositor_interface, 4));
  }
  else if (std::strcmp(interface, xdg_wm_base_interface.name) == 0)
  {
    state->wm_base = static_cast<xdg_wm_base *>(
        wl_registry_bind(registry, name, &xdg_wm_base_interface, 1));
    xdg_wm_base_add_listener(state->wm_base, &wm_base_listener, state);
  }
}
static void registry_global_remove(void *data, wl_registry *registry,
                                   uint32_t name)
{
}
static const wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove,
};

int main(void)
{
  int exit_code = 0;
  app_state state{};

  state.display = wl_display_connect(nullptr);
  if (!state.display)
  {
    std::println(stderr, "Failed to connect to Wayland display");
    return 1;
  }

  state.registry = wl_display_get_registry(state.display);
  wl_registry_add_listener(state.registry, &registry_listener, &state);
  wl_display_roundtrip(state.display);

  if (!state.compositor || !state.wm_base)
  {
    std::println(stderr, "Missing required Wayland globals");
    exit_code = 1;
    goto cleanup;
  }

  /* 2. Create surface and assign the xdg_toplevel role */
  state.surface = wl_compositor_create_surface(state.compositor);
  state.xdgsurface = xdg_wm_base_get_xdg_surface(state.wm_base, state.surface);
  xdg_surface_add_listener(state.xdgsurface, &xdg_surface_listener, &state);

  state.toplevel = xdg_surface_get_toplevel(state.xdgsurface);
  xdg_toplevel_add_listener(state.toplevel, &xdg_toplevel_listener, &state);
  xdg_toplevel_set_title(state.toplevel, "First Wayland Window");

  /* 3. Initial empty commit to trigger the compositor's configure event */
  wl_surface_commit(state.surface);
  wl_display_roundtrip(state.display);

  { /* Enable required instance extensions */
    const char *instance_exts[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME,
    };

    VkInstanceCreateInfo inst_info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .enabledExtensionCount = 2,
        .ppEnabledExtensionNames = instance_exts,
    };
    vkCreateInstance(&inst_info, nullptr, &state.instance);

    /* Link Vulkan to your Wayland display and surface */
    VkWaylandSurfaceCreateInfoKHR surf_info = {
        .sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
        .display = state.display,
        .surface = state.surface,
    };
    vkCreateWaylandSurfaceKHR(state.instance, &surf_info, NULL,
                              &state.vk_surface);
  }

  /* 4. Main event loop */
  while (state.running)
  {
    /* Process all pending Wayland events without blocking */
    while (wl_display_prepare_read(state.display) != 0)
    {
      wl_display_dispatch_pending(state.display);
    }
    wl_display_flush(state.display);
    wl_display_read_events(state.display);
    wl_display_dispatch_pending(state.display);

    if (state.configured)
    {
      /* 1. vkAcquireNextImageKHR(...) */
      /* 2. Record & submit command buffer */
      /* 3. vkQueuePresentKHR(...) -> driver commits buffer to wl_surface */
    }
  }

cleanup:
  if (state.device)
    vkDeviceWaitIdle(state.device);
  if (state.swapchain)
    vkDestroySwapchainKHR(state.device, state.swapchain, NULL);
  if (state.device)
    vkDestroyDevice(state.device, NULL);
  if (state.vk_surface)
    vkDestroySurfaceKHR(state.instance, state.vk_surface, NULL);
  if (state.instance)
    vkDestroyInstance(state.instance, NULL);

  if (state.toplevel)
    xdg_toplevel_destroy(state.toplevel);
  if (state.xdgsurface)
    xdg_surface_destroy(state.xdgsurface);
  if (state.surface)
    wl_surface_destroy(state.surface);
  if (state.wm_base)
    xdg_wm_base_destroy(state.wm_base);
  if (state.compositor)
    wl_compositor_destroy(state.compositor);
  if (state.registry)
    wl_registry_destroy(state.registry);
  if (state.display)
    wl_display_disconnect(state.display);

  return exit_code;
}
