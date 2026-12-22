/* Porpoise UI preview: the in-game menu as Playtendoh starts it (ui_app_ecam_looks.cpp), rendered offscreen (any
 * Vulkan driver, e.g. lavapipe), to check the layout without a console: Classic, Orbit and Console for a GameCube and
 * a Wii game, in Playtendoh's Light theme and its dark colours.
 *
 *   ecam-menu <assets dir> <pictures dir> <out dir>
 *
 * The pictures dir may have a game's: cover.png, disc.png (a disc on a clear ground) and game.png (what is behind the
 * menu). bash tools/ui-preview/build-controllers.sh ecam-menu <pictures dir> builds and runs it.
 */
#include "ecam_bridge.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <chrono>
#include <thread>
#include <vector>
#include <unistd.h>

#include <sys/stat.h>

#include "porpoise_borders.hpp"
#include "porpoise_states.hpp"
#include "porpoise_banner.hpp"
#include "ui_recommend.hpp"
#include "ui_setups.hpp"
#include "ui_app.hpp"
#include "ui_widescreen.hpp"
#include "ui_i18n.hpp"
#include "ui_gfx.hpp"
#include "ui_library.hpp"
#include "ui_settings.hpp"
#include "porpoise_netfs.hpp"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb/stb_image_write.h"

extern "C" VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance, const char *);

using namespace porpoise::ui;

#define GI(name) auto name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(instance, #name))
#define GD(name) auto name = reinterpret_cast<PFN_##name>(gdpa(device, #name))

int main(int argc, char **argv)
{
    if (argc < 4)
    {
        std::fprintf(stderr, "usage: ecam-menu <assets> <pictures> <out>\n");
        return 2;
    }
    const std::string assets = argv[1], pictures = argv[2], out = argv[3];
    const std::string saves = argc > 4 ? argv[4] : out;
    const unsigned W = 1920, H = 1080;

    VkInstance instance = VK_NULL_HANDLE;
    auto vkCreateInstance = reinterpret_cast<PFN_vkCreateInstance>(vkGetInstanceProcAddr(nullptr, "vkCreateInstance"));
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    if (vkCreateInstance(&ici, nullptr, &instance) != VK_SUCCESS)
        return 1;
    GI(vkEnumeratePhysicalDevices);
    GI(vkCreateDevice);
    GI(vkGetDeviceProcAddr);
    GI(vkGetPhysicalDeviceMemoryProperties);
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    std::uint32_t n = 1;
    vkEnumeratePhysicalDevices(instance, &n, &gpu);
    const float prio = 1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueCount = 1;
    q.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &q;
    VkDevice device = VK_NULL_HANDLE;
    if (vkCreateDevice(gpu, &dci, nullptr, &device) != VK_SUCCESS)
        return 1;
    PFN_vkGetDeviceProcAddr gdpa = vkGetDeviceProcAddr;
    GD(vkGetDeviceQueue);
    GD(vkCreateImage);
    GD(vkGetImageMemoryRequirements);
    GD(vkAllocateMemory);
    GD(vkBindImageMemory);
    GD(vkCreateImageView);
    GD(vkCreateRenderPass);
    GD(vkCreateFramebuffer);
    GD(vkCreateCommandPool);
    GD(vkAllocateCommandBuffers);
    GD(vkBeginCommandBuffer);
    GD(vkEndCommandBuffer);
    GD(vkCmdBeginRenderPass);
    GD(vkCmdEndRenderPass);
    GD(vkCmdCopyImageToBuffer);
    GD(vkQueueSubmit);
    GD(vkQueueWaitIdle);
    GD(vkCreateBuffer);
    GD(vkGetBufferMemoryRequirements);
    GD(vkBindBufferMemory);
    GD(vkMapMemory);
    GD(vkResetCommandBuffer);
    VkQueue queue = VK_NULL_HANDLE;
    vkGetDeviceQueue(device, 0, 0, &queue);

    VkPhysicalDeviceMemoryProperties mp{};
    vkGetPhysicalDeviceMemoryProperties(gpu, &mp);
    auto memtype = [&](std::uint32_t bits, VkMemoryPropertyFlags f) {
        for (std::uint32_t i = 0; i < mp.memoryTypeCount; ++i)
            if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & f) == f)
                return i;
        return 0u;
    };

    const VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = format;
    ii.extent = {W, H, 1};
    ii.mipLevels = ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    VkImage image;
    vkCreateImage(device, &ii, nullptr, &image);
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, image, &req);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = memtype(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VkDeviceMemory imem;
    vkAllocateMemory(device, &ai, nullptr, &imem);
    vkBindImageMemory(device, image, imem, 0);
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = image;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = format;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkImageView view;
    vkCreateImageView(device, &vi, nullptr, &view);

    VkAttachmentDescription att{};
    att.format = format;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &ref;
    VkRenderPassCreateInfo rpi{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpi.attachmentCount = 1;
    rpi.pAttachments = &att;
    rpi.subpassCount = 1;
    rpi.pSubpasses = &sub;
    VkRenderPass rp;
    vkCreateRenderPass(device, &rpi, nullptr, &rp);
    VkFramebufferCreateInfo fbi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fbi.renderPass = rp;
    fbi.attachmentCount = 1;
    fbi.pAttachments = &view;
    fbi.width = W;
    fbi.height = H;
    fbi.layers = 1;
    VkFramebuffer fb;
    vkCreateFramebuffer(device, &fbi, nullptr, &fb);

    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = VkDeviceSize(W) * H * 4;
    bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkBuffer readback;
    vkCreateBuffer(device, &bi, nullptr, &readback);
    vkGetBufferMemoryRequirements(device, readback, &req);
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = memtype(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                         VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VkDeviceMemory rmem;
    vkAllocateMemory(device, &ai, nullptr, &rmem);
    vkBindBufferMemory(device, readback, rmem, 0);
    void *mapped = nullptr;
    vkMapMemory(device, rmem, 0, VK_WHOLE_SIZE, 0, &mapped);

    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    VkCommandPool pool;
    vkCreateCommandPool(device, &cpi, nullptr, &pool);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool;
    cai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    vkAllocateCommandBuffers(device, &cai, &cmd);

    GfxInit gi;
    gi.instance = instance;
    gi.gpu = gpu;
    gi.device = device;
    gi.queue = queue;
    gi.queue_family = 0;
    gi.render_pass = rp;
    gi.slots = 1;
    gi.get_instance_proc = vkGetInstanceProcAddr;
    gi.get_device_proc = gdpa;
    gi.asset_dir = assets;
    gi.cjk_also = porpoise::ui::language_names();
    if (const char *cache = std::getenv("PREVIEW_CACHE"))
        gi.cache_dir = cache; /* the baked text atlases, as Porpoise keeps them */
    Gfx gfx;
    /* Covers decode on a worker thread in Porpoise; here, in place, so every
     * scene shows them (PREVIEW_ASYNC=1 to see the worker's way). */
    const bool async = std::getenv("PREVIEW_ASYNC") != nullptr;
    gfx.set_async_loads(async);
    if (!gfx.init(gi))
    {
        std::fprintf(stderr, "gfx init failed\n");
        return 1;
    }


    Library lib;
    porpoise::Settings settings;
    App ui;
    ui.init(&gfx, &lib, &settings, out + "/settings.ini", out + "/options.ini", saves);
    auto render = [&](const char *name, auto &&draw) {
        gfx.begin(0, float(W), float(H), 12.0f, 0.0f, false);
        draw();
        vkResetCommandBuffer(cmd, 0);
        VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        vkBeginCommandBuffer(cmd, &b);
        gfx.record_uploads(cmd); /* streamed textures (Wii banners) */
        VkClearValue clear{};
        VkRenderPassBeginInfo rbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        rbi.renderPass = rp;
        rbi.framebuffer = fb;
        rbi.renderArea.extent = {W, H};
        rbi.clearValueCount = 1;
        rbi.pClearValues = &clear;
        vkCmdBeginRenderPass(cmd, &rbi, VK_SUBPASS_CONTENTS_INLINE);
        gfx.record(cmd);
        vkCmdEndRenderPass(cmd);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.imageExtent = {W, H, 1};
        vkCmdCopyImageToBuffer(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback, 1, &copy);
        vkEndCommandBuffer(cmd);
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        si.commandBufferCount = 1;
        si.pCommandBuffers = &cmd;
        vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
        vkQueueWaitIdle(queue);
        auto *px = static_cast<unsigned char *>(mapped);
        for (std::size_t i = 0; i < std::size_t(W) * H; ++i)
            px[i * 4 + 3] = 255;
        const std::string path = out + "/" + name + ".png";
        stbi_write_png(path.c_str(), int(W), int(H), 4, px, int(W * 4));
        std::printf("wrote %s\n", path.c_str());
    };

    ecam_bridge::request.valid = true;
    ui.set_ecam(true);
    porpoise::ui::apply_language(std::getenv("PREVIEW_LANGUAGE") ? std::atoi(std::getenv("PREVIEW_LANGUAGE")) : 1, "");
    ui.set_achievement_source([](const std::string &, bool) {
        AchievementSet set;
        set.game_id = 1;
        set.title = "Preview";
        set.total = 4;
        const char *const names[4] = {"First Steps", "Island Hopper", "No Continues", "All the Shells"};
        for (int i = 0; i < 4; ++i)
        {
            Achievement a;
            a.id = unsigned(i + 1);
            a.points = 5 * (i + 1);
            a.unlocked = i < 2;
            a.title = names[i];
            a.description = "Finish the first island without losing a life.";
            set.list.push_back(a);
        }
        return set;
    });
    lib.games().clear();
    for (const bool wii : {false, true})
    {
        Game g;
        g.id = wii ? "RPRE01" : "GPRE01";
        g.title = wii ? "Island Adventure: The Long Way Home" : "Comet Racers";
        g.platform = wii ? "Wii" : "GameCube";
        g.cover = gfx.texture_file(pictures + "/cover.png");
        g.cover_tried = true;
        lib.games().push_back(g);
    }
    Texture *const behind = gfx.texture_file(pictures + "/game.png");
    const std::pair<const char *, std::uint32_t> kLight[] = {
        {"ink-0", 0xEEF2F7FF}, {"ink-1", 0xFFFFFFFF}, {"ink-2", 0xE3E8F0FF}, {"glass", 0xFFFFFFB8}, {"glass-edge", 0x0B0F1A1A},
        {"text", 0x10172AFF},  {"text-2", 0x10172AB8}, {"text-3", 0x10172A7A}, {"bad", 0xC92A3AFF}};
    constexpr std::uint32_t kDown = 1u << 1, kRight = 1u << 3, kCross = 1u << 4, kCircle = 1u << 5; /* ui_app.hpp's Btn */
    set_ecam_festive(std::getenv("PREVIEW_FESTIVE") ? 1 : 0); /* Playtendoh's Christmas mode */
    Input none;
    const char *const only = std::getenv("PREVIEW_DESIGN"); /* 0, 1 or 2: that design alone (three at once) */
    for (int design = only ? std::atoi(only) : 0; design < (only ? std::atoi(only) + 1 : 3); ++design)
        for (Game &game : lib.games())
            for (const bool light : {true, false})
            {
                App::EcamLook look;
                look.design = design;
                look.media = pictures + "/disc.png";
                if (light)
                    for (const auto &[token, c] : kLight)
                        look.colours[token] = rgba(c >> 8, float(c & 255) / 255.0f);
                ui.set_ecam_session(game.platform, game.title, "Preview Games  /  2003  /  Porpoise X", "", "");
                ui.set_ecam_look(look);
                static porpoise::Settings play;
                play = settings;
                const auto frames = [&](int count) {
                    for (int i = 0; i < count; ++i)
                        ui.update_game_menu(none, 0.016);
                };
                const auto press = [&](std::uint32_t button, int times = 1) {
                    for (int i = 0; i < times; ++i)
                    {
                        Input in;
                        in.held = button;
                        ui.update_game_menu(in, 0.016);
                        frames(3);
                    }
                };
                const char *const names[3] = {"classic", "orbit", "console"};
                const auto shot = [&](const char *what) {
                    frames(20);
                    const std::string name = std::string(names[design]) + (game.platform == "Wii" ? "-wii-" : "-gc-") + (light ? "light-" : "dark-") + what;
                    const auto scene = [&] {
                        gfx.panel(0, 0, 1920, 1080, rgba(0x2A6A4A), 0.4f, 0);
                        if (behind)
                            gfx.image(behind, 0, 0, 1920, 1080, rgba(0xFFFFFF));
                    };
                    /* (the focus glides to its row by the time draw_game_menu is given: a few frames of it) */
                    static double clock = 12.0;
                    for (int i = 0; i < 6; ++i)
                    {
                        gfx.begin(0, float(W), float(H), float(clock), 0.0f, false);
                        ui.draw_game_menu(clock += 0.09);
                    }
                    render(name.c_str(), [&] { scene(); ui.draw_game_menu(clock += 0.09); });
                };
                ui.open_game_menu(&game, &play);
                shot("tiles");
                if (design == 1)
                    press(kRight);
                press(kDown, design == 1 ? 1 : 2);
                shot("row");
                press(kCross);
                press(kDown, 2);
                shot("open");
                if (!light)
                    continue;
                /* the controller beside it, and Achievements */
                press(kCircle);
                for (const char *what : {"buttons", "achievements"})
                {
                    if (!ui.preview_ecam_category(std::strcmp(what, "buttons") == 0))
                        continue; /* (a Wii game has no Buttons) */
                    press(kDown, 3);
                    shot(what);
                    press(kCircle);
                }
                /* the slots to save to, then the way out, held */
                ui.preview_ecam_quit();
                press(kDown);
                if (design == 1)
                    press(1u << 8); /* L1: back to the dial */
                if (design == 1)
                    press(kDown);
                else
                    press(kRight);
                press(kCross);
                shot("slots");
                press(kCircle);
                ui.preview_ecam_quit();
                Input held;
                held.held = kCross;
                for (int i = 0; i < 24; ++i)
                    ui.update_game_menu(held, 0.016);
                render((std::string(names[design]) + (game.platform == "Wii" ? "-wii-" : "-gc-") + "light-quit").c_str(), [&] {
                    if (behind)
                        gfx.image(behind, 0, 0, 1920, 1080, rgba(0xFFFFFF));
                    ui.draw_game_menu(60.0);
                });
            }
    gfx.shutdown();
    return 0;
}
